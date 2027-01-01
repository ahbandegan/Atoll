<div align="center">

<a href="README.md"><img src="https://img.shields.io/badge/English-0A84FF?style=for-the-badge" alt="English"></a>
<a href="README.fa.md"><img src="https://img.shields.io/badge/%D9%81%D8%A7%D8%B1%D8%B3%DB%8C-393955?style=for-the-badge" alt="فارسی"></a>

# Atoll v1.1.0 — Bilingual Cross-Platform Dynamic Island & Desktop HUD

[![Version](https://img.shields.io/badge/Version-1.1.0-CBA6F7.svg)](CMakeLists.txt)
[![License: GPL v3](https://img.shields.io/badge/License-GPLv3-blue.svg)](LICENSE)
[![C++20](https://img.shields.io/badge/C%2B%2B-20-00599C.svg)](CMakeLists.txt)
[![Qt 6](https://img.shields.io/badge/Qt-6%20%2F%20QML-41CD52.svg)](CMakeLists.txt)
[![Platform](https://img.shields.io/badge/Platform-Linux%20(X11%20%2F%20Wayland)%20%7C%20Windows-89B4FA.svg)](#installation)

</div>

**Atoll 1.1.0** is a native, ultra-lightweight, **bilingual (English & Persian / فارسی)** **Dynamic Island & Desktop HUD** written in **C++20** and **Qt 6 / QML** for **Linux (X11 & Wayland)** and **Windows 10/11**. Inspired by [BrimDeck](https://github.com/MoFeng2223/BrimDeck) and faithfully incorporating the full feature set of [Orbit](https://github.com/hamedsh82/Orbit) — plus an integrated **Atena Local AI Chat (Ollama)** workspace and exclusive productivity & focus tools!

---

## Highlights in v1.1.0

### Built-in Atena Local AI Chat (`Atena` tab — Powered by Ollama)
- **Native Ollama Workspace**: Chat with local or remote Ollama models directly inside Atoll with smooth real-time token streaming, automatic connection status, and inline filterable model switching.
- **Reasoning & Thinking Traces**: Supports native Ollama `thinking` fields and inline `<think>...</think>` streams with a live collapsible **Thought Process** accordion, elapsed timer, and 1-click toggle.
- **Rich Markdown, Code Highlighting & Automatic BiDi**: Per-paragraph Persian/English RTL/LTR detection, strictly LTR syntax-highlighted code blocks with 1-click copy, inline edit-and-resend, and regenerate.
- **Multimodal Attachments & Persistent History**: Attach images (`PNG`, `JPG`, `WebP`) and code/text files via picker or drag-and-drop directly onto the Atena tab; local SQLite conversation history with search, rename, delete, and automatic one-time import from standalone Atena.
- **Inline Model Parameters**: Configure Ollama Host URL, System Prompt, Temperature, Top-P, Context Size (`num_ctx`), and Keep-Alive without leaving the island.

### Full Bilingual Interface (English & Persian / فارسی)
- **Instant Hot-Switch (`EN / فا`)** right from the expanded header bar, system tray, or Settings — no restart required.
- **Native RTL Layout Mirroring** in Persian mode, optional **Persian numerals (`۰-۹`)**, and bundled **Estedad Medium** typography for crisp Persian text across the calendar, notes, to-dos, and lyrics.

### Solar Hijri Calendar & Iranian Planner *(Orbit Parity)*
- Native **Solar Hijri (Shamsi)** & **Gregorian** 6-week planner with configurable **Saturday-first**, Monday-first, or Sunday-first weeks.
- **Iranian Civil Calendar**: Friday coral/red highlights, official Iranian national & lunar holidays (1405–1406 SH), 50+ cultural & historical occasions (Yalda, Mehregan, Ferdowsi, Hafez, Teachers' Day, Engineers' Day, etc.).
- Color-coded day chips: **Gregorian Dual Date**, **Official Holiday**, **Cultural Occasion**, **Nowruz Countdown**, and **Next Holiday Countdown** (skipping Thu/Fri).
- Events with island reminders, dated & Anytime to-dos with auto-scroll, RTL Estedad daily notes, and `.ics` export.

### Built-in Local Music Player, Library, Carousel & Recap *(Orbit Parity)*
- **Native Qt 6 Multimedia Local Player**: Add multiple music folders, automatic recursive scan, file-system watcher, deduplication, and SQLite library caching with pure-C++ ID3v2 & FLAC metadata/cover-art extraction.
- **Now Playing**: Horizontal **Album Cover Carousel** (click any cover to play the album), scrollable **Playback Queue Ribbon**, **Favorites (Heart)**, **Smart Shuffle**, **Repeat (Off/List/Track)**, **Crossfade (0–12s)**, **Gapless playback**, **Volume Normalization**, auto-pause on headphone unplug or external playback, and resume state across restarts.
- **Library Browser**: Browse by `Songs`, `Albums`, `Artists`, `Folders`, `Favorites`, `Playlists`, **Smart Mixes** (`Most Played`, `Recently Added`, `Unplayed Gems`, `Favorites Mix`), Persian-normalized search (`ي/ی`, `ك/ک`), and **Solar Recap** local listening statistics.
- **Smooth Auto-Scrolling Synced Lyrics**: Reads sidecar UTF-8 `.lrc`, embedded tags, or LRCLIB with edge fades, RTL Persian typography, click-to-seek lines, and `±0.1s` sync offset.
- **Sleep Timer & Audio Output Switcher**: Timed sleep presets (5–90m) + `End of Track / Album / Queue` with gentle fade-out, and 1-click **Audio Output** switching (updates PipeWire/PulseAudio default sink on Linux & active device on Windows).
- Still supports native **MPD (`rmpc` / `ncmpcpp`)** live queue, cover art & transport, external **MPRIS2 / PipeWire** (Linux), and **SMTC** (Windows) players seamlessly!

### Solar Extras: Live System Alerts, Privacy Dots & Overlap Yield *(Orbit Parity)*
- **Live Island OSD Alerts** (each toggleable + configurable duration + **13 built-in Preview samples** in Settings):
  - Volume & Mute bar, Screen Brightness bar, Charger / AC plug-in & battery %, USB drive arrival with free space, Headset connection, Caps Lock, Keyboard Language (`EN` / `FA`), Copy confirmation (works even when clipboard history is off), Mic mute, and Playback toasts.
- **Camera & Microphone Privacy Dots**: Brief alert followed by a persistent pulsing dot on the island — **Green** for Camera (priority when both active), **Red** for Microphone. Strictly read-only, never captures audio or video.
- **Skydive Overlap Yield**: Automatically hides/yields the collapsed island when an overlapping floating overlay capsule occupies its edge, and restores smoothly when closed.

### Exclusive Atoll Bonus Features
1. **Focus & Pomodoro Studio + Procedural Ambient Soundscape (`Focus & Tools` page)**:
   - Built-in **Pomodoro** (Focus / Short Break / Long Break, session counter, auto-DND during focus), **Countdown Timer**, and **Stopwatch with Laps** — all showing a live ticking pill on the collapsed island!
   - **100% Pure-C++ Ambient Sound Generator** (zero audio assets needed): **Rain**, **Brown Noise**, **Wind**, and **Warm Lo-Fi Drone** with live volume slider.
2. **Smart Quick Tools Suite**:
   - **Live Math Calculator & Unit Converter** (`(125 * 4) / 2`, `100 km to mi`, `24 c to f`, `32 px to rem`, `2 gb to mb`) with 1-click copy.
   - **Jalali ↔ Gregorian Date Converter** (`1405/10/02` ↔ `2026-12-23`) with weekday & Iranian occasion lookup.
   - **Persian ↔ English Keyboard Layout Fixer** (`sghl` → `سلام`, `اثممخ` → `hello`) for instantly fixing mistyped layout text!
3. **Quick Control Header Strip**: 1-click **Language (`EN / فا`)**, **Do Not Disturb (DND)**, and **Caffeine / Keep Screen Awake** (`ScreenSaver.Inhibit` on Linux, `SetThreadExecutionState` on Windows).
4. **1-Click Island Presets, Settings Backup & Update Checker**: Switch instantly between `Minimal`, `Iranian Solar`, `Music Studio`, and `Productivity` presets, export JSON settings backup, and check GitHub Releases for updates.
5. **Built-in Google Translate Studio (`Translate` page)**:
   - Live debounced translation (`Ctrl+Enter` for instant trigger) across 20 languages, **Auto Detect**, **Smart `FA⇄EN` auto-flip**, IPA pronunciation & transliteration, clickable dictionary alternatives, paste-and-translate, 1-click copy, and persistent history.

### Plus All Core Desktop HUD Modules
- **AI Usage**: Up to 7 columns (`Claude`, `Codex`, `Grok Build`, `Antigravity`, `OpenCode`, `DeepSeek`, `OpenRouter`), nested concentric quota rings, token/cost breakdown, 70%/90% alerts.
- **System Monitor, Open Apps & Task Kill**: CPU per-core bars/matrix, GPU & VRAM, RAM, network sparklines, drives, temps, 1-click window switcher & process terminator.
- **Device Batteries**: UPower, BlueZ `Battery1`, read-only HID & XInput peripheral batteries.
- **Clipboard & File Drop Shelf**: Local clipboard history + path-only drag-and-drop file shelf.
- **Notices, Mail & AI Agent Hooks**: Native OS notification listener, 1-click OTP copy, IMAP-over-TLS mail checker, and interactive Claude Code / Codex agent hook approvals.
- **Weather**: Open-Meteo (no key needed) + optional QWeather, hourly spline curve, 2h rain bars, 7-day forecast, AQI.

---

## Building from Source

### Linux (Arch / Fedora / Ubuntu / Debian)
**Required:** `cmake >= 3.24`, `ninja`, C++20 compiler, Qt 6 (`Core`, `Gui`, `Quick`, `QuickControls2`, `QuickLayouts`, `Network`, `Concurrent`, `Sql`, `Widgets`, `DBus`, optional `Multimedia`).

**Arch Linux (AUR):**
```bash
yay -S atoll
# or build locally from this repo:
./packaging/arch/update-aur.sh --local && sudo pacman -U dist/atoll-*.pkg.tar.zst
```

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

## License & Attribution

Atoll is licensed under **GPL-3.0-or-later** — see [LICENSE](LICENSE) and [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) for full credits to **BrimDeck**, **Orbit**, **Estedad Font**, **ftop**, and upstream contributors.
