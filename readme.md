<p align="center">
  <img src="docs/banner.png" alt="FeatherOS Banner" width="600"/>
</p>

<div align="center">

# FeatherOS

**AI-Native Desktop Linux Distribution — Custom Linux 7.3.4 Kernel · KDE Plasma 6 · Seamless Windows Mode**

[![License: GPL-3.0](https://img.shields.io/badge/License-GPL--3.0-blue.svg)](LICENSE)
[![Kernel: Linux 7.3.4](https://img.shields.io/badge/Kernel-Linux%207.3.4-green.svg)](kernel/)
[![Base: Debian 13 Trixie](https://img.shields.io/badge/Base-Debian%2013%20Trixie-crimson.svg)](https://www.debian.org/)
[![Desktop: KDE Plasma 6](https://img.shields.io/badge/Desktop-KDE%20Plasma%206-1d99f3.svg)](https://kde.org/plasma-desktop/)
[![Arch: x86_64](https://img.shields.io/badge/Arch-x86__64-orange.svg)](#)

</div>

> **Vision:** Combine a custom, hardware-accelerated **Linux 7.3.4** kernel and FeatherOS's native C/GTK **Local AI Core** (`featherd`, `feather-ai`, `feather-hud`, `feather-assistant`, `feather-rag`, `<feather/ai.h>`) with a full **Debian 13 (Trixie) + KDE Plasma 6 + SDDM** desktop featuring seamless **Windows 11 Pro RemoteApp mode**, **Steam/Proton**, **Kicksecure + AppArmor hardening**, **LUKS2 encryption**, and **Btrfs automatic rollback**.

---

## 1. Architecture Overview

```mermaid
flowchart TD
    subgraph Desktop_Layer ["Desktop & App Layer (KDE Plasma 6 + SDDM)"]
        Shell["featheros-shell / Taskbar / Launch / Settings / Files"]
        AI_UI["Feather AI HUD (feather-hud) & Assistant (feather-assistant)"]
        WinMode["Windows Mode (featheros-winmode + FreeRDP3 RemoteApp)"]
        Gaming["Native Steam & Proton (featheros-proton)"]
    end

    subgraph AI_Core ["FeatherOS Local AI Core (packages/featheros-ai)"]
        Daemon["featherd.service (/run/feather/ai.sock)"]
        CLI["feather-ai CLI & feather-rag Local Indexer"]
        SDK["Native C SDK (/usr/include/feather/ai.h)"]
        Models["Local GGUF Models (SmolLM2 / Qwen2.5 / SmolVLM)"]
    end

    subgraph System_Base ["Hardened System Base (Debian 13 Trixie)"]
        SDDM["SDDM + systemd-logind + PipeWire + Wayland"]
        Security["Kicksecure security-misc + AppArmor + Firewall"]
        Storage["LUKS2 Full-Disk Encryption + Btrfs Auto-Rollback"]
        Installer["Calamares Graphical Installer (featheros-installer)"]
    end

    subgraph Kernel_Layer ["Custom FeatherOS Linux 7.3.4 Kernel"]
        KCore["linux-image-7.3.4-featheros (x86_64)"]
        Virt["KVM / VirtIO /VFIO + DRM/KMS + Vulkan"]
        ZRAM["zRAM (LZ4/ZSTD) + CGroup v2 + EFI Stub"]
    end

    AI_UI -->|UNIX Socket JSON-RPC| Daemon
    CLI -->|UNIX Socket JSON-RPC| Daemon
    SDK --> Daemon
    Daemon --> Models
    Desktop_Layer --> System_Base
    AI_Core --> System_Base
    System_Base --> Kernel_Layer
```

---

## 2. Key Capabilities

- **Native Local AI Subsystem (`featheros-ai`):**
  - `featherd` (`systemd` service listening on `/run/feather/ai.sock`) dispatches local SLM and VLM inference with rolling multi-turn memory.
  - `feather-hud` floating prompt bar, `feather-assistant` full chat + `/run` & `/agent` step-confirmed execution, `feather-ai` streaming CLI, `feather-rag` local file search, and `/usr/include/feather/ai.h` C SDK.
- **Custom Linux `7.3.4` Kernel (`kernel/`):**
  - Packaged natively as `linux-image-7.3.4-featheros` with `systemd`, `dracut` (`dmsquash-live`), `KVM`, `AppArmor`, `Btrfs`, `dm-crypt`/`dm-verity`, `DRM`/`simpledrm`, and `zRAM`.
- **Polished KDE Plasma 6 Desktop (`packages/featheros-*`):**
  - SDDM display manager, custom KWin shell & taskbar (`featheros-shell`), Settings (`featheros-settings`), Software Store (`featheros-store`), Files (`featheros-files`), Terminal, Mail, Notes, Music, Videos, PDF, Office, Voice (`whisper.cpp`), and Calamares installer.
- **Seamless Windows Mode & Gaming:**
  - `featheros-winmode` + `featheros-rdp` runs Windows 11 Pro inside a managed KVM virtual PC and renders Windows apps side-by-side as native desktop windows via FreeRDP3 RemoteApp.
  - `featheros-proton` configures Steam & Proton out of the box.
- **Resilience & Security:**
  - Kicksecure `security-misc` kernel/userspace hardening, AppArmor profiles (`featheros-protect`), LUKS2 encryption, and Btrfs snapshot auto-rollback (`featheros-recovery`).

---

## 3. Quick Start — Build & Boot

### Prerequisites
- **Docker Desktop** (WSL 2 backend on Windows, or Docker Engine on Linux)
- **WSL 2 Ubuntu** (on Windows, only needed when rebuilding the custom `7.3.4` kernel `.deb`)
- **QEMU** (optional, for boot-testing the live ISO)

### Step 1: Build Custom Linux `7.3.4` Kernel `.deb` (Optional if already in `kernel/debs/`)
```bash
# Inside WSL Ubuntu or native Linux:
bash kernel/build-kernel-deb.sh
```
Outputs `kernel/debs/linux-image-7.3.4-featheros_7.3.4-featheros1_amd64.deb`, which `build/build.sh` automatically injects into the ISO.

### Step 2: Build the FeatherOS Live ISO
**Windows (PowerShell):**
```powershell
# Full build (or --incremental to reuse cached packages & rootfs):
.\build-iso.ps1 --incremental
```

**Linux / WSL:**
```bash
./build-iso.sh --incremental
```
Outputs `out/featheros-0.1.27-amd64.iso` and `out/featheros-0.1.27-amd64.iso.sha256`.

### Step 3: Boot-Test in QEMU
```powershell
.\tools\run_qemu_iso.bat
```

### Using FeatherOS AI Tools Inside the OS
```bash
feather-ai status
feather-ai ask "Explain Linux zRAM in one sentence"
feather-rag index && feather-rag "How does snapshot recovery work?"
feather-ai diagnose
feather-hud &          # Floating AI prompt bar
feather-assistant &    # Full GTK3 AI Assistant + Safe Agent mode
```

---

## 4. Repository Structure

```text
FeatherOS/
├── build/                      # Docker ISO builder, rootfs hooks, Debian patches & keys
│   ├── Dockerfile              # Debian 13 (Trixie) builder image definition
│   ├── build.sh                # Main end-to-end live ISO build pipeline
│   ├── incremental.sh          # Content-addressed .deb & rootfs incremental cache
│   ├── packages.list           # Base Debian + featheros-* package manifest
│   ├── hooks/                  # Chroot customization hooks (locale, SDDM, initramfs, slimming)
│   ├── iso/                    # GRUB live boot menu & xorriso hybrid BIOS/UEFI packer
│   └── patches/                # Upstream patches (Calamares, KIO, Kvantum, FreeRDP3, Plasma)
├── packages/                   # 47 native Debian source packages (featheros-*)
│   ├── featheros-ai/           # Packaging for featherd, feather-ai, feather-hud, feather-assistant, SDK
│   ├── featheros-base/         # OS identity (/etc/os-release), apt pins & core config
│   ├── featheros-branding/     # Icons, Plymouth splash, GRUB theme & wallpapers
│   ├── featheros-desktop/      # KDE Plasma 6 + SDDM session & desktop defaults
│   ├── featheros-installer/    # Calamares installer branding & modules
│   ├── featheros-recovery/     # Btrfs snapshot & automatic boot rollback
│   ├── featheros-settings/     # Unified System Settings app
│   ├── featheros-shell/        # Custom KWin effects, panel & window management
│   ├── featheros-winmode/      # Seamless Windows 11 Pro KVM + RemoteApp integration
│   └── ...                     # Full suite (files, store, terminal, voice, rdp, proton, etc.)
├── src/                        # FeatherOS Native C AI Core & GTK3 Assistants (untouched)
│   ├── ai-daemon/featherd.c    # System AI daemon (/run/feather/ai.sock)
│   ├── desktop/                # feather-hud.c, feather-assistant.c, feather-theme.h, feather-ui.h
│   ├── include/feather/ai.h    # Public C AI SDK header
│   └── tools/                  # feather-ai.c, feather-rag, feather-capture.c
├── kernel/                     # Custom Linux 7.3.4 kernel config fragments & .deb builder
│   ├── build-kernel-deb.sh     # Builds linux-image-7.3.4-featheros .deb
│   ├── kernel-featheros.config # Core hardware, VirtIO, DRM & zRAM config
│   └── kernel-featheros-debian.config # systemd, dracut, AppArmor, Btrfs, KVM & LUKS2 config
├── branding/                   # Master SVG logos, wallpapers & upstream CREDITS.md
├── examples/feather-sdk/       # Sample C/GTK3 app built against <feather/ai.h>
├── tools/                      # Developer helpers (fetch-rebuilds.sh, run_qemu_iso.bat)
├── benchmarks/                 # Startup & runtime benchmark scripts
├── docs/                       # Architecture docs, banner & upstream design references
├── build-iso.ps1               # Windows PowerShell ISO build entrypoint
└── build-iso.sh                # Linux/macOS Bash ISO build entrypoint
```

---

## 5. License & Attribution

FeatherOS is distributed under the **GNU General Public License v3.0** — see [LICENSE](LICENSE).

- Desktop shell, installer, recovery, Windows mode, and Debian 13 build infrastructure are derived from **[Wild OS (`wildorigins/wildos`)](https://github.com/wildorigins/wildos)** (GPL-3.0); see [branding/CREDITS.md](branding/CREDITS.md) and [docs/wildos-upstream/](docs/wildos-upstream/).
- Built upon **Debian GNU/Linux**, **KDE Plasma**, **Kicksecure**, and the **Linux Kernel**.
