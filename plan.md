# FeatherOS Agentic Kernel — Architecture & Implementation Plan

> **Design Principle:** Never run LLM weights, tokenizers, or floating-point inference inside Linux Ring 0 (kernel space). Instead, build a **kernel-enforced agent substrate** around FeatherOS's lightweight userspace daemon (`featherd`) on top of the custom **Linux `7.3.4`** kernel.

---

## 1. Architecture Overview

```mermaid
flowchart TD
    subgraph UserSpace ["Userspace AI & UI Layer"]
        UI["feather-hud / feather-assistant (/run, /agent)"]
        Daemon["featherd.service (/run/feather/ai.sock)"]
        Runner["feather-sandbox-exec (Ephemeral Task Runner)"]
    end

    subgraph KernelSubstrate ["Linux 7.3.4 Kernel-Enforced Substrate"]
        Telemetry["1. Zero-Copy Telemetry\n(eBPF RingBuf + Tracepoints + PSI)"]
        Sandbox["2. Capability Sandboxes\n(Landlock + AppArmor + seccomp + cgroups v2)"]
        Sched["3. AI-Aware Scheduling\n(sched_ext BPF Scheduler)"]
        Rollback["4. Transactional Rollback\n(Btrfs CoW Snapshots + Health Gate)"]
    end

    UI -->|JSON-RPC| Daemon
    Telemetry -->|BPF_MAP_TYPE_RINGBUF| Daemon
    Daemon -->|Spawn scoped task| Runner
    Runner --> Sandbox
    Runner --> Rollback
    Sched -->|Prioritize UI/Audio, throttle SLM/VLM| Daemon
```

---

## 2. Current FeatherOS Baseline

| Component | Current State in Repo | Role in Agentic Kernel |
| :--- | :--- | :--- |
| **Custom Kernel** | `kernel/kernel-featheros.config`, `kernel/kernel-featheros-debian.config` (`Linux 7.3.4`) | Host kernel for `eBPF`, `Landlock`, `AppArmor`, `cgroups v2`, `Btrfs`, and `sched_ext` |
| **AI Daemon & Tools** | `src/ai-daemon/featherd.c`, `src/tools/feather-ai.c`, `src/tools/feather-rag` | Central policy/inference coordinator (`/run/feather/ai.sock`) |
| **Assistant & HUD** | `src/desktop/feather-assistant.c`, `src/desktop/feather-hud.c` | Interactive `/run` and `/agent` step-confirmation UX |
| **Security & Recovery** | `packages/featheros-protect`, `packages/featheros-recovery` | Base AppArmor profiles and Btrfs snapshot/rollback primitives |

---

## 3. Core Subsystems & Phased Implementation

### Phase 1: Kernel Config Readiness (`Linux 7.3.4`)

Audit and enable required options in `kernel/kernel-featheros-debian.config` (rebuild via `kernel/build-kernel-deb.sh`):

- **eBPF & Telemetry:** `CONFIG_BPF=y`, `CONFIG_BPF_SYSCALL=y`, `CONFIG_BPF_JIT=y`, `CONFIG_HAVE_EBPF_JIT=y`, `CONFIG_BPF_EVENTS=y`, `CONFIG_PSI=y` (Pressure Stall Information)
- **Sandboxing:** `CONFIG_SECURITY_LANDLOCK=y`, `CONFIG_SECURITY_APPARMOR=y`, `CONFIG_SECCOMP=y`, `CONFIG_SECCOMP_FILTER=y`, `CONFIG_CGROUPS=y`, `CONFIG_MEMCG=y`, `CONFIG_CGROUP_CPUACCT=y`
- **AI-Aware Scheduling:** `CONFIG_SCHED_CLASS_EXT=y` (`sched_ext` BPF extensible scheduler)
- **Storage & Rollback:** `CONFIG_BTRFS_FS=y` (already enabled)

**Deliverable:** Updated `linux-image-7.3.4-featheros` `.deb` with `bpftool` / `BTF` (`CONFIG_DEBUG_INFO_BTF=y`) verified inside QEMU.

---

### Phase 2: Zero-Copy Telemetry (`eBPF` + `tracepoints` + `PSI`)

Replace polling (`ps`, `/proc` scans) with event-driven kernel telemetry streamed to `featherd`:

- **Probes to attach:**
  - `sched:sched_process_exec` / `sched:sched_process_exit` (process lifecycle)
  - `oom:mark_victim` + `/proc/pressure/{cpu,memory,io}` (`PSI` stall events)
  - `syscalls:sys_enter_openat` / `net:net_dev_xmit` (filtered anomalies & sandbox violations)
- **Transport:** Single `BPF_MAP_TYPE_RINGBUF` shared memory ring buffer consumed asynchronously by a dedicated telemetry thread in `featherd` (or a sidecar `feather-telemetryd` feeding `/run/feather/ai.sock`).
- **Privacy & Overhead Guardrails:** Keep ring buffer events metadata-only (PID, comm, UID, return code, cgroup ID — never raw file contents or keystrokes) and cap ring buffer memory (e.g. `4 MiB`).

---

### Phase 3: Kernel-Enforced Capability Sandboxes

Ensure every `/run` and `/agent` command executes inside an ephemeral, least-privilege kernel sandbox rather than raw `/bin/sh`:

- **Per-Task `cgroups v2` Slice:** Enforce strict `memory.max`, `cpu.max`, and `pids.max` (e.g. `512 MiB` RAM, `50%` CPU, `64` PIDs) under `/sys/fs/cgroup/featheros-agent/<task-id>`.
- **Landlock ABI v4+:** Restrict filesystem access per task (read-only `/usr`, `/lib`, `/etc` subset; read-write only to explicit workspace/scratch directory) and restrict TCP bind/connect ports unless explicitly approved by the user.
- **`seccomp-bpf` + `PR_SET_NO_NEW_PRIVS`:** Block dangerous syscalls (`ptrace`, `kexec_load`, `mount`, `bpf`, `init_module`) inside agent child processes.
- **AppArmor Profile (`featheros-agent`):** Enforce mandatory access control even if a tool spawns helper binaries.
- **Permission Manifest:** Each `/agent` step declares its capability tier (`read-only`, `workspace-write`, `network`, `system-tx`) before execution.

---

### Phase 4: AI-Aware Scheduling (`sched_ext`)

Prevent local SLM/VLM inference (`featherd`) from starving KDE Plasma 6, Wayland, or PipeWire audio:

- **Interactive Priority Class:** Classify Wayland compositor (`kwin_wayland`), `pipewire`, `feather-hud`, and active foreground windows as latency-sensitive (`DSQ_INTERACTIVE`).
- **Inference Batch Class:** Place `featherd` worker threads and `feather-rag index` jobs in `DSQ_AI_BATCH`.
- **Thermal & Battery Feedback Loop:** Read `/sys/class/power_supply/*` and `/sys/class/thermal/*` from userspace into a BPF map so `sched_ext` throttles `DSQ_AI_BATCH` slices on battery or high CPU temperature while keeping desktop responsiveness smooth.

---

### Phase 5: Transactional Rollback (`Btrfs` CoW Snapshots)

Protect system-modifying agent operations (`apt`, `/etc` edits, service restarts):

- **Pre-Action Snapshot:** Before any `system-tx` agent task runs, create an instant read-only + writable Btrfs snapshot of `/@` (`featheros-recovery`).
- **Post-Action Health Gate:** Verify `systemd` critical units (`sddm`, `featherd`, `NetworkManager`, desktop session) remain healthy within a configurable timeout window (e.g. `30s`).
- **Automatic Rollback:** If the health check fails or the user cancels, revert `/@` cleanly without losing `/@home`, `/@snapshots`, or `/@winmode`.

---

### Phase 6: Live Incremental RAG (`fanotify` + `io_uring` + `memfd`)

Eliminate manual `feather-rag index` runs by keeping local context continuously up to date:

- **Kernel File Events (`fanotify` / `inotify`):** Watch `~/Documents` and active workspace directories for file writes, renames, and deletions.
- **Async Batch Reads (`io_uring`):** Ingest modified files asynchronously without blocking UI or `featherd` inference threads.
- **Zero-Copy Context Sharing (`memfd_create`):** Pass prompt context and document chunks between `feather-rag`, `feather-assistant`, and `featherd` via sealed shared memory descriptors instead of copying large JSON payloads over UNIX sockets.

---

### Phase 7: Per-Task Network Egress Firewall (`eBPF cgroup_skb` / `nftables`)

Make **offline-first** the kernel default for every `/agent` and `/run` task:

- **Default-Deny Egress:** Attach an `eBPF cgroup_skb` filter (or ephemeral `nftables` cgroup rule) to `/sys/fs/cgroup/featheros-agent/<task-id>` that drops outbound packets unless network access was explicitly granted.
- **Scoped Allowlists:** When a task needs network access, restrict egress to approved destination IPs/ports and log blocked connection attempts to the telemetry ring buffer.

---

### Phase 8: Gaming & Windows-Mode Auto-Yield (`DRM fdinfo` + Thermal Guard)

Ensure local AI never steals GPU/CPU headroom from games or VMs:

- **Session Detection:** Monitor `DRM` `fdinfo`, `gamemoded`/Steam (`featheros-proton`), and KVM Windows Mode (`featheros-winmode`) state.
- **Dynamic Yielding:** Automatically pause background `feather-rag` indexing and downshift/throttle `featherd` inference whenever a fullscreen 3D app or Windows VM is active, or when thermal/battery thresholds are crossed.

---

### Phase 9: TPM 2.0 Key Sealing & Tamper-Evident Action Ledger

Add hardware-backed trust and full auditability for autonomous actions:

- **TPM 2.0 Integration (`/dev/tpmrm0`):** Support sealing LUKS2/recovery keys (`systemd-cryptenroll` / `tss2`) and signing `featheros-recovery` policy state.
- **Hash-Chained Action Ledger:** Record every `/run`, `/agent`, and `system-tx` execution (command, capability tier, timestamp, exit status, pre/post snapshot ID) in an append-only, hash-chained audit log inspectable from `feather-assistant`.

---

### Phase 10: Agentic Boot Doctor (`systemd` + `featheros-recovery`)

Turn failed updates or broken configs into self-diagnosing recovery:

- **Boot Health Watchdog:** Track whether `sddm.service` and the desktop session reach `graphical.target` cleanly.
- **Automated Diagnosis & 1-Click Rollback:** If a boot fails or falls back, analyze `journalctl -b -1` and present a plain-language root cause + 1-click Btrfs `/@` rollback via `featheros-recovery` / `feather-assistant`.

---

### Phase 11: Liquid Glass UI Polish (`KWin` Blur + `Qt6` Shaders)

Unify the Agentic Kernel experience with a modern KDE Plasma 6 visual layer:

- **Shell & Overlays:** Apply KWin blur/contrast, specular rim highlights, and `SpringAnimation` physics across `featheros-shell`, `feather-hud`, and `feather-assistant`.
- **Capability & Telemetry Indicators:** Surface live sandbox tier badges (`read-only`, `workspace-write`, `offline`, `system-tx`) and thermal/yield status directly in the `feather-hud` and `feather-assistant` UI.

---

### Phase 6: Live Incremental RAG (`fanotify` + `io_uring` + `memfd`)

Eliminate manual `feather-rag index` runs by keeping local context continuously up to date:

- **Kernel File Events (`fanotify` / `inotify`):** Watch `~/Documents` and active workspace directories for file writes, renames, and deletions.
- **Async Batch Reads (`io_uring`):** Ingest modified files asynchronously without blocking UI or `featherd` inference threads.
- **Zero-Copy Context Sharing (`memfd_create`):** Pass prompt context and document chunks between `feather-rag`, `feather-assistant`, and `featherd` via sealed shared memory descriptors instead of copying large JSON payloads over UNIX sockets.

---

### Phase 7: Per-Task Network Egress Firewall (`eBPF cgroup_skb` / `nftables`)

Make **offline-first** the kernel default for every `/agent` and `/run` task:

- **Default-Deny Egress:** Attach an `eBPF cgroup_skb` filter (or ephemeral `nftables` cgroup rule) to `/sys/fs/cgroup/featheros-agent/<task-id>` that drops outbound packets unless network access was explicitly granted.
- **Scoped Allowlists:** When a task needs network access, restrict egress to approved destination IPs/ports and log blocked connection attempts to the telemetry ring buffer.

---

### Phase 8: Gaming & Windows-Mode Auto-Yield (`DRM fdinfo` + Thermal Guard)

Ensure local AI never steals GPU/CPU headroom from games or VMs:

- **Session Detection:** Monitor `DRM` `fdinfo`, `gamemoded`/Steam (`featheros-proton`), and KVM Windows Mode (`featheros-winmode`) state.
- **Dynamic Yielding:** Automatically pause background `feather-rag` indexing and downshift/throttle `featherd` inference whenever a fullscreen 3D app or Windows VM is active, or when thermal/battery thresholds are crossed.

---

### Phase 9: TPM 2.0 Key Sealing & Tamper-Evident Action Ledger

Add hardware-backed trust and full auditability for autonomous actions:

- **TPM 2.0 Integration (`/dev/tpmrm0`):** Support sealing LUKS2/recovery keys (`systemd-cryptenroll` / `tss2`) and signing `featheros-recovery` policy state.
- **Hash-Chained Action Ledger:** Record every `/run`, `/agent`, and `system-tx` execution (command, capability tier, timestamp, exit status, pre/post snapshot ID) in an append-only, hash-chained audit log inspectable from `feather-assistant`.

---

### Phase 10: Agentic Boot Doctor (`systemd` + `featheros-recovery`)

Turn failed updates or broken configs into self-diagnosing recovery:

- **Boot Health Watchdog:** Track whether `sddm.service` and the desktop session reach `graphical.target` cleanly.
- **Automated Diagnosis & 1-Click Rollback:** If a boot fails or falls back, analyze `journalctl -b -1` and present a plain-language root cause + 1-click Btrfs `/@` rollback via `featheros-recovery` / `feather-assistant`.

---

### Phase 11: Liquid Glass UI Polish (`KWin` Blur + `Qt6` Shaders)

Unify the Agentic Kernel experience with a modern KDE Plasma 6 visual layer:

- **Shell & Overlays:** Apply KWin blur/contrast, specular rim highlights, and `SpringAnimation` physics across `featheros-shell`, `feather-hud`, and `feather-assistant`.
- **Capability & Telemetry Indicators:** Surface live sandbox tier badges (`read-only`, `workspace-write`, `offline`, `system-tx`) and thermal/yield status directly in the `feather-hud` and `feather-assistant` UI.

---

## 4. Verification Plan

| Milestone | Verification Check |
| :--- | :--- |
| **Kernel Config** | Boot `linux-image-7.3.4-featheros` in QEMU and verify `zcat /proc/config.gz` shows `CONFIG_BPF_SYSCALL=y`, `CONFIG_SECURITY_LANDLOCK=y`, `CONFIG_SCHED_CLASS_EXT=y`, `CONFIG_DEBUG_INFO_BTF=y`. |
| **Telemetry** | Confirm `featherd` receives process exec & PSI events via `BPF_MAP_TYPE_RINGBUF` with `< 1%` CPU overhead at idle. |
| **Sandbox & Egress** | Attempt unauthorized file write (`/etc/shadow`), outbound TCP connect, and fork bomb inside an agent task; verify kernel returns `EACCES` / `EPERM` / `ENETUNREACH` / cgroup containment. |
| **Scheduler & Auto-Yield** | Run local SLM inference alongside fullscreen `glxgears`/audio playback; verify zero audio underruns, stable frame pacing, and automatic inference yield. |
| **Live RAG & Ledger** | Modify a file in `~/Documents`, verify automatic incremental re-index, and confirm `/agent` actions appear in the hash-chained ledger. |
| **Rollback & Boot Doctor** | Intentionally break a test config in a `system-tx` task; confirm automatic Btrfs snapshot rollback and `journalctl -b -1` diagnosis restore a clean boot. |

---

## 5. Part II — Real Local SLMs & VLMs Bundled in `amd64.iso` (`v2.2.0`)

Goal: Deliver real, 100% offline neural SLM + VLM inference out of the box inside `featheros-0.1.27-amd64.iso` (`~3.0 GB` total, ~4.5–5.0 GB installed on Btrfs, `4 GB+` RAM minimum).

### 5.1 `llama.cpp` Runtime Packaging (`packages/featheros-ai` or `packages/featheros-llama`)
- Compile `llama-server`, `llama-cli`, and `llama-mtmd-cli` inside the `debian:trixie` Docker builder (`CPU` + optional `Vulkan` GPU backend, with safe CPU fallback in VMs).
- Install binaries into `/usr/bin/` so `featherd` (`/run/feather/ai.sock`, port `8089`, `300s` idle auto-unload) dispatches real GGUF inference automatically without breaking the C/JSON-RPC contract.

### 5.2 Bundled Offline GGUF Models (`/usr/share/feather/models/`)
- **Built-in SLM (~390 MB):** `Qwen2.5-0.5B-Instruct-Q4_K_M.gguf` (fast chat, `/run` POSIX command synthesis, and `feather-rag` Q&A).
- **Built-in VLM (~350–450 MB):** `SmolVLM-256M-Instruct-Q8_0.gguf` + `mmproj` (offline screen inspection & image understanding).
- **Upgrade Manager (`feather-model`):** CLI + `feather-assistant` picker to download SHA-256-verified larger models on `8 GB–16 GB+` PCs (`SmolLM2-1.7B`, `Qwen2.5-3B`, `SmolVLM-Instruct`, `Qwen2.5-VL-3B`).

### 5.3 Wayland Screen Inspection & Agentic Guardrail Wiring
- Connect `feather-hud` (**Inspect Screen**) and `feather-assistant` (**Attach Image**) to KDE Plasma 6 Wayland capture (`spectacle -b -n -o ...` / portal) → `llama-mtmd-cli`.
- Route `/run` and `/agent` executions through `feather-agent-exec` (`Landlock` + `seccomp-bpf` + `cgroups v2` + `agent-ledger.jsonl`) and pause/throttle `llama-server` when `/run/feather/kernel-guard.json` signals active gaming (`featheros-proton`), `featheros-winmode`, or thermal/PSI pressure.

---

## 6. Part III — Industry & Distribution Scalability (`v2.3+`)

Goal: Scale FeatherOS from a standalone ISO into an enterprise- and OEM-ready Linux distribution:

1. **Signed APT Repository & OTA Updates:** Host a GPG-signed Debian repo (`apt.featheros.io`) for incremental `linux-image-7.3.4-featheros` and `featheros-*` updates without re-downloading full ISOs.
2. **Secure Boot Signing (`shim` + MOK/OEM Keys):** Sign the custom `7.3.4` kernel and GRUB stages so FeatherOS boots seamlessly on consumer/enterprise laptops with Secure Boot enabled.
3. **Hardware-Aware First-Boot Provisioning (`featheros-setup`):** Auto-detect RAM, VRAM, and NPU/GPU backends (Vulkan, ROCm, CUDA, CPU) to tune `featherd` concurrency and suggest optimal `feather-model` profiles.
4. **Enterprise Policy & SIEM Export:** Add `/etc/feather/policy.json` (allowed `/agent` capability tiers, approved GGUF hashes, offline-only mode) and export `agent-ledger.jsonl` + `feather-kernel-guard` telemetry to fleet management / SIEM tools.
5. **Automated CI Hardware & Installer QA:** Boot-test Calamares disk installs (`-boot c`), LUKS2/Btrfs rollback, Wayland sessions, and `featherd` SLM/VLM smoke tests automatically in CI before every release tag.
