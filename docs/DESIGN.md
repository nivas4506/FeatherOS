# FeatherOS Design System (`DESIGN.md`) — Wild OS–Inspired Edition

> **Goal:** Bring the clean, modern Windows/KDE Plasma 6–inspired ergonomics of Wild OS (unified bottom taskbar, Start Menu with pinned apps, frosted-glass panels, crisp window snap layouts, and accessible system controls) to FeatherOS's lightweight **GTK3 + `labwc` + `waybar`** stack.

---

## 1. Visual Identity & Color Tokens

| Token | Hex / Value | Usage |
| :--- | :--- | :--- |
| `--bg-canvas` | `#0b0f1c` | Desktop & window base background |
| `--bg-surface` | `rgba(15, 23, 42, 0.88)` | Frosted panels, taskbar, Start Menu, Control Center |
| `--bg-card` | `rgba(255, 255, 255, 0.05)` | Cards, quick-toggle tiles, app grid tiles |
| `--bg-card-hover` | `rgba(56, 189, 248, 0.16)` | Hover states on tiles & taskbar buttons |
| `--accent-primary` | `#2563eb` | Primary CTA, Start button, active window indicator |
| `--accent-ai` | `#38bdf8` | Feather AI highlights, HUD border, AI badges |
| `--text-primary` | `#f1f5f9` | Headings, active labels |
| `--text-secondary` | `#94a3b8` | Subtitles, system metrics, dim labels |
| `--border-subtle` | `rgba(148, 163, 184, 0.20)` | 1px window/panel dividers & card borders |
| `--danger` | `#ef4444` / `#ff6b6b` | Power Off, Factory Reset, destructive actions |

---

## 2. Typography & Radii

- **UI Font:** `Inter`, `DejaVu Sans`, `sans-serif` (`12px–13px` body, `15px–18px` headers).
- **Monospace Font:** `JetBrains Mono`, `DejaVu Sans Mono`, `monospace` (`11px` telemetry, terminal, logs).
- **Corner Radii:**
  - Windows, Start Menu, Control Center, HUD: `12px–14px`
  - Cards & App Tiles: `10px`
  - Taskbar Pills & Buttons: `8px`

---

## 3. Desktop Shell Layout (Unified Bottom Taskbar)

```text
+-----------------------------------------------------------------------------------+
|                                                                                   |
|                              Desktop / App Windows                                |
|                                                                                   |
|   [ ❖ Start ] [ ✦ AI ] [ 🌐 ] [ 📁 ] [ >_ ] [ 📦 ]   [ Active Windows ]   [Tray]   |
+-----------------------------------------------------------------------------------+
```

- **Height:** `42px`, anchored to `bottom` (`waybar`).
- **Left Zone:** `❖ Start` (`feather-apps`), `✦ AI` (`feather-assistant`), pinned quick-launch icons (`🌐` Browser, `📁` Files, `>_` Terminal, `📦` Software), and `1·2·3·4` workspace indicator.
- **Center Zone:** `wlr/taskbar` showing running apps with `16px` Papirus-Dark icons, active pill highlight (`rgba(37, 99, 235, 0.34)`), click-to-focus, and middle-click-to-close.
- **Right Zone:** Compact telemetry (`CPU`, `RAM`, `NET`, `Vol`), `✦ Control` (`feather-control`), `⚙` (`feather-settings`), `Clock` (time + date with calendar tooltip), and `⏻ Power` (`feather-power`).

---

## 4. Core Surfaces

### A. Start Menu (`feather-apps`)
- **Top:** Search bar supporting app/file search plus `> cmd`, `? prompt`, and `= math`.
- **Pinned Strip:** 6 one-click tiles (`🌐 Web`, `📁 Files`, `>_ Terminal`, `✦ AI Overlay`, `📦 Software`, `⌨ Shortcuts`).
- **Main Body:** Category sidebar (`All`, `AI & Internet`, `Office`, `Development`, `Media`, `System`) + 4-column icon grid.
- **Footer:** `user@featheros` identity on left; `Settings`, `Lock`, and `Power` buttons on right.

### B. Quick Control Center (`feather-control`)
- **2×3 Toggle Grid:** Wi-Fi/Net, Bluetooth, Do Not Disturb, Night Light (`wlsunset`), Screenshot, AI Overlay.
- **Sliders:** Volume (`pamixer`) and Brightness (`brightnessctl`).
- **Notification History:** Scrollable `makoctl history` feed with **Clear All**.

### C. Window Management (`labwc`)
- **Server-side decorations:** `FeatherDark` theme, `6px–8px` rounded corners, crisp `#2563eb` active titlebar border.
- **Snap Shortcuts:** `Super+Left` / `Super+Right` (50/50 split), `Super+Up` (Maximize), `Super+F` (Fullscreen), `Super+1..4` (Workspaces).

---

## 5. Design Tokens in Code

- **Shared GTK3 Theme:** [feather-theme.h](file:///C:/Users/A/OneDrive/Documents/FeatherOS/src/desktop/feather-theme.h) & [feather-ui.h](file:///C:/Users/A/OneDrive/Documents/FeatherOS/src/desktop/feather-ui.h)
- **Taskbar Config & CSS:** [build_desktop_rootfs.sh](file:///C:/Users/A/OneDrive/Documents/FeatherOS/scripts/build_desktop_rootfs.sh) (`waybar/config.jsonc`, `waybar/style.css`, `labwc/rc.xml`)
- **Start Menu:** [feather-apps.c](file:///C:/Users/A/OneDrive/Documents/FeatherOS/src/desktop/feather-apps.c)
