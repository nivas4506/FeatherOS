# FeatherOS Architecture Specification (v2.1)

## 1. Design Philosophy

FeatherOS v2.0 unifies two pillars into one cohesive, production-grade desktop operating system:

1. **FeatherOS Custom Kernel & Local AI Core:** A custom **Linux `7.3.4`** kernel paired with a zero-bloat C/GTK local AI subsystem (`featherd`, `feather-ai`, `feather-hud`, `feather-assistant`, `feather-rag`, `<feather/ai.h>`) communicating over `/run/feather/ai.sock`.
2. **Hardened Debian 13 + KDE Plasma 6 Desktop Foundation:** Provides SDDM login management, Wayland KDE Plasma 6 (`featheros-shell`), Calamares installation (`featheros-installer`), Kicksecure + AppArmor hardening (`featheros-protect`), LUKS2 encryption, Btrfs snapshot auto-rollback (`featheros-recovery`), native Steam/Proton (`featheros-proton`), and seamless Windows 11 Pro KVM/FreeRDP3 RemoteApp integration (`featheros-winmode` + `featheros-rdp`).

---

## 2. Four-Tier System Stack

### Tier 1 — Custom Linux `7.3.4` Kernel (`kernel/`)
- Built from upstream `linux-7.3.4` using `kernel/kernel-featheros.config` + `kernel/kernel-featheros-debian.config` via `kernel/build-kernel-deb.sh`.
- Packaged as `linux-image-7.3.4-featheros` and injected directly into the `mmdebstrap` local repository by `build/build.sh` (replacing Debian's stock `6.12` `linux-image-amd64`).
- Enables `CONFIG_MODULES=y`, `systemd` cgroup v2/autofs/bpf requirements, `dracut` `dmsquash-live` OverlayFS/SquashFS live boot, `KVM` (`kvm-intel`/`kvm-amd`), `VirtIO`, `DRM`/`simpledrm`, `AppArmor`, `Btrfs`, `dm-crypt`/`dm-verity`/`dm-snapshot`, `EFI_STUB`, `zRAM`, plus **Agentic Kernel** primitives (`eBPF` + `BTF`, `PSI`, `Landlock`, `seccomp`, `cgroups v2`, `sched_ext`, `fanotify`, `io_uring`, and `TPM 2.0`).

### Tier 2 — Hardened Debian 13 Base & Recovery (`build/`, `packages/featheros-base`, `packages/featheros-recovery`)
- Bootstrapped cleanly via `mmdebstrap` (`trixie`, `trixie-updates`, `trixie-backports`, `trixie-security`, Kicksecure, Brave, Mullvad, plus the local `featheros-*` repository).
- **Security:** Kicksecure `security-misc` sysctl/kernel hardening + AppArmor confinement (`featheros-protect`).
- **Storage & Rollback:** Btrfs subvolumes + GRUB snapshot integration (`featheros-recovery`) allow automatic rollback if an update fails to boot.

### Tier 3 — FeatherOS Local AI Subsystem (`src/` -> `packages/featheros-ai`)
- **`featherd` (`src/ai-daemon/featherd.c`):** Managed by `featherd.service` (`systemd`), listens on `/run/feather/ai.sock` and dispatches streaming JSON-RPC requests to local `llama.cpp` SLM/VLM runtimes (`SmolLM2`, `Qwen2.5`, `SmolVLM`) with rolling session context.
- **`feather-ai` (`src/tools/feather-ai.c`):** CLI client supporting `status`, `ask`, `run`, `diagnose`, `inspect`, and `reset`.
- **`feather-rag` (`src/tools/feather-rag`):** Local document chunking & ranked keyword retrieval (`feather-rag index` + query).
- **`feather-hud` & `feather-assistant` (`src/desktop/`):** Floating AI prompt bar and full multi-turn assistant with clipboard/screen analysis and user-confirmed `/run` & `/agent` execution.
- **`<feather/ai.h>` (`src/include/feather/ai.h`):** Public C header installed in `/usr/include/feather/ai.h` (with sample app in `examples/feather-sdk/`).
- **`feather-agent-exec` (`packages/featheros-ai/agentic/feather-agent-exec.c`):** Kernel-enforced capability sandbox (`PR_SET_NO_NEW_PRIVS`, `seccomp-bpf`, `Landlock`, `cgroups v2` memory/CPU/PID caps) with a tamper-evident SHA-256 hash-chained audit ledger (`agent-ledger.jsonl`).
- **`feather-kernel-guard` (`packages/featheros-ai/agentic/feather-kernel-guard`):** `systemd` service (`feather-kernel-guard.service`) monitoring `/proc/pressure/*` (PSI), thermals, battery, and active gaming/KVM sessions to throttle `featherd.service` dynamically and generate Boot Doctor diagnostics (`/run/feather/boot-doctor.json`). See [plan.md](../plan.md) for the full 11-phase Agentic Kernel roadmap.

### Tier 4 — KDE Plasma 6 Desktop, Windows Mode & Apps (`packages/featheros-*`)
- **Login & Session:** SDDM + `systemd-logind` launching a customized KDE Plasma 6 Wayland session (`featheros-desktop`, `featheros-kde-config`, `featheros-shell`, `featheros-branding`).
- **Core Native Suite:** `featheros-settings`, `featheros-files`, `featheros-store`, `featheros-terminal`, `featheros-taskmanager`, `featheros-voice` (`whisper.cpp`), `featheros-mail`, `featheros-notes`, `featheros-music`, `featheros-videos`, `featheros-pdf`, `featheros-office`, `featheros-backup`, `featheros-capture`.
- **Windows Mode (`featheros-winmode` + `featheros-rdp`):** Automated KVM/libvirt Windows 11 Pro guest lifecycle, USB passthrough, shared user folders, hibernation-on-idle, and seamless per-window FreeRDP3 RemoteApp integration.

---

## 3. Incremental Build & Caching Pipeline

1. **`featheros-rebuilds` Docker volume:** Caches GPG/SHA-256 verified patched Debian packages (`calamares`, `kio`, `kvantum`, `plasma-workspace`, `libreoffice`, `freerdp3`, etc.) fetched via `tools/fetch-rebuilds.sh`.
2. **`featheros-ccache` Docker volume:** Caches C/C++ object files across package builds.
3. **`featheros-cache` (`/cache/debs` + `/cache/apt`):** Content-addressed cache of built `featheros-*.deb` packages (`build/incremental.sh`) and downloaded Debian `.deb` archives.
4. **`featheros-work` (`/work/inc`):** Preserves the bootstrapped rootfs for fast `--incremental` ISO rebuilds (`zstd` SquashFS + hybrid BIOS/UEFI `xorriso` image in `out/`).
