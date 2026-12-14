# FeatherOS Changelog

## v2.4.0 (2026-12-14)

- **Hardware-Adaptive Calamares Installer (`packages/featheros-installer`)**: Lowered `requiredStorage` to `20 GiB` in `welcomeq.conf`, and added host GPU/RAM/CPU/chassis detection in `finalize-target` that writes `/etc/featheros/hardware-profile.json`, applies `i915.enable_psr=0` on Intel GPUs only, and configures RAM-scaled `featherd.service` + `feather-kernel-guard` systemd drop-ins.
- **Front-and-Center Feather AI Experience (`packages/featheros-ai`, `packages/featheros-branding`)**: Pinned **Feather AI Assistant** and **Feather HUD** directly onto the bottom dock and Start Menu (`main.xml`, `org.kde.plasma.desktop-layout.js`) with the FeatherOS AI icon (`featheros-ai.svg`), plus automatic KDE `Meta+Space` (HUD) and `Meta+A` (Assistant) shortcuts.

## v2.3.0 (2026-12-14)

- **Real-Hardware Laptop Wi-Fi, Bluetooth, Audio & Touchpad Drivers (`Linux 7.3.4`)**: Enabled compressed `.zst`/`.xz` firmware loading (`CONFIG_FW_LOADER_COMPRESS_ZSTD`, `CONFIG_FW_LOADER_COMPRESS_XZ`), `rtw89` (`8852be`/`8852ae`/`8852ce`/`8922ae`), `rtw88`, `iwlwifi`/`iwlmvm`, `mt7921e`/`mt7925e`, `ath10k`/`ath11k`/`ath12k`, `btusb`/`btrtl`, Intel SOF audio, and `i2c-hid-acpi` + `hid-multitouch` in `kernel/kernel-featheros-debian.config`.
- **Intel Iris Xe & Modern GPU Graphics Fix**: Built `i915`, `xe`, `amdgpu`, `radeon`, and `nouveau` as loadable modules (`=m`) so GPU firmware loads cleanly from rootfs/initrd, and added `i915.enable_psr=0` to `build/iso/grub.cfg` to prevent Wayland flicker/tearing on Intel Iris Xe laptops.
- **Final Boot Splash & QML Logo Cleanup**: Replaced the last 6 hardcoded `W` paths in `BootHandoff.qml` (splash fly-through mask & spark), `Mark.qml`, `Logo.qml`, `SystemTile.qml`, `Outline.qml`, and `FeatherOSMark.qml` with the FeatherOS Feather + Spark vector paths.

## v2.2.0 (2026-12-13)

- **Bundled Offline SLM & VLM (`packages/featheros-llama`)**: Compiled `llama.cpp` (`b13171`: `llama-server`, `llama-cli`, `llama-mtmd-cli`) and bundled **`Qwen2.5-0.5B-Instruct-Q4_K_M.gguf`** (~469 MiB SLM) + **`SmolVLM-256M-Instruct-Q8_0.gguf` + `mmproj`** (~266 MiB VLM) directly into `amd64.iso` under `/usr/share/feather/models/` for 100% offline neural inference out of the box.
- **Model Manager & Screen Capture (`feather-model`, `feather-capture`)**: Added `feather-model` CLI (`list` / `install` for `qwen2.5-1.5b`, `smollm2-1.7b`, `qwen2.5-3b`, `smolvlm-256m`) and wired `feather-capture` into `packages/featheros-ai` for VLM screen inspection.

## v2.1.0 (2026-12-12)

- **Agentic Kernel Config (`Linux 7.3.4`)**: Enabled `CONFIG_BPF`, `CONFIG_BPF_JIT`, `CONFIG_BPF_EVENTS`, `CONFIG_IKCONFIG_PROC`, `CONFIG_SECURITY_LANDLOCK`, `CONFIG_CGROUP_PIDS`, `CONFIG_CGROUP_CPUACCT`, `CONFIG_SCHED_CLASS_EXT` (`sched_ext`), `CONFIG_FANOTIFY` / `CONFIG_FANOTIFY_ACCESS_PERMISSIONS`, `CONFIG_IO_URING`, and `CONFIG_TCG_TPM` (`TPM 2.0`) in `kernel/kernel-featheros-debian.config`, plus conditional `CONFIG_DEBUG_INFO_BTF` in `kernel/build-kernel-deb.sh`.
- **Kernel-Enforced Capability Sandbox & Action Ledger (`feather-agent-exec`)**: Added `feather-agent-exec` to `packages/featheros-ai` enforcing `PR_SET_NO_NEW_PRIVS`, `seccomp-bpf`, `Landlock`, and `cgroups v2` limits with a SHA-256 hash-chained `agent-ledger.jsonl` audit log.
- **Telemetry, Auto-Yield & Boot Doctor (`feather-kernel-guard`)**: Added `feather-kernel-guard.service` (monitoring PSI, thermals, battery, and gaming/KVM sessions to adjust `featherd.service` CPU quota and produce `/run/feather/boot-doctor.json`) and interactive-first cgroup weights on `featherd.service`.
- **Complete FeatherOS Branding & Documentation**: Replaced remaining `W`-logo SVGs/PNGs across `featheros-installer`, `featheros-ui`, `featheros-store`, `featheros-welcome`, `featheros-winmode`, and `featheros-branding`; added QEMU demo video/screenshots, installation flow, download instructions, and the 11-phase `plan.md` roadmap.

## v2.0.0 (2026-12-05)

- **Debian 13 (Trixie) + KDE Plasma 6 + SDDM Foundation**: Rebuilt FeatherOS on a Debian 13 + KDE Plasma 6 + SDDM architecture with `47` native `featheros-*` Debian source packages and GPL-3.0 licensing.
- **Custom Linux `7.3.4` Kernel `.deb` (`linux-image-7.3.4-featheros`)**: Added `kernel/build-kernel-deb.sh` and `kernel/kernel-featheros-debian.config` (`systemd`, `dracut` `dmsquash-live`, `KVM`, `AppArmor`, `Btrfs`, `dm-crypt`/`dm-verity`, `simpledrm`, `EFI_STUB`) and wired `build/build.sh` to install `7.3.4` in place of Debian's stock `6.12` kernel.
- **Native `featheros-ai` Debian Package**: Packaged the untouched FeatherOS Local AI Stack (`featherd`, `feather-ai`, `feather-hud`, `feather-assistant`, `feather-rag`, `/usr/include/feather/{ai,theme,ui}.h`, `featherd.service`) natively into the Debian 13 live & installed rootfs.
- **Seamless Windows Mode, Proton & System Hardening**: Integrated `featheros-winmode` + `featheros-rdp` (Windows 11 Pro KVM + FreeRDP3 RemoteApp), `featheros-proton` (Steam/Proton), Kicksecure `security-misc` + AppArmor (`featheros-protect`), LUKS2 full-disk encryption, Calamares (`featheros-installer`), and Btrfs automatic boot rollback (`featheros-recovery`).
- **Repository Restructuring**: Archived Alpine v1 shell/init artifacts into `legacy-v1/`, updated CI workflows, and organized root documentation.

## v1.0.0 (2026-12-02)

- **Rolling Multi-Turn AI Memory (`featherd` + `feather-hud`)**: Added rolling conversation context in `featherd`, `feather-ai reset`, and unified `~/.local/share/featheros/chats/session.log` sync between `feather-hud` and `feather-assistant`.
- **Installed-Disk (`-boot c`) GRUB + SquashFS QA**: Extended `scripts/test_install.sh` to format, install GRUB + SquashFS onto a virtual disk, and verify direct `-boot c` booting alongside live ISO and `feather-doctor` checks.
- **Keyboard/Timezone Persistence & `Super+?` Shortcuts**: Applied `/etc/feather-keymap` (`XKB_DEFAULT_LAYOUT`) and `/etc/feather-tz` (`TZ`) on `labwc` startup, and added a **Shortcuts** tab (`Super+?` / `feather-settings --shortcuts`).
- **v1.0.0 Production Polish & Security**: Fixed `-Wformat-truncation` compiler warnings in `feather-apps.c`, fixed `doas /sbin/poweroff -f` & Waybar/Dock `⏻ Power` visibility, added `/usr/bin/feather-doctor`, and enabled a default-drop inbound `nftables` firewall (`/etc/nftables.nft`).

## v0.9.0 (2026-12-01)

- **First-Boot Setup Wizard (`feather-oobe`)**: Added GTK3 Out-of-Box Experience on first desktop boot to create a custom user account, password, hostname, timezone, and keyboard layout (with 1-click Skip).
- **Pre-Installed Wayland Web Browser**: Bundled `epiphany` (with `netsurf` fallback) directly in the ISO and added a **Web** launcher button to the bottom Waybar dock.
- **Persistent AI Chat History & Safe Agent Mode**: Added `~/.local/share/featheros/chats/session.log` persistence across restarts and `/agent <goal>` step-approved RAG + POSIX automation in `feather-assistant`.
- **Installer Automation & QA**: Added non-interactive `--yes` support to `feather-install` and shell syntax + `--yes` verification in `scripts/test_install.sh`.

## v0.8.0 (2026-11-30)

- **System-Wide AI Overlay (`Super+Space` / `feather-hud`)**: Floating prompt bar with **Ask**, **Ask Clipboard**, **Inspect Screen** (`grim` + SmolVLM), and **Open Full Chat** (`Super+A`).
- **Quick Control Center (`Super+C` / `feather-control`)**: Waybar Control Center with Wi-Fi, Bluetooth, Do Not Disturb, Night Light (`wlsunset`), Screenshot, AI Overlay toggles, Volume/Brightness sliders, and `makoctl` notification history.
- **Indexed Local RAG, Model Switcher & `<feather/ai.h>` SDK**: Upgraded `feather-rag` with `feather-rag index` chunked keyword ranking, added a live model/mode switcher in `feather-assistant`, and installed `/usr/include/feather/{ai,ui,theme}.h` with `examples/feather-sdk/Makefile`.
- **Display, Idle Lock, Tiling & UEFI QA**: Added Brightness slider (`brightnessctl`), Night Light (`wlsunset`), and 5-minute `swayidle` auto-lock in Settings, `Super+Left/Right/Up/F` window snap/tiling in `labwc`, and OVMF UEFI boot verification in `scripts/test_install.sh`.

## v0.7.0 (2026-11-30)

-**Non-Root Desktop & Privilege Prompt**: Added `feather-auth` setuid GTK3 authentication prompt, `doas` configuration, and unprivileged `feather` user `labwc` sessions.
-**Offline Voice AI & Local File RAG**: Added `espeak-ng` TTS (**Speak**), `arecord` + `whisper-cli` STT (**Voice**), and `/usr/bin/feather-rag` (**Docs RAG**) in `feather-assistant`.
-**Bottom App Dock & Hardware Firmware**: Added floating bottom Waybar app dock (`dock.jsonc`/`dock.css`) and `WITH_FIRMWARE=1` option (`i915`, `amdgpu`, `iwlwifi`).
-**FeatherOS App SDK & Install Verification**: Added `examples/feather-sdk/hello-ai.c`, `scripts/test_install.sh`, and `build/SHA256SUMS` generation.

- **v0.6 Core Upgrades**: Vulkan GPU option (`WITH_VULKAN=1`), real-time token streaming + `/run` confirmation, atomic SquashFS OTA (`feather-ota`), and `ARCH=aarch64` support.

## v0.5.0 (2026-11-30)

-**System Snapshots & Factory Reset**: Added `/usr/bin/feather-snapshot` CLI and**Snapshots** tab in Settings for OverlayFS backup, restore, and factory reset.
-**Universal Command Palette (`Super+D` / `Super+K`)**: Upgraded `feather-apps` with `> cmd` (Terminal), `? prompt` (Feather AI), `= math` (Calculator + clipboard copy), and live user file search.
-**1-Click Workstation Profiles**: Added **Profiles** tab in `feather-store` (`Essential Desktop`, `Developer Workstation`, `Media & Creative`).

- **Feather AI File & Clipboard Tools**: Added **Attach File** (SLM file summary + SmolVLM image inspection) and **Copy** transcript in `feather-assistant`.
-**Update Checker & Hardware Polish**: Added GitHub Releases update checker in Settings, `bluez` **Bluetooth** tab, Waybar `battery` module, and `mako` OSD notifications on volume/workspace switches.
- **Automated Release Pipeline**: Added `.github/workflows/release.yml` for tag-triggered ISO builds and QEMU smoke tests.

## v0.4.0 (2026-11-29)

### Desktop & Design System

-**Unified GTK3 Design System**: Added `src/desktop/feather-theme.h` and `src/desktop/feather-ui.h` for cohesive dark-glass surfaces, typography (`Inter` / `DejaVu Sans` + `JetBrains Mono`), badges, and modals.
-**Layered Mesh-Aurora Wallpapers**: Replaced flat gradients with 3 layered 1280×720 aurora + geometric wave wallpapers (`Feather Midnight`, `Aurora Teal`, `Obsidian Violet`).
-**Linux-Style App Launcher (`feather-apps`)**: Category sidebar, live search (`Esc` to clear/close), empty-search state, and Papirus-Dark icon grid.

- **Categorized Software Center (`feather-store`)**: Category tabs (`All Apps`, `Internet`, `Office`, `Development`, `Media`, `System`), live `Installed` badges, `Open` actions, and offline recovery banner.
- **Enhanced Display Manager (`feather-login`)**: Frosted-glass card over `wallpaper.png`, dynamic `/etc/passwd` user discovery, `Show`/`Hide` password toggle, Caps Lock warning, 5-attempt cooldown, and power confirmation modal.
- **First-Boot Welcome (`feather-welcome`)**: Quick-launch tour with persistent `Show Welcome on startup` toggle.
- **Waybar, Workspaces & Swaylock**: Added 4 virtual workspaces (`Super+1..4`), `makoctl` Do Not Disturb toggle, and themed `swaylock` config.

### AI Core, Hardware & Tooling

- **Graphical OS Installer (`feather-install-gui`) & UEFI Support**: GTK3 disk installer with live logs + GPT/FAT32/GRUB-EFI support in `feather-install` alongside MBR BIOS.
- **AI Model Manager**: Added `AI Models` tab in `feather-settings` for 1-click Hugging Face SLM/VLM GGUF downloads and `featherd` restart.
- **Network & Wi-Fi Manager (`feather-net`)**: Wired DHCP/ping diagnostics + `iwd`/`iwctl` Wi-Fi scan & connect.
- **AI & Resource Monitor (`feather-monitor`)**: Live CPU, RAM, LZ4 zRAM compression ratio, and `featherd` status.
- **Thunar & Shell AI Hooks**: Right-click `Ask Feather AI` / `Inspect Image with SmolVLM` in Thunar and `why` / `ai-explain` shell helpers.
- **Build & QA**: Added `WITH_DEFAULT_SLM=1` option in `build_desktop_rootfs.sh` and automated headless QEMU smoke test (`scripts/test_boot.sh`).
