# Third-Party Notices & Attributions

**Atoll** is an original native C++20 and Qt 6 / QML cross-platform Dynamic Island & Desktop HUD. Its UX architecture, feature set, theme schema, and protocol integrations are faithfully inspired by and adapted from the open-source projects credited below.

---

## BrimDeck
- **Repository:** <https://github.com/MoFeng2223/BrimDeck>
- **License:** Apache License 2.0
- **Attribution:** Atoll's overall Dynamic Island architecture, collapsed/expanded panel states (`Notch`, `Capsule`, `Indicator`), AI quota/usage tracking layout and 70%/90% alert thresholds, local agent hook IPC flow, synced lyrics workflow, theme JSON token schema, clipboard/file-drop shelf behavior, and module organization are ported natively into C++20 and Qt 6/QML from BrimDeck's design and documentation. No C#/WPF source files or third-party proprietary brand icons/trademarks from BrimDeck are bundled in Atoll.

---

## System Monitor Design — ftop
- **Repository:** <https://github.com/Nongfsq/ftop>
- **Author:** Nongfsq
- **License:** MIT License
- **Attribution:** The System Monitor page's reading layout, per-core column/matrix display, process ranking presentation, and color palette presets (`Sea`, `Graphite`, `Warm`) are adapted from `ftop` via BrimDeck's design.

---

## Weather Dot-Matrix Style — bilibili-margin & Weather Widget
- **Repositories:**
  - <https://github.com/jiuyang5354/bilibili-margin> by jiuyang5354 (MIT License)
  - <https://21st.dev/@vijayksingh/components/weather> by vijayksingh (MIT License)
- **Attribution:** Weather visual presentation options and dot-matrix sky concept credited via BrimDeck's `weather.md`.

---

## Color Palettes & Built-In Themes
- **Catppuccin Mocha** (Atoll default dark theme) — <https://github.com/catppuccin/catppuccin> (MIT License)
- **One Dark Pro** — <https://github.com/Binaryify/OneDark-Pro> (MIT License)
- **GitHub Theme (Dark & Light)** — <https://github.com/primer/github-vscode-theme> (MIT License)
- **Dracula Official** — <https://github.com/dracula/visual-studio-code> (MIT License)
- **Night Owl** — <https://github.com/sdras/night-owl-vscode-theme> (MIT License)

---

## Device Battery Protocol References
Atoll's strictly read-only peripheral battery support (UPower, BlueZ GATT Battery Service, Linux `hidraw` Apple Magic input report `0x90`, and Windows XInput) follows public protocol documentation and acknowledges the open-source ecosystem credited in BrimDeck's `devices.md`:
- `device-battery-viewer` (Logitech HID++)
- `razer-battery-report` (Razer)
- `ATK-A9-Battery`, `atkctl` (ATK, VXE)
- `InphicBatteryTray` (Inphic)
- `aj179-linux` (AJAZZ)
- `HaloBattery`, `vigil-watt`, `mousedock`, `Voltide` (multi-brand wireless mice, keyboards, headsets, controllers)
- `rapoo-tray`, `mousectl`, `rapoo-software-linux` (Rapoo)
- `rivalcfg` (SteelSeries)
- `SDL` (Flydigi, 8BitDo, NVIDIA SHIELD, Xbox controllers — zlib License)
- `betop-battery` (BETOP), `GamesirBatteryTray` / `gamesir-battery-tray` (GameSir)
- `darmoshark-m3-configurator` (Darmoshark), `pulsar-x3-python` (Pulsar)
- `aula-keyboard-battery-tray`, `Aula-F75-Max-Driver` (AULA), `mchose-macos` (MCHOSE)
- `Headroom` (Skullcandy, Audeze), `eh-fifty` (ASTRO A50)
- Linux kernel `hid-magicmouse` / `hid-apple` input report `0x90` specification

---

## Orbit
- **Repository:** <https://github.com/hamedsh82/Orbit>
- **License:** Apache License 2.0
- **Attribution:** Atoll v1.0.0's Solar Hijri / Iranian civil calendar occasions & holiday countdowns, built-in Local Music player & library design (album carousel, queue ribbon, Smart Mixes, Solar Recap, sleep timer, audio output switching), Solar Extras live system alerts & camera/microphone privacy indicator dots, and Skydive overlap yield behavior are faithfully adapted into native C++20 / Qt 6 from Orbit's open-source design.

---

## Estedad Font
- **License:** SIL Open Font License 1.1 (`assets/fonts/Estedad-OFL.txt`)
- **Attribution:** Bundled `Estedad-Medium.ttf` provides crisp Persian and bilingual typography across the Solar Hijri planner, lyrics, notes, and Persian RTL interface.

---

## Frameworks & Libraries
- **Qt 6** (Qt Core, Gui, Quick, QuickControls2, Multimedia, Network, Svg, Concurrent, Sql, Widgets, DBus) — LGPLv3 / GPLv3
- **LayerShellQt** (optional Wayland layer-shell integration on Linux) — LGPL-2.1-only OR LGPL-3.0-only
- **OpenSSL** (optional AES-256-GCM local secret vault encryption on Linux) — Apache License 2.0
