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

## Screenshots & Demo

<p align="center">
  <img src="docs/featheros-demo.gif" alt="FeatherOS Live Boot & Desktop Demo" width="800"/>
</p>

<p align="center">
  <em>Boot-to-desktop walkthrough captured from FeatherOS in QEMU — <a href="docs/featheros-demo.mp4">Download MP4 Video (docs/featheros-demo.mp4)</a></em>
</p>

| GRUB Boot Menu | Live KDE Plasma 6 Desktop | FeatherOS App Launcher |
| :---: | :---: | :---: |
| ![GRUB Boot Menu](docs/screenshots/01-grub-boot.png) | ![Live Desktop](docs/screenshots/02-desktop-live.png) | ![App Launcher](docs/screenshots/03-app-launcher.png) |

---

## Table of Contents

1. [Architecture Overview](#1-architecture-overview)
2. [Key Capabilities](#2-key-capabilities)
3. [Quick Start — Build & Boot](#3-quick-start--build--boot)
4. [Installation Flow (Live ISO to Installed Desktop)](#4-installation-flow-live-iso-to-installed-desktop)
5. [Package Suite (`packages/`)](#5-package-suite-packages)
6. [Repository Structure](#6-repository-structure)
7. [Build Pipeline & Caching](#7-build-pipeline--caching)
8. [Documentation, Security & Changelog](#8-documentation-security--changelog)
9. [License & Attribution](#9-license--attribution)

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
        Virt["KVM / VirtIO / VFIO + DRM/KMS + Vulkan"]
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

- **Native Local AI Subsystem & Agentic Kernel (`featheros-ai`, `featheros-llama`):**
  - `featherd` (`systemd` service listening on `/run/feather/ai.sock`) dispatches local SLM (**`Qwen2.5-0.5B-Instruct`**) and VLM (**`SmolVLM-256M-Instruct`**) inference via bundled `llama.cpp` (`llama-server`, `llama-cli`, `llama-mtmd-cli`) out of the box, with rolling multi-turn memory and `300s` idle auto-unload.
  - `feather-hud` floating prompt bar, `feather-assistant` full chat + `/run` & `/agent` step-confirmed execution, `feather-ai` streaming CLI, `feather-rag` local file search, `feather-model` GGUF manager, `feather-capture`, and `/usr/include/feather/ai.h` C SDK.
  - `feather-agent-exec` runs agent commands inside a `Landlock` + `seccomp-bpf` + `cgroups v2` sandbox with a SHA-256 hash-chained ledger; `feather-kernel-guard` monitors PSI, thermals, battery, and gaming/VM sessions to auto-yield `featherd` and run Boot Doctor checks.
- **Custom Linux `7.3.4` Kernel (`kernel/`):**
  - Packaged natively as `linux-image-7.3.4-featheros` with `systemd`, `dracut` (`dmsquash-live`), `KVM`, `AppArmor`, `Landlock`, `eBPF`/`sched_ext`, `fanotify`/`io_uring`, `TPM 2.0`, `Btrfs`, `dm-crypt`/`dm-verity`, `DRM`/`simpledrm`, `overlayfs`, and `zRAM`.
- **Polished KDE Plasma 6 Desktop (`packages/featheros-*`):**
  - SDDM display manager, custom KWin shell & taskbar (`featheros-shell`), Settings (`featheros-settings`), Software Store (`featheros-store`), Files (`featheros-files`), Terminal, Mail, Notes, Music, Videos, PDF, Office, Voice (`whisper.cpp`), and Calamares installer.
- **Seamless Windows Mode & Gaming:**
  - `featheros-winmode` + `featheros-rdp` runs Windows 11 Pro inside a managed KVM virtual PC and renders Windows apps side-by-side as native desktop windows via FreeRDP3 RemoteApp.
  - `featheros-proton` configures Steam & Proton out of the box.
- **Resilience & Security:**
  - Kicksecure `security-misc` kernel/userspace hardening, AppArmor profiles (`featheros-protect`), LUKS2 encryption, and Btrfs snapshot auto-rollback (`featheros-recovery`).

---

## 3. Quick Start — Download, Build & Boot

### Download Prebuilt ISO (`v2.6.0`)
Download the 3 release files from **[FeatherOS v2.6.0](https://github.com/nivas4506/FeatherOS/releases/tag/v2.6.0)** into the same folder (`featheros-0.1.29-amd64.iso.part.aa`, `featheros-0.1.29-amd64.iso.part.ab`, and `featheros-0.1.29-amd64.iso.sha256`), then join them into a single `.iso`:

**Windows (CMD):**
```cmd
copy /b featheros-0.1.29-amd64.iso.part.aa + featheros-0.1.29-amd64.iso.part.ab featheros-0.1.29-amd64.iso
```

**Linux / macOS:**
```bash
cat featheros-0.1.29-amd64.iso.part.* > featheros-0.1.29-amd64.iso
sha256sum -c featheros-0.1.29-amd64.iso.sha256
```

- **What's new in `v2.6.0`:** Built-in **NVMe + Intel VMD + eMMC/SD + USB UAS** storage drivers in Linux `7.3.4`, fixed local `Qwen2.5-0.5B` SLM inference (`featherd` waits up to 30s for `llama-server /health` HTTP `200` and uses updated `llama.cpp b13171` CLI flags), **20 GB** minimum install disk threshold (`23 GB` free on Windows for dual boot), and a complete **13-step first-boot OOBE onboarding wizard** (Welcome → Language → Country & Region → Keyboard → Network → License → User Account → Password/PIN → Privacy & Security → Date & Time → System Updates → Personalisation → Desktop Launch).
- **Real PC:** Flash `featheros-0.1.29-amd64.iso` to USB with **Rufus** (**DD Image mode**), **Balena Etcher**, or **Ventoy**, disable **Secure Boot** in BIOS/UEFI, and boot from USB.
- **Virtual Machine:** Attach `featheros-0.1.29-amd64.iso` with `4 GB` RAM (`2 GB` minimum) and a `25 GB+` virtual disk (`20 GB` minimum) if installing.

---

### Build from Source — Prerequisites
- **Host OS:** Windows 10/11 (with Docker Desktop + WSL 2) or Linux (`x86_64`, Docker Engine)
- **Resources:** 16 GB+ RAM and ~35 GB free disk space recommended for full ISO builds
- **Optional:**
  - **WSL 2 Ubuntu** (on Windows, only needed when rebuilding the custom `7.3.4` kernel `.deb`)
  - **QEMU** (for boot-testing the generated live ISO via `tools/run_qemu_iso.bat`)

### Step 1: Build Custom Linux `7.3.4` Kernel `.deb` *(Optional if already in `kernel/debs/`)*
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
Outputs `out/featheros-0.1.29-amd64.iso` and `out/featheros-0.1.29-amd64.iso.sha256`.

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

## 4. Installation Flow (Live ISO to Installed Desktop)

FeatherOS uses a customized **Calamares 3.3** installer (`packages/featheros-installer`) designed around **LUKS2 + Argon2id encryption**, **Btrfs snapshot rollback**, and **first-boot account setup** (`featheros-setup`).

```mermaid
flowchart LR
    Boot["1. Live ISO Boot (GRUB BIOS/UEFI)"] --> Launch["2. Launch Install FeatherOS"]
    Launch --> Licence["3. Licence & Readiness Checks"]
    Licence --> Keyboard["4. Keyboard & Locale"]
    Keyboard --> Partition["5. Partitioning (EFI + /boot + Btrfs Root)"]
    Partition --> Encrypt["6. LUKS2 Passphrase & Recovery Key"]
    Encrypt --> Exec["7. Unpack Rootfs, Subvolumes & GRUB"]
    Exec --> FirstBoot["8. Reboot -> featheros-setup (13-Step OOBE Onboarding)"]
```

### Interactive Installer Steps
1. **Live Boot & Launch:** Boot `out/featheros-0.1.29-amd64.iso` (USB or `tools/run_qemu_iso.bat`) and open **Install FeatherOS** (`install-featheros`).
2. **Licence (`notesqml@licence`):** Review and accept the licence terms before any disk changes are allowed.
3. **Before We Start (`welcomeq` & `localeq`):** Hardware/storage readiness checks; language and time zone follow the live boot selection.
4. **Keyboard (`keyboardq`):** Select the system keyboard layout.
5. **Where to Install (`partition`):** Choose **Erase disk**, **Install alongside**, or **Manual partitioning**. The default **GPT** layout creates:
   - **EFI System Partition (`/boot/efi`):** `512 MiB` FAT32 on UEFI (or `1 MiB` `bios_grub` on BIOS).
   - **Boot Partition (`/boot`):** `1 GiB` unencrypted `ext4` so `dracut` can unlock the encrypted root with Argon2id.
   - **Root Partition (`/`):** Remaining disk space (`20 GiB` minimum) formatted as **Btrfs** inside **LUKS2** encryption, using a swap file (`/@swap`) rather than a swap partition.
6. **Encryption (`notesqml@encryption`):** Set the disk encryption passphrase (or opt out) and generate a **recovery key** (`featherosrecovery`).
7. **Install Execution (`summaryq` → `exec` → `finishedq`):**
   - Mounts Btrfs subvolumes with `compress=zstd:1` (`/@`, `/@home`, `/@snapshots`, `/@log`, `/@cache`, `/@tmp`, `/@winmode`, `/@libvirt`, `/@reset`, `/@swap`) and disables Copy-on-Write (`nocow`) on `/@winmode` and `/@libvirt`.
   - Unpacks the live squashfs rootfs, configures `fstab`, locale, keyboard, network, and installs GRUB (`bootloader`) and recovery hooks (`finalize`).
8. **First Boot (`featheros-setup`):** Full 13-step onboarding (Welcome, Language, Country & Region, Keyboard, Wi-Fi/Ethernet, License, User Account, Password/PIN, Privacy & Security, Date & Time, System Updates, Personalisation, Desktop Launch) runs on the **first boot** of the installed system rather than inside Calamares, followed by the KDE Plasma 6 desktop.

---

## 5. Package Suite (`packages/`)

FeatherOS includes **48 native Debian source packages** built automatically during the ISO pipeline:

| Category | Packages |
| :--- | :--- |
| **AI & Voice** | `featheros-ai`, `featheros-llama`, `featheros-voice` |
| **Desktop & Shell** | `featheros-base`, `featheros-branding`, `featheros-desktop`, `featheros-desktop-view`, `featheros-edgewidgets`, `featheros-fluent-icons`, `featheros-launch`, `featheros-overlays`, `featheros-shell`, `featheros-system-dialogs`, `featheros-ui`, `featheros-welcome` |
| **Native Apps** | `featheros-archive`, `featheros-files`, `featheros-mail`, `featheros-music`, `featheros-notes`, `featheros-office`, `featheros-pdf`, `featheros-store`, `featheros-taskmanager`, `featheros-terminal`, `featheros-videos` |
| **Windows & Gaming** | `featheros-appbridge`, `featheros-proton`, `featheros-rdp`, `featheros-winmode` |
| **Security & Recovery** | `featheros-backup`, `featheros-protect`, `featheros-recovery`, `featheros-report` |
| **System, Hardware & Installer** | `featheros-captdriver`, `featheros-capture`, `featheros-cooler`, `featheros-helpers`, `featheros-installer`, `featheros-lighting`, `featheros-link`, `featheros-live`, `featheros-portal`, `featheros-remote`, `featheros-settings`, `featheros-setup`, `featheros-startup`, `featheros-zlib-ng` |

---

## 6. Repository Structure

```text
FeatherOS/
├── .github/workflows/          # CI workflow (build.yml)
├── benchmarks/                 # Startup & runtime benchmark scripts
├── branding/                   # Master SVG logos, wallpapers & CREDITS.md
├── build/                      # Docker ISO builder, rootfs hooks, Debian patches & keys
│   ├── Dockerfile              # Debian 13 (Trixie) builder image definition
│   ├── build.sh                # Main end-to-end live ISO build pipeline
│   ├── incremental.sh          # Content-addressed .deb & rootfs incremental cache
│   ├── packages.list           # Base Debian + featheros-* package manifest
│   ├── hooks/                  # Chroot customization hooks (locale, SDDM, initramfs, slimming)
│   ├── iso/                    # GRUB live boot menu & xorriso hybrid BIOS/UEFI packer
│   └── patches/                # Upstream patches (Calamares, KIO, Kvantum, FreeRDP3, Plasma, etc.)
├── docs/                       # Architecture documentation (FEATHEROS_ARCHITECTURE.md) & banner
├── examples/feather-sdk/       # Sample C/GTK3 app built against <feather/ai.h>
├── kernel/                     # Custom Linux 7.3.4 kernel config fragments & .deb builder
│   ├── build-kernel-deb.sh     # Builds linux-image-7.3.4-featheros .deb
│   ├── kernel-featheros.config # Core hardware, VirtIO, DRM & zRAM config
│   └── kernel-featheros-debian.config # systemd, dracut, AppArmor, Btrfs, KVM & LUKS2 config
├── packages/                   # 48 native Debian source packages (featheros-*)
├── src/                        # FeatherOS Native C AI Core & GTK3 Assistants
│   ├── ai-daemon/featherd.c    # System AI daemon (/run/feather/ai.sock)
│   ├── desktop/                # feather-hud.c, feather-assistant.c, feather-theme.h, feather-ui.h
│   ├── include/feather/ai.h    # Public C AI SDK header
│   └── tools/                  # feather-ai.c, feather-rag, feather-capture.c
├── tools/                      # Developer helpers (fetch-rebuilds.sh, run_qemu_iso.bat)
├── build-iso.ps1               # Windows PowerShell ISO build entrypoint
├── build-iso.sh                # Linux/macOS Bash ISO build entrypoint
├── CHANGELOG.md                # Release & build changelog
├── LICENSE                     # GNU General Public License v3.0
└── SECURITY.md                 # Security architecture & vulnerability reporting policy
```

---

## 7. Build Pipeline & Caching

1. **Docker Builder (`featheros-builder:latest`):** Built from `build/Dockerfile` on `debian:trixie` with Qt6, KF6, KWin, and ISO tooling.
2. **Persistent Docker Volumes:** `build-iso.ps1` / `build-iso.sh` mount four named volumes (`featheros-work`, `featheros-cache`, `featheros-rebuilds`, `featheros-ccache`) so incremental builds reuse unchanged `.deb` packages, compiler caches, and upstream Debian rebuilds.
3. **Patched Debian Rebuilds (`tools/fetch-rebuilds.sh`):** Fetches or builds patched upstream Debian packages (Calamares, FreeRDP3, KIO, Kvantum, LibreOffice, Plasma Workspace, `security-misc`, etc.) with `FEATHEROS_PATCH_COUNTS` verification.
4. **Rootfs & Live ISO Packing:** `mmdebstrap` constructs the Debian Trixie rootfs with custom hooks (`build/hooks/`), compresses it with `mksquashfs` (`zstd`), and writes a hybrid BIOS/UEFI bootable ISO via `xorriso`.

---

## 8. Documentation, Security & Changelog

- **Architecture Guide:** [docs/FEATHEROS_ARCHITECTURE.md](docs/FEATHEROS_ARCHITECTURE.md)
- **Agentic Kernel Roadmap:** [plan.md](plan.md)
- **Changelog:** [CHANGELOG.md](CHANGELOG.md)
- **Security Policy:** [SECURITY.md](SECURITY.md)
- **CI Workflow:** [.github/workflows/build.yml](.github/workflows/build.yml)
- **Branding Credits:** [branding/CREDITS.md](branding/CREDITS.md)

---

## 9. License & Attribution

FeatherOS is distributed under the **GNU General Public License v3.0** — see [LICENSE](LICENSE).

- Built upon **Debian GNU/Linux (Trixie)**, **KDE Plasma 6**, **Kicksecure**, **Calamares**, **FreeRDP3**, and the **Linux 7.3.4 Kernel**. See [branding/CREDITS.md](branding/CREDITS.md) for font, icon, and artwork attributions.
