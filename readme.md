<p align="center">
  <img src="docs/banner.png" alt="FeatherOS Banner" width="600"/>
</p>

<div align="center">

# FeatherOS

**AI-Native, Hyper-Efficient Linux Distribution**

[![License: GPL-2.0](https://img.shields.io/badge/License-GPL--2.0-blue.svg)](https://opensource.org/licenses/GPL-2.0)
[![Kernel: Linux 7.3.4](https://img.shields.io/badge/Kernel-Linux%207.3.4-green.svg)](https://kernel.org)
[![Status: Bootable v0.9](https://img.shields.io/badge/Status-Bootable%20v0.9-brightgreen.svg)](#)
[![Arch: x86__64][def]](#)

</div>

> **Vision:** A featherweight, hyper-efficient Linux distribution engineered from the ground up to integrate Small Language Models (SLMs) and Vision-Language Models (VLMs) directly into the core operating system.

---

## 1. Architectural Overview

FeatherOS replaces the traditional bloated distribution stack with a streamlined, AI-native layered architecture:

```mermaid
flowchart TD
    subgraph UI_Layer ["Shell & Interface Layer"]
        CLI["feather-ai CLI / Terminal Shell"]
        TUI["Feather TUI Dashboard (htop + AI status)"]
        UI_Context["Framebuffer / Wayland Screen Capture"]
    end

    subgraph AI_Subsystem ["Feather AI Core (/run/feather/ai.sock)"]
        Daemon["featherd (System AI Daemon)"]
        SLM_Engine["SLM Engine (SmolLM2 / Phi-3.5 via llama.cpp)"]
        VLM_Engine["VLM Engine (SmolVLM / Moondream2)"]
        MemManager["Dynamic VRAM/RAM Memory Arbiter"]
    end

    subgraph OS_Core ["FeatherOS Core Userspace"]
        Init["Custom PID 1 Init (POSIX)"]
        CoreLib["musl libc + BusyBox / Toybox"]
        ZRAM["zRAM Compressed Swap Manager"]
        Dbus["Minimal IPC Bus"]
    end

    subgraph Kernel_Layer ["Linux 7.3.4 Kernel"]
        KCore["Kernel Core (x86_64 / arm64)"]
        DRM["DRM / KMS & VirtIO GPU Drivers"]
        NPU_GPU["Vulkan / OpenCL / NPU Acceleration"]
        Sched["Process & CGroup v2 Resource Limiter"]
    end

    UI_Layer -->|UNIX Socket IPC| Daemon
    Daemon --> SLM_Engine
    Daemon --> VLM_Engine
    Daemon --> MemManager
    MemManager --> OS_Core
    OS_Core --> Kernel_Layer
    UI_Context -.->|Direct Frame Dump| VLM_Engine
```

---

## 2. The Core Tenets of FeatherOS

| Tenet | Description | Target Specification |
| :--- | :--- | :--- |
| **Featherweight Footprint** | Extremely low idle overhead to reserve maximum system memory and compute for models. | **< 45 MB RAM** idle (without models), **< 250 MB RAM** with 135M SLM resident. |
| **Sub-Second Boot** | Direct kernel boot into a custom initramfs with zero legacy service overhead. | **< 1.2s** from bootloader to interactive shell. |
| **System-Level AI IPC** | AI is not an app; it is a system service accessible to scripts, pipes, and shell commands. | `/run/feather/ai.sock` UNIX domain socket with streaming JSON-RPC. |
| **Screen-Aware Intelligence** | Native VLM pipelines that inspect the terminal or framebuffer to diagnose errors and assist users. | Direct `/dev/fb0` or DRM dumb buffer capture into VLM context. |
| **Deterministic Control** | AI proposes and assists, but never modifies critical system state without user consent. | Dual-mode execution: `feather-ai ask` vs `feather-ai run --confirm`. |

---

## 3. Deep Dive: The AI Subsystem (`featherd`)

The heart of FeatherOS is `featherd`, an ultra-lightweight daemon written in C/C++ on top of `llama.cpp`:

### A. Small Language Model (SLM) Integration

- **Default Resident Model:** `SmolLM2-135M-Instruct` or `Qwen2.5-0.5B-Instruct` (Q4_K_M quantized).
- **RAM Footprint:** ~80–180 MB.
- **Roles:**
  - **Natural Language Terminal Interface:** Translate plain English queries into valid shell pipelines (e.g., `feather-ai "find all logs modified today containing error"`).
  - **Automated Error Diagnosis:** Intercept non-zero exit codes in bash/zsh and explain root causes.
  - **System Health Summarization:** Analyze `dmesg`, `journal`, and system metrics into human summaries.

### B. Vision-Language Model (VLM) Integration

- **Default On-Demand Model:** `SmolVLM-500M-Instruct` or `Moondream2` (Q4_K_M quantized).
- **RAM Footprint:** ~350–550 MB (loaded dynamically or kept warm if VRAM permits).
- **Roles:**
  - **Screen Inspector:** Capture the current terminal or display buffer to answer: *"What is failing in this compilation output?"* or *"Describe what is shown on screen."*
  - **Visual Accessibility:** Generate instant audio or text descriptions of graphical elements.

### C. Socket API Specification

Any program (C, Python, Shell, Rust) interacts with the AI service via `/run/feather/ai.sock`:

```json
// Request
{
  "action": "infer",
  "model_type": "slm",
  "temperature": 0.2,
  "messages": [
    {"role": "system", "content": "You are the FeatherOS system assistant. Output concise POSIX commands."},
    {"role": "user", "content": "Show free disk space in human readable format"}
  ]
}

// Response Stream
{"token": "df", "done": false}
{"token": " -h", "done": false}
{"token": "", "done": true}
```

---

## 4. Hardware & Resource Budget

```
+-------------------------------------------------------------+
|                      System RAM (4 GB Total)                |
+-------------------------------------------------------------+
| OS Base & Kernel:   ~45 MB                                  |
| Resident SLM (135M): ~95 MB                                 |
| zRAM Swap Cache:    ~512 MB (compressed 2:1 memory reserve) |
| Available for Apps: ~3,350 MB                               |
+-------------------------------------------------------------+
```

1. **Hardware Acceleration:**
   - **Vulkan / DRM:** Primary cross-platform acceleration for integrated graphics (Intel Iris, AMD Radeon, VirtIO-GPU).
   - **CPU Fallback:** Multi-threaded AVX2 / AVX-512 / ARM NEON vector instructions ensure snappy inference even without dedicated GPUs.
2. **Memory Management:**
   - Linux `zRAM` enabled by default to compress in-memory model weights when idle.
   - Dynamic model swapping: VLM models unload automatically after 60 seconds of inactivity to reclaim RAM.

---

## 5. Implementation Roadmap

```mermaid
flowchart LR
    M1["Milestone 1:<br/>Kernel & Minimal Boot"] --> M2["Milestone 2:<br/>Userspace & Initramfs"]
    M2 --> M3["Milestone 3:<br/>AI Daemon (featherd)"]
    M3 --> M4["Milestone 4:<br/>VLM Screen Context"]
    M4 --> M5["Milestone 5:<br/>Bootable ISO & TUI"]
```

1. ✅ **Milestone 1 — Kernel Foundation:** Linux 7.3.4 `bzImage` with zRAM (LZ4), DRM/VirtIO-GPU, VirtIO-BLK/NET, and cgroups.
2. ✅ **Milestone 2 — Featherweight Base & Wayland Desktop:** Alpine Musl + Weston 14 Wayland desktop (`dbus-run-session`, `seatd`, custom wallpaper, Thunar, Mousepad, VirtIO DHCP networking).
3. ✅ **Milestone 3 — AI Daemon & CLI:** `featherd` (`/run/feather/ai.sock`) + `feather-ai` CLI with local `llama.cpp` (`llama-cli` + `SmolLM2-135M-Instruct` Q4_K_M) inference.
4. ✅ **Milestone 4 — Multimodal VLM & Vision Pipeline:** `feather-capture` framebuffer/DRM snapshot pipeline + `llama-mtmd-cli` (`SmolVLM-256M-Instruct` Q8_0 + `mmproj`) integrated into `feather-ai inspect`.
5. ✅ **Milestone 5 — Full Packaging & OS Installer:** Interactive `feather-tui` dashboard, `feather-install` interactive disk installer (MBR + `ext4` + GRUB), persistent 1 GB `ext4` VirtIO data/model disk (`featheros-data.img`), and hybrid BIOS+UEFI bootable ISO (`featheros.iso`).

---

## 6. Quick Start (Build, Boot & Install)

### Build (WSL Ubuntu / Linux)

```bash
# 1. Build persistent 1 GB ext4 VirtIO disk with SmolLM2-135M (SLM) + SmolVLM-256M (VLM)
sudo bash scripts/build_data_disk.sh

# 2. Build Wayland desktop rootfs (featherd, feather-ai, feather-capture, feather-install, llama-cli, llama-mtmd-cli)
sudo bash scripts/build_desktop_rootfs.sh

# 3. Package bootable hybrid ISO (build/featheros.iso)
sudo bash scripts/build_iso.sh
```

### Boot on Windows (QEMU)

- **Direct Kernel Boot (Fastest):** `.\scripts\run_qemu_gui.bat`
- **Boot from Hybrid ISO (Live + Installer):** `.\scripts\run_iso.bat`
- **Boot from Installed Virtual Hard Drive:** `.\scripts\run_installed_disk.bat`

### Inside FeatherOS

- **Super Key Shortcuts (`labwc`)**:
  - `Super + Space`: AI Overlay (`feather-hud` — Ask, Ask Clipboard, Inspect Screen)
  - `Super + A`: Full Feather AI Assistant (`feather-assistant` — persistent chats, `/run`, `/agent`, Model Switcher, Docs RAG, Voice/Speak)
  - `Super + D` / `Super + K`: Universal Command Palette & App Launcher (`feather-apps`)
  - `Super + C`: Quick Control Center & Notification History (`feather-control`)
  - `Super + 1..4` / `Super + Shift + Left/Right`: Switch Virtual Workspaces
  - `Super + Left/Right/Up/F`: Snap / Maximize / Fullscreen Windows
  - `Super + Return` (`foot`), `Super + E` (`thunar`), `Super + L` (`swaylock`)
- Run AI, RAG & vision commands from any terminal:

  ```sh
  feather-ai status
  feather-ai ask "Explain Linux zRAM in one sentence"
  feather-rag index && feather-rag "How does zRAM work?"
  feather-ai diagnose
  feather-ai inspect "Describe what is visible on this screen"
  ```

- Install FeatherOS onto a target disk from the live ISO (or launch **Install FeatherOS** from Welcome/Settings):

  ```sh
  feather-install /dev/vdb        # interactive
  feather-install /dev/vdb --yes  # non-interactive
  ```

---

## 7. Repository Structure

| Path | Description |
| :--- | :--- |
| `configs/kernel-featheros.config` | Linux 7.3.4 kernel config fragment (VirtIO GPU/BLK/NET, DRM, zRAM LZ4, cgroups) |
| `src/ai-daemon/featherd.c` | System AI daemon listening on `/run/feather/ai.sock` (SLM + VLM dispatch) |
| `src/tools/feather-ai.c` | Streaming JSON-RPC CLI client (`status`, `ask`, `run`, `diagnose`, `inspect`) |
| `src/tools/feather-capture.c` | Framebuffer (`/dev/fb0`) & DRM/KMS screen capture tool |
| `src/tools/feather-rag` | Indexed local file RAG (`feather-rag index` + ranked retrieval) |
| `src/tools/feather-install` | OS disk installer (MBR BIOS + GPT UEFI, `ext4`, GRUB, `--yes` mode) |
| `src/include/feather/ai.h` | Native C AI SDK header installed to `/usr/include/feather/ai.h` |
| `examples/feather-sdk/` | Sample GTK3 + `<feather/ai.h>` app (`hello-ai.c` + `Makefile`) |
| `src/desktop/` | Native GTK3/Wayland suite (`feather-login`, `feather-oobe`, `feather-hud`, `feather-control`, `feather-apps`, `feather-store`, `feather-settings`, `feather-welcome`, `feather-install-gui`, `feather-net`, `feather-monitor`, `feather-assistant`, `feather-auth`, `feather-power`) |
| `scripts/build_data_disk.sh` | Builds `build/featheros-data.img` (1 GB `ext4` with SmolLM2 + SmolVLM) |
| `scripts/build_desktop_rootfs.sh` | Builds `build/featheros-root.squashfs` + `boot_initramfs.cpio.gz` (Alpine Musl + `labwc` + `waybar` + `epiphany` + AI Core; supports `WITH_DEFAULT_SLM=1`, `WITH_VULKAN=1`, `WITH_FIRMWARE=1`) |
| `scripts/build_iso.sh` | Builds `build/featheros.iso` (hybrid BIOS+UEFI GRUB ISO) |
| `scripts/test_boot.sh` / `test_install.sh` | Automated headless QEMU boot smoke test & installer QA checks |
| `scripts/run_qemu_gui.bat` / `run_iso.bat` / `run_installed_disk.bat` | Windows QEMU launchers for direct boot, live ISO, and installed HDD |

[def]: https://img.shields.io/badge/Arch-x86__64-orange.svg
