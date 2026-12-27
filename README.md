# Atoll — Cross-Platform Dynamic Island & Desktop HUD

[![License: GPL v3](https://img.shields.io/badge/License-GPLv3-blue.svg)](LICENSE)
[![C++20](https://img.shields.io/badge/C%2B%2B-20-00599C.svg)](CMakeLists.txt)
[![Qt 6](https://img.shields.io/badge/Qt-6%20%2F%20QML-41CD52.svg)](CMakeLists.txt)
[![Platform](https://img.shields.io/badge/Platform-Linux%20(X11%20%2F%20Wayland)%20%7C%20Windows-89B4FA.svg)](#installation)

**Atoll** is a native, lightweight, high-performance **Dynamic Island & Desktop HUD** written in **C++20** and **Qt 6 / QML** for **Linux (X11 & Wayland)** and **Windows 10/11**, inspired by and faithfully modeled on [BrimDeck](https://github.com/MoFeng2223/BrimDeck).

Built for ultra-low idle CPU (~0% idle) and RAM usage with hardware-accelerated spring animations, Atoll stays out of your way until you hover, click, drag files onto it, or summon it with `Alt+Space`.

---

## Features

### Dynamic Island Shell & Customization
- **3 Collapsed Styles:** `Notch` (concave top-edge silhouette), `Capsule` (floating pill), and `Indicator` (minimal progress bar).
- **Flexible Placement & Free Drag:** Dock to `Top`, `Bottom`, `Taskbar`, **Vertical `Left` / `Right` side dock**, or **drag freely anywhere on the screen** (from either the collapsed pill or the expanded panel header) with smart on-screen expansion bounds.
- **Customizable & Reorderable Island Bar:** Individually toggle and reorder every collapsed widget (`AI Quota`, `Media`, `CPU`, `RAM`, `Open Apps`, `Devices`, `Files`, `Notices`, `Agenda`, `Weather`, `Clock`), adjust bar height, auto/manual width, hover & auto-collapse delays.
- **Theming & Visuals:** **Catppuccin Mocha** default dark theme + `Dark`, `Light`, `One Dark Pro`, `GitHub Dark`, `GitHub Light`, `Dracula`, `Night Owl`, custom JSON theme loading, **custom accent color picker**, opacity, corner radius (`8–28px`), border thickness (`0–2.5px`), UI scale (`85–125%`), and custom font family.
- **Display & System Integration:** Automatic launch at startup across all platforms (Linux XDG autostart via `/etc/xdg/autostart` + `~/.config/autostart` with native AppImage `$APPIMAGE` support and XDG `Hidden=true` override, plus Windows installer & registry autostart synced on first run), OLED pixel-shift (`1px / 2min`), fullscreen auto-hide, mouse pass-through (`Ctrl+Alt+P`), global shortcuts (`Alt+Space`), and resource profiles (`Saver`, `Balanced`, `Smooth`).

### 8 Built-in Modules
1. **AI Usage:** Up to 7 simultaneous tool columns (`Claude`, `Codex`, `Grok Build`, `Antigravity`, `OpenCode`, `DeepSeek`, `OpenRouter`), read-only local session & token/cost breakdown, nested concentric quota rings, and 70% / 90% collapsed alerts.
2. **Music & Synced Lyrics:** Linux **MPRIS2** + automatic **PipeWire / PulseAudio** fallback for local players without MPRIS (such as `mpv` or `ffplay`, complete with pure-C++ ID3v2 album art extraction), Windows **SMTC**, multi-player switching & pinning, cover glow backdrops, animated equalizer, and `.lrc` / LRCLIB synced lyrics.
3. **System Monitor, Open Apps & Task Kill:** Real-time CPU overall + per-core bars / dot matrix, GPU & VRAM switching, RAM, network up/down sparklines, drive R/W & space, power/battery & `hwmon` temps, plus an **Open Apps switcher** (1-click focus/bring-to-front across desktops, graceful window close), **Task Kill** (`End / SIGTERM` & `Force / SIGKILL`), and a filter / quick-launch command bar.
4. **Device Batteries:** Read-only wireless peripheral battery tracking via UPower, BlueZ `Battery1`, `hidraw` (Apple Magic input report `0x90`), and Windows XInput with warn/critical thresholds and optional drain/charge time estimates.
5. **Clipboard & File Drop Shelf:** Local-only clipboard history (text, links, code, color swatches, images) with retention rules, favorites, app exclusion list, and a path-only **File Drop Shelf** supporting drag onto the island, drag-out, copy, and open.
6. **Notices, Mail & AI Agent Hooks:** Native OS notification listener (D-Bus / WinRT), 1-click OTP verification code copy, optional read-only IMAP-over-TLS mail checker, and an **AI Agent Hook Listener** (`atoll hook claude`, `atoll hook codex`, `atoll agent report`) with interactive **Approve / Deny / Answer** actions on the island.
7. **Planner:** Local SQLite 6-week calendar, timed & repeating events with island reminders, dated & Anytime to-dos, daily notes, and `.ics` export.
8. **Weather:** Open-Meteo default (no API key required: current conditions, 2-hour precipitation bars, hourly forecast curve, 7-day forecast, AQI, multi-city search) plus optional QWeather API adapter.

---

## Installation

### Arch Linux (AUR)
Install directly from the **[AUR](https://aur.archlinux.org/packages/atoll)**:
```bash
yay -S atoll
# or
paru -S atoll
```

Or build directly from [`packaging/arch/PKGBUILD`](packaging/arch/PKGBUILD):
```bash
cd packaging/arch
makepkg -si
```

### Debian / Ubuntu (`.deb`)
Download **`atoll_0.2.0_amd64.deb`** from the [GitHub Releases](https://github.com/ahbandegan/Atoll/releases) page and install with `apt`:
```bash
sudo apt install ./atoll_0.2.0_amd64.deb
```

### Linux (Universal AppImage)
Download **`Atoll-0.2.0-x86_64.AppImage`** from the [GitHub Releases](https://github.com/ahbandegan/Atoll/releases) page, make it executable, and run it:
```bash
chmod +x Atoll-0.2.0-x86_64.AppImage
./Atoll-0.2.0-x86_64.AppImage
```

### Windows 10 / 11
Download **`Atoll-v0.2.0-windows-x64-Setup.exe`** (installer with automatic Windows startup enabled by default) or `Atoll-v0.2.0-windows-x64.zip` (portable) from the [GitHub Releases](https://github.com/ahbandegan/Atoll/releases) page (built automatically via GitHub Actions).

---

## Building from Source

### Linux (Arch / Fedora / Ubuntu / Debian)
**Required:** `cmake >= 3.24`, `ninja`, C++20 compiler (`g++` or `clang++`), Qt 6 (`Core`, `Gui`, `Quick`, `QuickControls2`, `QuickLayouts`, `Network`, `Svg`, `Concurrent`, `Sql`, `Widgets`, `DBus`).

**Optional (auto-detected by CMake):**
- `layer-shell-qt` (`LayerShellQt`) for native Wayland overlay anchoring (`zwlr_layer_shell_v1`)
- `libx11` & `libxfixes` for X11 pass-through input shaping, window switching, fullscreen detection, and global shortcuts
- `openssl` for AES-256-GCM local secret vault encryption
- `libpulse` (`pactl`) for PipeWire/PulseAudio non-MPRIS media detection

```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
ctest --test-dir build --output-on-failure
./build/atoll
```

### Windows 10 / 11 (MSVC 2022 + Qt 6)
```powershell
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="C:\Qt\6.8.2\msvc2022_64"
cmake --build build --parallel
.\build\atoll.exe
```

---

## Keyboard Shortcuts & CLI Hooks

| Shortcut / Command | Action |
|---|---|
| `Alt+Space` | Toggle expanded panel with keyboard focus |
| `Ctrl+Alt+P` | Toggle mouse pass-through |
| `Esc` | Collapse panel |
| `Tab` / `Shift+Tab` / `Alt+Left` / `Alt+Right` | Switch pages |
| `atoll hook claude` | Claude Code hook bridge (for `~/.claude/settings.json`) |
| `atoll hook codex` | Codex hook bridge (for `~/.codex/hooks.json`) |
| `atoll agent report --tool ... --session ... --state working --title ...` | Custom agent status reporter |

---

## Privacy & Security
- **100% Local-First:** Clipboard history, file paths, planner notes, and AI session metrics stay on your machine.
- **Encrypted Secrets:** API keys and mail credentials are stored via the local AES-256-GCM / OS keychain vault (`SecurityVault`) and never written in plaintext.
- **Read-Only Hardware & Sessions:** Peripheral battery readers and local AI session parsers are strictly read-only and never modify device state.

---

## License & Attribution

Atoll is licensed under the **GNU General Public License v3.0 or later (`GPL-3.0-or-later`)** — see [LICENSE](LICENSE).

For full attribution of architectures, protocols, and designs adapted from **BrimDeck** (Apache License 2.0) and its credited upstream projects (`ftop`, `bilibili-margin`, and peripheral battery specs), see [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
