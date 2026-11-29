# FeatherOS Changelog

## v0.4.0 (2026-11-29)

### Desktop & Design System
- **Unified GTK3 Design System**: Added `src/desktop/feather-theme.h` and `src/desktop/feather-ui.h` for cohesive dark-glass surfaces, typography (`Inter` / `DejaVu Sans` + `JetBrains Mono`), badges, and modals.
- **Layered Mesh-Aurora Wallpapers**: Replaced flat gradients with 3 layered 1280×720 aurora + geometric wave wallpapers (`Feather Midnight`, `Aurora Teal`, `Obsidian Violet`).
- **Linux-Style App Launcher (`feather-apps`)**: Category sidebar, live search (`Esc` to clear/close), empty-search state, and Papirus-Dark icon grid.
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
