# TrafficMonitor Linux — Full Windows Feature-Parity Plan

## 0. Goal & Execution Guardrails

**Goal:** Bring the native Linux Qt 6 build (`linux/`) to full feature parity with the Windows MFC application (`TrafficMonitor/`), while keeping it 100% native, unprivileged, hardened, and cleanly packaged as a `.deb`.

**Guardrails (inherited from `linux_deb_release_plan.md`):**
1. **Bounded Execution Units:** Each phase touches 2–5 files and passes its own unit test + build gate before moving to the next phase.
2. **Zero-Guessing Dependencies:** Every Qt6/X11/D-Bus dependency is already verified on host:
   - `qt6-base-dev` (`Qt6::Widgets`, `Qt6::Network`, `Qt6::DBus` — verified in `/usr/lib/x86_64-linux-gnu/cmake/`)
   - `libx11-dev` (verified installed `2:1.8.13-1`)
   - `libtinyxml2-dev` (`11.0.0`, already linked)
3. **Hardening & Sanitizers:** Every phase must compile with `-Wall -Wextra -Wpedantic`, pass ASan+UBSan (`TM_ENABLE_SANITIZERS=ON`), and preserve `checksec` Full RELRO / Canary / NX / PIE.
4. **Ledger Tracking:** Record every completed phase's files and command outputs in `docs/linux_release_ledger.md`.

---

## Phase P1 — Unified Config Model & Advanced Options Dialog

**Covers:** Fonts, per-item colors, custom display items/units, opacity slider, lock position, mouse-through, always-on-top, snap-to-edge.

- **Write Scope:**
  1. `linux/src/core/app_config.{h,cpp}` — Strongly-typed config struct persisted to `$XDG_CONFIG_HOME/trafficmonitor/settings.ini`:
     - Appearance: `font_family`, `font_size`, `bg_color`, per-item `text_colors`, `opacity` (`0.2`–`1.0`), `show_more_info`, `unit_mode` (`B/s` vs `bit/s`, auto/fixed KB/MB), `swap_up_down`, `short_unit`.
     - Window behavior: `always_on_top`, `lock_position`, `mouse_through`, `snap_to_edges`, `hide_when_fullscreen`, `show_taskbar_window`.
     - Visible items list & custom display order (including plugin items).
     - Alert thresholds, hotkey bindings, auto-update toggle.
  2. `linux/src/ui/options_dialog.{h,cpp}` — Tabbed Qt 6 `QDialog` mirroring Windows Options:
     - **General:** Autostart, language, auto-update check, interface selection.
     - **Floating Window:** Opacity slider (live preview), font picker, per-item color pickers, lock position, mouse-through, always-on-top, hide-on-fullscreen.
     - **Taskbar / Panel:** Enable taskbar bar, position, dark/light/custom colors, visible items selector.
     - **Alerts & Hotkeys:** Threshold inputs + `QKeySequenceEdit` bindings.
     - **Plugins:** Installed plugins list with enable/disable checkboxes and per-plugin options button.
  3. Update `linux/src/ui/floating_window.{h,cpp}`:
     - Apply `setWindowOpacity()`, `Qt::WindowTransparentForInput` (mouse-through), `lock_position` drag guard, custom fonts/colors, and screen-edge snapping.
  4. Unit tests in `linux/tests/test_core.cpp` for `AppConfig` round-trip serialization and clamping.
- **Gate:** `cmake --build` + `ctest` (ASan/UBSan) pass 100%; Options dialog opens/saves cleanly under `xvfb-run`.

---

## Phase P2 — Fullscreen Auto-Hide & Global Hotkeys (`linux/src/platform/`)

**Covers:** Hide floating window when fullscreen apps/games run + global keyboard shortcuts.

- **Write Scope:**
  1. `linux/src/platform/fullscreen_detector.{h,cpp}`:
     - On X11 (`XDG_SESSION_TYPE=x11` or `DISPLAY` set): queries `_NET_ACTIVE_WINDOW` and `_NET_WM_STATE` for `_NET_WM_STATE_FULLSCREEN` via `libX11`, ignoring TrafficMonitor's own windows.
     - On Wayland: graceful fallback (does not crash; logs capability status once).
  2. `linux/src/platform/hotkey_manager.{h,cpp}`:
     - On X11: registers global shortcuts via `XGrabKey` + `QAbstractNativeEventFilter` (`xcb_key_press_event_t`).
     - On Wayland: optional `org.freedesktop.portal.GlobalShortcuts` via `Qt6::DBus` (graceful fallback if portal unavailable).
     - Supported actions: Toggle Floating Window, Toggle Taskbar Bar, Toggle Mouse-Through, Toggle Lock Position, Open Options, Open History.
  3. Wire both into `TrayController` and `OptionsDialog`.
  4. Unit tests for key-sequence parsing and fullscreen state transitions (mocked backend).
- **Gate:** Build with `X11` + `Qt6::DBus` linked; zero warnings; `ctest` passes; `xvfb-run` smoke test verifies clean startup/shutdown with X11 hotkeys + fullscreen polling active.

---

## Phase P3 — Alerts Engine, Connection Details, Traffic Graph & Auto-Update

**Covers:** Data/temperature/usage alerts, Connection Details (IP/MAC/MTU/speed), History Traffic Graph, Auto-Update checker.

- **Write Scope:**
  1. `linux/src/core/alert_engine.{h,cpp}`:
     - Evaluates daily traffic limit (MiB/GiB), CPU/GPU/HDD/Mainboard temperature (°C), and CPU/Memory % thresholds with per-rule cooldown (e.g., 5 min) so alerts never spam.
     - Sends native Linux desktop notifications via `org.freedesktop.Notifications` (`Qt6::DBus`), falling back to `QSystemTrayIcon::showMessage()`.
  2. `linux/src/telemetry/net_details.{h,cpp}` + `linux/src/ui/connection_details_dialog.{h,cpp}`:
     - Reads IPv4/IPv6 addresses via `getifaddrs()`, MAC address, MTU, link speed, and `operstate` via `/sys/class/net/<iface>/`, plus live RX/TX bytes & packets.
     - Displays a live-updating details dialog accessible from the tray/context menu.
  3. `linux/src/ui/history_dialog.{h,cpp}`:
     - Replaces the basic table dialog with a tabbed **Graph + Table** view:
       - Custom `QPainter` bar chart with Daily (30d) / Weekly / Monthly aggregation and hover tooltips.
       - CSV export + reset/clear confirmation.
  4. `linux/src/core/update_checker.{h,cpp}`:
     - Uses `Qt6::Network` (`QNetworkAccessManager`) with strict HTTPS-only `IsSafeExternalUrl()` check, 10s timeout, and 256 KiB response size cap.
     - Compares semantic version (`1.85.1` vs latest GitHub release tag) and opens the release page safely if the user clicks "Download".
  5. Unit tests for `AlertEngine` cooldown/triggering, `UpdateChecker` semver comparison, and `NetDetails` parsing.
- **Gate:** `ctest` passes under ASan+UBSan; zero memory leaks; `xvfb-run` smoke test passes.

---

## Phase P4 — Native Taskbar / Panel Embedding (Multi-DE Linux Strategy)

**Covers:** Taskbar Window mode comparable to Windows taskbar embedding, adapted properly to Linux desktop environments.

- **Write Scope:**
  1. `linux/src/ui/taskbar_window.{h,cpp}` — **Universal Docked Taskbar Bar:**
     - Compact horizontal (or vertical) frameless widget displaying live Up/Down/CPU/MEM/Temp/Plugin items in a single or two-row layout.
     - Supports X11 panel-overlay / dock positioning (top or bottom edge, auto-theme dark/light or custom colors, drag-to-adjust X offset along the panel).
     - Works out-of-the-box on XFCE, MATE, Cinnamon, KDE (X11), Openbox, and i3.
  2. `linux/src/platform/dbus_service.{h,cpp}` — **Session D-Bus Telemetry Bridge (`org.trafficmonitor.Daemon`):**
     - Publishes formatted live metrics and plugin items over `Qt6::DBus` (`GetMetrics()`, `MetricsUpdated` signal).
  3. **Native Desktop Panel Applets (`linux/applets/`):**
     - `xfce-genmon/trafficmonitor-genmon.sh` — 1-click XFCE Panel Generic Monitor integration reading D-Bus.
     - `gnome-extension/trafficmonitor@linux/` — Minimal GNOME Shell top-bar indicator reading `org.trafficmonitor.Daemon` over D-Bus (works natively on Wayland & X11).
     - `kde-plasmoid/org.trafficmonitor.panel/` — Minimal KDE Plasma 6 QML panel widget reading `org.trafficmonitor.Daemon` over D-Bus (works natively on Wayland & X11).
- **Gate:** `TaskbarWindow` renders cleanly under `xvfb-run`; `dbus_service` unit/integration test verifies exported properties; applet metadata/JSON/JS syntax validated.

---

## Phase P5 — Native Linux Plugin System (`dlopen` ABI + Reference Plugins)

**Covers:** Extensible plugin architecture mirroring Windows `include/PluginInterface.h` (`PluginDemo`, Battery, IP, etc.).

- **Write Scope:**
  1. `linux/include/tm_plugin_api.h` — **Public C++17 Linux Plugin SDK:**
     - Versioned ABI (`TM_PLUGIN_API_VERSION = 1`) with `extern "C" tm_linux::ITMPlugin* TMCreatePlugin()` and `uint32_t TMGetPluginApiVersion()`.
     - Mirrors Windows `IPluginItem` & `ITMPlugin` using UTF-8 `const char*`:
       - `GetItemName()`, `GetItemId()`, `GetItemLabelText()`, `GetItemValueText()`, `GetItemValueSampleText()`
       - `DataRequired()`, `GetInfo(PluginInfoIndex)`, `OnMouseEvent(...)`, `ShowOptionsDialog(...)`.
  2. `linux/src/core/plugin_manager.{h,cpp}`:
     - Scans `$XDG_DATA_HOME/trafficmonitor/plugins/*.so` and `/usr/lib/trafficmonitor/plugins/*.so`.
     - Loads with `dlopen(..., RTLD_NOW | RTLD_LOCAL)`, verifies ABI version, isolates bad/incompatible `.so` files without crashing, and supports runtime enable/disable.
  3. **3 Built-in Reference Plugins (`linux/plugins/`):**
     - `battery/` (`libtm_plugin_battery.so`) — Reads `/sys/class/power_supply/BAT*` (charge %, AC/discharging status).
     - `local_ip/` (`libtm_plugin_local_ip.so`) — Displays active local IPv4 address.
     - `demo/` (`libtm_plugin_demo.so`) — Clean template mirroring Windows `PluginDemo`.
  4. Render enabled plugin items in both `FloatingWindow` and `TaskbarWindow`, and expose them in `OptionsDialog`.
  5. Unit tests in `linux/tests/test_plugins.cpp` loading `libtm_plugin_demo.so` and verifying ABI rejection on invalid libraries.
- **Gate:** `ctest` passes 100% under ASan+UBSan; plugins load/unload cleanly with zero leaks.

---

## Phase P6 — Debian Packaging, Hardening & Release CI Update

**Covers:** Shipping the full parity release cleanly in `.deb` + GitHub Actions.

- **Write Scope:**
  1. Update `linux/CMakeLists.txt` install rules:
     - Install `tm_plugin_api.h` to `/usr/include/trafficmonitor/`
     - Install built-in plugins to `/usr/lib/<multiarch>/trafficmonitor/plugins/`
     - Install optional panel applets to `/usr/share/trafficmonitor/applets/`
  2. Update `debian/control` (add `libx11-dev` to `Build-Depends`; runtime deps auto-resolved via `${shlibs:Depends}`).
  3. Bump `debian/changelog` (e.g., `1.86.0` or `1.85.1+parity1`).
  4. Update `.github/workflows/release-linux-deb.yml` to install `libx11-dev` and verify plugin + D-Bus + UI smoke tests.
- **Mandatory Verification Gate:**
  - `ctest --output-on-failure` (Release + ASan/UBSan)
  - `checksec --file=.../trafficmonitor` (Full RELRO, Canary, NX, PIE)
  - `dpkg-buildpackage -us -uc -b`
  - `lintian --fail-on error ../trafficmonitor_*.deb` (0 errors)
  - Update `docs/linux_release_ledger.md` with all recorded outputs.
