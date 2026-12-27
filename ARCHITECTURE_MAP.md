# Atoll Architecture Map (BrimDeck → Native C++20 / Qt 6)

This document maps the audited reference architecture of **BrimDeck** (`_reference/BrimDeck`, read-only and gitignored) to **Atoll**'s native C++20 + Qt 6 / QML cross-platform implementation (Linux X11/Wayland + Windows 10/11).

---

## 1. Core Application & Windowing Layer

| BrimDeck Reference | Atoll Native Equivalent | Notes / Porting Strategy |
| --- | --- | --- |
| `src/BrimDeck/App.xaml.cs`, `MainWindow.*.cs` | `src/main.cpp`, `src/core/AppController.{h,cpp}`, `qml/Main.qml` | Single-instance guard via `QLocalServer`; `QSystemTrayIcon` tray menu; QML transparent frameless window with spring morphing. |
| `App.ClickThroughHold.cs`, `MainWindow.ClickThrough.cs` | `src/platform/IPlatformWindow.h`, `linux/LinuxPlatformWindow.{h,cpp}`, `windows/WinPlatformWindow.{h,cpp}` | Linux Wayland via optional `LayerShellQt` (Top/Overlay layer, anchored edge, exclusiveZone=0, `QRegion` input mask for pass-through); Linux X11 via `_NET_WM_WINDOW_TYPE_DOCK`/XFixes shape pass-through; Windows via `WS_EX_TOPMOST \| WS_EX_TOOLWINDOW \| WS_EX_LAYERED \| WS_EX_TRANSPARENT`. |
| `App.PixelShift.cs` | `AppController` OLED pixel-shift timer | Shifts collapsed island ±1px every 2 minutes when enabled. |
| `App.Profiles.cs`, `SettingsData.cs` | `src/core/SettingsManager.{h,cpp}` | Persistent JSON config in `QStandardPaths::AppConfigLocation` (`settings.json`), supporting per-display profiles, page order/toggles, hotkeys, and resource profiles (`Saver`, `Balanced`, `Smooth`). |
| `App.Hotkeys.cs`, `HotkeyGesture.cs` | `src/platform/IGlobalShortcuts.h`, `linux/LinuxGlobalShortcuts.{h,cpp}`, `windows/WinGlobalShortcuts.{h,cpp}` | X11 `XGrabKey`, Wayland XDG GlobalShortcuts portal / fallback, Windows `RegisterHotKey`. |
| `SettingsFullscreen.cs` | `src/platform/IFullscreenDetector.h`, `linux/LinuxFullscreenDetector.{h,cpp}`, `windows/WinFullscreenDetector.{h,cpp}` | Detects active fullscreen/maximized windows to auto-hide or switch to `Indicator` style. |

---

## 2. Theme System & Security

| BrimDeck Reference | Atoll Native Equivalent | Notes / Porting Strategy |
| --- | --- | --- |
| `docs/en-US/themes.md`, `src/BrimDeck.Core/Themes/*.json`, `ThemeColor.cs` | `src/core/ThemeManager.{h,cpp}` | **Catppuccin Mocha** default dark theme + built-in presets (`Dark`, `Light`, `One Dark Pro`, `GitHub Dark`, `GitHub Light`, `Dracula`, `Night Owl`). Loads custom JSON theme files from `<config>/themes/*.json` (with `//` comment stripping, `base` inheritance, `colors`, `apps`, `clock`, `effects`, WCAG 2 contrast validation, custom font, and background translucency). |
| `docs/en-US/privacy.md` (`secrets.dat`, DPAPI) | `src/core/SecurityVault.{h,cpp}` | Linux: `libsecret` / Secret Service when available, with authenticated AES-256-GCM/PBKDF2 encrypted local vault fallback (`secrets.vault`). Windows: Win32 DPAPI (`CryptProtectData`/`CryptUnprotectData`). AI sign-in tokens are kept read-only in memory only. |

---

## 3. Feature Modules (`src/modules/` + `qml/pages/`)

| Module | BrimDeck Reference | Atoll C++ Class & QML Page | Real Protocols & Sources |
| --- | --- | --- | --- |
| **1. AI Usage** | `docs/en-US/ai-tools.md`, `UsageService.cs`, `Usage.cs`, `ClaudeUsageHistory.cs`, `AntigravityUsage.cs`, `KimiUsage.cs`, `OpenCodeUsage.cs`, `QuotaRing.cs` | `AiUsageModule.{h,cpp}` + `AiUsagePage.qml` | Reads local sessions & credentials read-only in memory: Claude (`~/.claude/.credentials.json`, `~/.claude/projects/**/*.jsonl`), Codex (`~/.codex/auth.json`, `~/.codex/sessions`), Grok Build / Cursor (`state.vscdb`), Antigravity (local 127.0.0.1 endpoint / `~/.gemini`), OpenCode (`opencode.db`), Kimi Code (`~/.kimi-code`), DeepSeek/OpenRouter/GLM API keys via `SecurityVault`. Up to 7 columns, nested concentric rings (up to 3/tool), token & cost breakdown, reset countdowns, 70% warning / 90% critical 5s island alerts. Shows real status ("Not connected" / "Waiting for update") — never fabricates data. |
| **2. Media** | `docs/en-US/music-players.md`, `Lyrics.cs`, `LocalLyricFiles.cs`, `AppleMusicLyrics.cs` | `MediaModule.{h,cpp}`, `IMediaProvider.h`, `linux/MprisMediaProvider.{h,cpp}`, `windows/SmtcMediaProvider.{h,cpp}` + `MediaPage.qml` | Linux: MPRIS2 over Qt DBus (`org.mpris.MediaPlayer2.*`). Windows: WinRT SMTC (`GlobalSystemMediaTransportControlsSessionManager`). Multi-player switching, pinning, ignore list, album art & dominant color extraction, blurred/glow backgrounds, reactive/spectrum equalizer, LRC/synced lyric parser + LRCLIB lookup + local `.lrc` sidecar files, per-player timing offset, mouse/swipe gestures. |
| **3. System Monitor** | `docs/en-US/system-monitor.md`, `SystemMonitor.cs`, `CompactMonitor.cs`, `MonitorLayout.cs` (adapted from `ftop`) | `SystemMonitorModule.{h,cpp}`, `ISystemStatsProvider.h`, `linux/LinuxSystemStatsProvider.{h,cpp}`, `windows/WinSystemStatsProvider.{h,cpp}` + `SystemMonitorPage.qml` | Linux: `/proc/stat` (overall + per-core), `/proc/meminfo`, `/proc/net/dev`, `/proc/diskstats`, `QStorageInfo`, `/sys/class/drm` + `nvidia-smi` (GPU), `/sys/class/hwmon` (optional temps), `/sys/class/power_supply` (battery/power), `/proc/<pid>` (busiest apps). Windows: `GetSystemTimes`, PDH, `GlobalMemoryStatusEx`, IPHelper, `GetSystemPowerStatus`. Reorderable readings, color presets, core columns/dot matrix. |
| **4. Device Batteries** | `docs/en-US/devices.md`, `BatteryModel.cs`, `DeviceBatteryPace.cs`, `Brands/*.cs` | `DeviceBatteriesModule.{h,cpp}`, `IDeviceBatteryProvider.h`, `linux/LinuxDeviceBatteryProvider.{h,cpp}`, `windows/WinDeviceBatteryProvider.{h,cpp}`, `HidBatteryProtocols.{h,cpp}` + `DeviceBatteriesPage.qml` | Linux: UPower over Qt DBus (`org.freedesktop.UPower`), BlueZ `org.bluez.Battery1`, read-only `/dev/hidraw*` HID++ 2.0 (Logitech), Razer, DualSense/DS4, Apple Magic, Keychron/ATK/Rapoo protocols. Windows: SetupAPI/HID + Bluetooth Battery Service + XInput. Strictly read-only. Low (25%) / critical (15%) thresholds, charging bolt, connect/80%/low notices, learned drain/charge time estimates, rename/reorder/visibility. |
| **5. Clipboard & File Drop Shelf** | `docs/en-US/clipboard.md`, `Shelf.cs`, `ShelfRules.cs`, `ShelfService.cs` | `ClipboardShelfModule.{h,cpp}` + `ClipboardShelfPage.qml` | Local `QClipboard` watcher (text, links, code, color swatches, formulas, emoji/symbols, images); SQLite/local file storage; retention (`ClearOnExit`, `1d`, `7d`, `30d`), favorites preserved, excluded apps list; File Drop Shelf storing file paths only (drag onto notch/capsule/panel, click to copy/paste, drag out, double-click to open, missing file detection); auto-categorization rules & unified search. |
| **6. Notices & Agents** | `docs/en-US/notices.md`, `docs/en-US/agents.md`, `docs/en-US/mail.md`, `NoticeWire.cs`, `AgentHook.cs`, `AgentSessions.cs`, `MailCenter.cs` | `NoticesAgentsModule.{h,cpp}`, `INotificationListener.h`, `linux/LinuxNotificationListener.{h,cpp}`, `windows/WinNotificationListener.{h,cpp}`, `ImapMailClient.{h,cpp}`, `AgentHookServer.{h,cpp}` + `NoticesAgentsPage.qml` | Linux: D-Bus notification monitor (`org.freedesktop.Notifications` eavesdrop / `BecomeMonitor`). Windows: `UserNotificationListener` / polling. One-click OTP/verification code extraction & copy. Optional IMAP-over-TLS (port 993) mailbox reader via `QSslSocket` with encrypted credentials in `SecurityVault`. Local IPC (`QLocalServer`) AI Agent Hook Listener supporting Claude Code, Codex, Antigravity, Cursor/Grok Build, OpenCode, Gemini CLI, etc., with interactive Allow / Deny / Answer actions directly on the island. |
| **7. Planner** | `docs/en-US/planner.md`, `Agenda/*.cs` | `PlannerModule.{h,cpp}` + `PlannerPage.qml` | Local SQLite database (`planner.db`) + `.ics` export/import. 6-week month calendar with event dots & multi-day spans, timed/all-day/repeating events (daily, weekday, weekly, monthly, yearly) with island reminder notices, dated & "Anytime" to-dos, daily notes, collapsed "what's next" auto/all display. |
| **8. Weather** | `docs/en-US/weather.md`, `WeatherSources.OpenMeteo.cs`, `WeatherSources.HeFeng.cs`, `WeatherSources.Nws.cs`, `WeatherDotSky.cs` | `WeatherModule.{h,cpp}` + `WeatherPage.qml` | Open-Meteo default (forecast, hourly past+72h, 14-day daily, US AQI, regional 15-min precipitation, geocoding city search — no API key needed) + optional QWeather API key adapter (5-min precipitation, alerts, indices) + US NWS alerts. Multi-city switcher, 2-hour precipitation bars, hourly curve, daily range bars, dot-matrix sky toggle, rain & severe weather island alerts. |

---

## 4. UI Component Mapping (`qml/`)

- `qml/Main.qml`: Top-level transparent `Window`, manages geometry & morphing container, drag-and-drop file acceptance onto collapsed/expanded views, keyboard navigation focus scope, and OLED pixel-shift offset.
- `qml/components/CollapsedIsland.qml`: Supports `Notch` (flat top with concave shoulder curves), `Capsule` (floating rounded pill), and `Indicator` (slim edge bar with playback progress & unread dot). Hosts modular collapsed slots: quota concentric rings, clock (`Simple`, `Seven-segment`, `Serif`), mini media/equalizer/lyric line, system readings, device battery rings, file shelf count, agent/unread icons, next agenda item, weather pill, transient 5s alert/notice banner, and left/right width resize handles.
- `qml/components/ExpandedPanel.qml`: Spring-animated morphing panel with top page switcher (respecting enabled/reordered pages), settings trigger, drag handle, and `StackLayout` hosting all 9 pages.
- `qml/pages/*.qml`: `AiUsagePage.qml`, `MediaPage.qml`, `SystemMonitorPage.qml`, `DeviceBatteriesPage.qml`, `ClipboardShelfPage.qml`, `NoticesAgentsPage.qml`, `PlannerPage.qml`, `WeatherPage.qml`, `SettingsPage.qml`.
