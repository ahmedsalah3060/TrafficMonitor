# TrafficMonitor Linux `.deb` Release Ledger

Track phase status, created files, verified command outputs, and open prerequisites.

## Strategic Choice
- **Selected Path:** Option A — Native Linux Port (C++17 + Qt 6) + `.deb` packaging.

---

## Phase 0 — Environment Discovery & Compact Spec Extraction
- **Status:** DONE
- **Files Created:**
  - [docs/linux_spec.md](file:///home/mr_hacker/Downloads/TrafficMonitor/docs/linux_spec.md)
  - [docs/linux_release_ledger.md](file:///home/mr_hacker/Downloads/TrafficMonitor/docs/linux_release_ledger.md)
- **Verified Environment Output:**
  - Distro: `Kali GNU/Linux Rolling 2026.3 (kali-rolling)`
  - `g++`: `16.2.0 (Debian 16.2.0-3)`
  - `cmake`: `4.3.4`
  - `pkg-config`: `2.5.1`
  - `debhelper`: `14.5` (Installed; provides `debhelper-compat (= 13)`, `(= 14)`)
  - `dpkg-dev`: `1.23.11+kali1` (Installed; `/usr/bin/dpkg-buildpackage`)
  - `xvfb`: `2:21.1.24-1` (Installed; `/usr/bin/xvfb-run`)
  - Bundled `TrafficMonitor/tinyxml2/tinyxml2.h`: `8.0.0` (confirmed — must use system `libtinyxml2-dev` `11.0.0+dfsg-1+b3`)
- **Missing Build/Verification Packages (require `sudo apt install`):**
  - `qt6-base-dev` (candidate `6.11.2+dfsg-5`) — required for Phase 3 & Phase 4
  - `libtinyxml2-dev` (candidate `11.0.0+dfsg-1+b3`) — required for Phase 2 & Phase 4
  - `lintian` (candidate `2.144.0`) — required for Phase 4
  - `checksec` (candidate `2.6.0-2`) — required for Phase 3
  - Note: Host user (`mr_hacker`) is in `sudo` group, `passwordless-sudo: no`.

---

## Phase 1 — Linux Telemetry Library (`linux/src/telemetry/`)
- **Status:** DONE
- **Files Created:**
  - [linux/CMakeLists.txt](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/CMakeLists.txt)
  - [linux/src/telemetry/net_monitor.h](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/telemetry/net_monitor.h)
  - [linux/src/telemetry/net_monitor.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/telemetry/net_monitor.cpp)
  - [linux/src/telemetry/sys_monitor.h](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/telemetry/sys_monitor.h)
  - [linux/src/telemetry/sys_monitor.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/telemetry/sys_monitor.cpp)
  - [linux/src/telemetry/hwmon_monitor.h](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/telemetry/hwmon_monitor.h)
  - [linux/src/telemetry/hwmon_monitor.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/telemetry/hwmon_monitor.cpp)
  - [linux/tests/test_telemetry.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/tests/test_telemetry.cpp)
- **Verification Gate Output:**
  - Command: `cmake -S linux -B linux/build -DCMAKE_BUILD_TYPE=Release && cmake --build linux/build -j$(nproc) && ctest --test-dir linux/build --output-on-failure`
  - Result: Exit code `0`, zero compiler warnings (`-Wall -Wextra -Wpedantic`), `1/1 Test #1: telemetry_unit_tests ............. Passed (100% tests passed)`.

## Phase 2 — Core Config, Skin, Language, & History (`linux/src/core/`)
- **Status:** DONE
- **Files Created:**
  - [linux/src/core/paths.h](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/core/paths.h)
  - [linux/src/core/paths.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/core/paths.cpp)
  - [linux/src/core/skin_loader.h](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/core/skin_loader.h)
  - [linux/src/core/skin_loader.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/core/skin_loader.cpp)
  - [linux/src/core/lang_loader.h](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/core/lang_loader.h)
  - [linux/src/core/lang_loader.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/core/lang_loader.cpp)
  - [linux/src/core/history_store.h](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/core/history_store.h)
  - [linux/src/core/history_store.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/core/history_store.cpp)
  - [linux/src/core/url_guard.h](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/core/url_guard.h)
  - [linux/src/core/url_guard.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/core/url_guard.cpp)
  - [linux/tests/test_core.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/tests/test_core.cpp)
- **Verification Gate Output:**
  - Command: `cmake -S linux -B linux/build-san -DCMAKE_BUILD_TYPE=Debug -DTM_ENABLE_HARDENING=OFF -DTM_ENABLE_SANITIZERS=ON && cmake --build linux/build-san -j$(nproc) && ctest --test-dir linux/build-san --output-on-failure`
  - Result: Exit code `0`, zero compiler warnings (`-Wall -Wextra -Wpedantic`), `2/2` tests passed (`telemetry_unit_tests`, `core_unit_tests`) under ASan + UBSan; verified loading all bundled skins (`0_default`, `xml_test`, `skin01`, etc.) and `English.ini` with system `libtinyxml2-dev` (`11.0.0`).

## Phase 3 — Qt 6 Desktop UI & Autostart (`linux/src/ui/`)
- **Status:** DONE
- **Files Created:**
  - [linux/src/ui/autostart.h](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/ui/autostart.h)
  - [linux/src/ui/autostart.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/ui/autostart.cpp)
  - [linux/src/ui/floating_window.h](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/ui/floating_window.h)
  - [linux/src/ui/floating_window.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/ui/floating_window.cpp)
  - [linux/src/ui/tray_controller.h](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/ui/tray_controller.h)
  - [linux/src/ui/tray_controller.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/ui/tray_controller.cpp)
  - [linux/src/ui/main.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/ui/main.cpp)
- **Verification Gate Output:**
  - Build + Test: `cmake -S linux -B linux/build -DCMAKE_BUILD_TYPE=Release && cmake --build linux/build -j$(nproc) && ctest --test-dir linux/build --output-on-failure` → Exit code `0`, zero warnings, `2/2` tests passed.
  - Hardening (`checksec --file=linux/build/trafficmonitor`): `Full RELRO`, `Canary found`, `NX enabled`, `PIE enabled`, `No RPATH`, `No RUNPATH`.
  - Headless smoke test (`timeout -s TERM 2 xvfb-run -a ./linux/build/trafficmonitor`): launched cleanly and ran until timeout (exit code `124`, zero crashes).

## Phase 4 — Debian Packaging (`debian/`)
- **Status:** DONE
- **Files Created:**
  - [linux/assets/trafficmonitor.desktop](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/assets/trafficmonitor.desktop)
  - [linux/assets/trafficmonitor.1](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/assets/trafficmonitor.1)
  - `linux/assets/icons/hicolor/{48x48,64x64,128x128,256x256}/apps/trafficmonitor.png` (exported from `TrafficMonitor/res/TrafficMonitor.ico`)
  - [debian/source/format](file:///home/mr_hacker/Downloads/TrafficMonitor/debian/source/format)
  - [debian/control](file:///home/mr_hacker/Downloads/TrafficMonitor/debian/control)
  - [debian/rules](file:///home/mr_hacker/Downloads/TrafficMonitor/debian/rules)
  - [debian/changelog](file:///home/mr_hacker/Downloads/TrafficMonitor/debian/changelog)
  - [debian/copyright](file:///home/mr_hacker/Downloads/TrafficMonitor/debian/copyright)
- **Verification Gate Output:**
  - Build: `dpkg-buildpackage -us -uc -b` → Exit code `0`, produced `../trafficmonitor_1.85.1_amd64.deb` (`498K`, SHA256 `fce8a80ee4727b34031377a169563096036d800bde6928fc43cad7f5b3630b23`).
  - Dependencies (`dpkg-deb -I`): `libc6 (>= 2.38), libgcc-s1 (>= 3.0), libqt6core6t64 (>= 6.11.2), libqt6gui6 (>= 6.11.2), libqt6widgets6 (>= 6.3.0), libstdc++6 (>= 13.1), libtinyxml2-11 (>= 11.0.0)`.
  - Policy (`lintian --fail-on error ../trafficmonitor_1.85.1_amd64.deb`): Exit code `0` (zero errors, zero warnings).
  - Note: Local `sudo apt install` / `apt purge` requires interactive sudo password; automated clean-room install/smoke/purge is wired into Phase 5 CI workflow.

## Phase 5 — CI/CD Release Workflow (`.github/workflows/release-linux-deb.yml`)
- **Status:** DONE
- **Files Created:**
  - [.github/workflows/release-linux-deb.yml](file:///home/mr_hacker/Downloads/TrafficMonitor/.github/workflows/release-linux-deb.yml)
- **Verification Gate Output:**
  - YAML validation (`yaml.safe_load`): `YAML_VALID: ['build-deb', 'release']`, exit code `0`.

---

## Parity Phase P1 — Unified Config Model & Advanced Options Dialog
- **Status:** DONE
- **Files Created / Updated:**
  - [linux/src/core/app_config.h](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/core/app_config.h)
  - [linux/src/core/app_config.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/core/app_config.cpp)
  - [linux/src/ui/options_dialog.h](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/ui/options_dialog.h)
  - [linux/src/ui/options_dialog.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/ui/options_dialog.cpp)
  - [linux/src/ui/floating_window.h](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/ui/floating_window.h)
  - [linux/src/ui/floating_window.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/ui/floating_window.cpp)
  - [linux/tests/test_core.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/tests/test_core.cpp)
- **Verification Gate Output:**
  - ASan+UBSan & Release `ctest`: `2/2` passed, zero warnings, `xvfb-run` smoke exit `124` (clean timeout).

## Parity Phase P2 — Fullscreen Auto-Hide & Global Hotkeys
- **Status:** DONE
- **Files Created / Updated:**
  - [linux/src/platform/fullscreen_detector.h](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/platform/fullscreen_detector.h)
  - [linux/src/platform/fullscreen_detector.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/platform/fullscreen_detector.cpp)
  - [linux/src/platform/hotkey_manager.h](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/platform/hotkey_manager.h)
  - [linux/src/platform/hotkey_manager.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/platform/hotkey_manager.cpp)
  - [linux/tests/test_platform.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/tests/test_platform.cpp)
- **Verification Gate Output:**
  - ASan+UBSan & Release `ctest`: `3/3` passed (`telemetry_unit_tests`, `core_unit_tests`, `platform_unit_tests`), zero warnings, `xvfb-run` smoke exit `124`.

## Parity Phase P3 — Alerts Engine, Connection Details, Traffic Graph & Auto-Update
- **Status:** DONE
- **Files Created / Updated:**
  - [linux/src/core/alert_engine.h](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/core/alert_engine.h)
  - [linux/src/core/alert_engine.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/core/alert_engine.cpp)
  - [linux/src/core/update_checker.h](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/core/update_checker.h)
  - [linux/src/core/update_checker.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/core/update_checker.cpp)
  - [linux/src/telemetry/net_details.h](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/telemetry/net_details.h)
  - [linux/src/telemetry/net_details.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/telemetry/net_details.cpp)
  - [linux/src/ui/connection_details_dialog.h](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/ui/connection_details_dialog.h)
  - [linux/src/ui/connection_details_dialog.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/ui/connection_details_dialog.cpp)
  - [linux/src/ui/history_dialog.h](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/ui/history_dialog.h)
  - [linux/src/ui/history_dialog.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/ui/history_dialog.cpp)
- **Verification Gate Output:**
  - ASan+UBSan & Release `ctest`: `3/3` passed (including `AlertEngine` cooldown, `NetDetails` sysfs parsing, and `UpdateChecker` SemVer/HTTPS tests), zero warnings, `xvfb-run` smoke exit `124`.

## Parity Phase P4 — Native Taskbar / Panel Embedding & D-Bus Bridge
- **Status:** DONE
- **Files Created / Updated:**
  - [linux/src/ui/taskbar_window.h](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/ui/taskbar_window.h)
  - [linux/src/ui/taskbar_window.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/ui/taskbar_window.cpp)
  - [linux/src/platform/dbus_service.h](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/platform/dbus_service.h)
  - [linux/src/platform/dbus_service.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/platform/dbus_service.cpp)
  - [linux/applets/xfce-genmon/trafficmonitor-genmon.sh](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/applets/xfce-genmon/trafficmonitor-genmon.sh)
  - [linux/applets/gnome-extension/trafficmonitor@linux/metadata.json](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/applets/gnome-extension/trafficmonitor@linux/metadata.json)
  - [linux/applets/gnome-extension/trafficmonitor@linux/extension.js](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/applets/gnome-extension/trafficmonitor@linux/extension.js)
  - [linux/applets/kde-plasmoid/org.trafficmonitor.panel/metadata.json](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/applets/kde-plasmoid/org.trafficmonitor.panel/metadata.json)
  - [linux/applets/kde-plasmoid/org.trafficmonitor.panel/contents/ui/main.qml](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/applets/kde-plasmoid/org.trafficmonitor.panel/contents/ui/main.qml)
- **Verification Gate Output:**
  - Applet syntax (`bash -n`, `json.load`): `JSON_OK`, exit code `0`.
  - ASan+UBSan & Release `ctest`: `3/3` passed, `xvfb-run` smoke exit `124`.

## Parity Phase P5 — Native Linux Plugin System (`dlopen` ABI + Reference Plugins)
- **Status:** DONE
- **Files Created / Updated:**
  - [linux/include/tm_plugin_api.h](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/include/tm_plugin_api.h)
  - [linux/src/core/plugin_manager.h](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/core/plugin_manager.h)
  - [linux/src/core/plugin_manager.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/core/plugin_manager.cpp)
  - [linux/plugins/battery/battery_plugin.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/plugins/battery/battery_plugin.cpp)
  - [linux/plugins/local_ip/local_ip_plugin.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/plugins/local_ip/local_ip_plugin.cpp)
  - [linux/plugins/demo/demo_plugin.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/plugins/demo/demo_plugin.cpp)
  - [linux/tests/test_plugins.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/tests/test_plugins.cpp)
  - [linux/tests/bad_abi_plugin.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/tests/bad_abi_plugin.cpp)
- **Verification Gate Output:**
  - ASan+UBSan & Release `ctest`: `4/4` passed (`telemetry_unit_tests`, `core_unit_tests`, `platform_unit_tests`, `plugin_unit_tests`) with zero leaks, zero compiler warnings, `xvfb-run` smoke exit `124`.

## Parity Phase P6 — Debian Packaging (`1.86.0`), Hardening & Release CI Update
- **Status:** DONE
- **Files Updated:**
  - [linux/CMakeLists.txt](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/CMakeLists.txt)
  - [debian/control](file:///home/mr_hacker/Downloads/TrafficMonitor/debian/control)
  - [debian/changelog](file:///home/mr_hacker/Downloads/TrafficMonitor/debian/changelog)
  - [.github/workflows/release-linux-deb.yml](file:///home/mr_hacker/Downloads/TrafficMonitor/.github/workflows/release-linux-deb.yml)
- **Verification Gate Output:**
  - `checksec --file=linux/build/trafficmonitor`: `Full RELRO`, `Canary found`, `NX enabled`, `PIE enabled`, `No RPATH`, `No RUNPATH`, `FORTIFY: Yes`.
  - `dpkg-buildpackage -us -uc -b`: Exit code `0`, produced `../trafficmonitor_1.86.0_amd64.deb` (`640676` bytes, SHA256 `51255cfd7fcef07f1b9fd2fb72ce63c53e78bc45bf7b2deb9f1e7fbda2fe3579`).
  - `lintian --fail-on error ../trafficmonitor_1.86.0_amd64.deb`: Exit code `0` (0 errors, 0 warnings).
  - CI YAML (`yaml.safe_load`): `YAML_VALID: ['build-deb', 'release']`.

## Parity Phase P7 — Full Windows UI/UX, Taskbar Graphs, Calendar & Localization Parity
- **Status:** DONE
- **Files Created / Updated:**
  - [linux/src/core/lang_loader.h](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/core/lang_loader.h)
  - [linux/src/core/lang_loader.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/core/lang_loader.cpp)
  - [linux/src/core/app_config.h](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/core/app_config.h)
  - [linux/src/core/app_config.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/core/app_config.cpp)
  - [linux/src/ui/skin_dialog.h](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/ui/skin_dialog.h)
  - [linux/src/ui/skin_dialog.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/ui/skin_dialog.cpp)
  - [linux/src/ui/icon_select_dialog.h](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/ui/icon_select_dialog.h)
  - [linux/src/ui/icon_select_dialog.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/ui/icon_select_dialog.cpp)
  - [linux/src/ui/floating_window.h](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/ui/floating_window.h)
  - [linux/src/ui/floating_window.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/ui/floating_window.cpp)
  - [linux/src/ui/taskbar_window.h](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/ui/taskbar_window.h)
  - [linux/src/ui/taskbar_window.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/ui/taskbar_window.cpp)
  - [linux/src/ui/history_dialog.h](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/ui/history_dialog.h)
  - [linux/src/ui/history_dialog.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/ui/history_dialog.cpp)
  - [linux/src/ui/connection_details_dialog.h](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/ui/connection_details_dialog.h)
  - [linux/src/ui/connection_details_dialog.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/ui/connection_details_dialog.cpp)
  - [linux/src/ui/options_dialog.h](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/ui/options_dialog.h)
  - [linux/src/ui/options_dialog.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/ui/options_dialog.cpp)
  - [linux/src/ui/tray_controller.h](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/ui/tray_controller.h)
  - [linux/src/ui/tray_controller.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/ui/tray_controller.cpp)
  - [linux/CMakeLists.txt](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/CMakeLists.txt)
  - [linux/tests/test_core.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/tests/test_core.cpp)
- **Verification Gate Output:**
  - ASan+UBSan & Release `ctest`: `4/4` passed (`telemetry_unit_tests`, `core_unit_tests`, `platform_unit_tests`, `plugin_unit_tests`), zero warnings, zero leaks.
  - `checksec --file=linux/build/trafficmonitor`: `Full RELRO`, `Canary found`, `NX enabled`, `PIE enabled`, `No RPATH`, `No RUNPATH`, `FORTIFY: Yes`.
  - Headless smoke (`xvfb-run`): `SMOKE_EXIT=124` (clean run until timeout).
  - `dpkg-buildpackage -us -uc -b`: Exit code `0`, produced `../trafficmonitor_1.86.0_amd64.deb` (`691K`, SHA256 `72748d058cc7b1868e5536dced6eb1900cfc0c5a325a5a24076c7ecd34d885ac`).
  - `lintian --fail-on error ../trafficmonitor_*.deb`: Exit code `0` (0 errors, 0 warnings).

## Parity Phase P8 — Native Kali Linux / XFCE Taskbar Panel Embedding
- **Status:** DONE
- **Files Created / Updated:**
  - [linux/src/platform/xfce_panel_helper.h](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/platform/xfce_panel_helper.h)
  - [linux/src/platform/xfce_panel_helper.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/platform/xfce_panel_helper.cpp)
  - [linux/src/platform/dbus_service.h](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/platform/dbus_service.h)
  - [linux/src/platform/dbus_service.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/platform/dbus_service.cpp)
  - [linux/applets/xfce-genmon/trafficmonitor-genmon.sh](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/applets/xfce-genmon/trafficmonitor-genmon.sh)
  - [linux/src/ui/taskbar_window.h](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/ui/taskbar_window.h)
  - [linux/src/ui/taskbar_window.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/ui/taskbar_window.cpp)
  - [linux/src/ui/tray_controller.h](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/ui/tray_controller.h)
  - [linux/src/ui/tray_controller.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/ui/tray_controller.cpp)
  - [linux/src/core/app_config.h](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/core/app_config.h)
  - [linux/CMakeLists.txt](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/CMakeLists.txt)
  - [linux/tests/test_platform.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/tests/test_platform.cpp)
- **Verification Gate Output:**
  - ASan+UBSan & Release `ctest`: `4/4` passed, zero compiler warnings, zero leaks.
  - `checksec --file=linux/build/trafficmonitor`: `Full RELRO`, `Canary found`, `NX enabled`, `PIE enabled`, `No RPATH`, `No RUNPATH`, `FORTIFY: Yes`.
  - `dpkg-buildpackage -us -uc -b`: Exit code `0`, produced `../trafficmonitor_1.86.0_amd64.deb` (`712K`, SHA256 `b216d534964a7ab3c36a941846923c4671ca7c03dc758d55176ea45b803fcd3e`).
  - `lintian --fail-on error ../trafficmonitor_*.deb`: Exit code `0` (0 errors, 0 warnings).
  - Live Kali Linux XFCE (`xfce4-panel` 4.20.8 + `xfce4-genmon-plugin` 4.3.0): verified `plugin-30` auto-registered in `panel-1` beside `systray` and live 2-row Pango markup + tooltip + D-Bus click action rendered cleanly.

---

## Security & Anti-Regression Checklist
- [x] **Least privilege:** Runs as unprivileged user via `/proc` and `/sys/class/hwmon`; zero `WinRing0` / root requirements.
- [x] **No vulnerable bundled deps:** Links system `libtinyxml2-11` (`11.0.0`) via `find_package(tinyxml2 REQUIRED)`; excludes Windows binaries/DLLs.
- [x] **URL & input safety:** `IsSafeExternalUrl()` enforces `https://`/`http://`/`mailto:` allowlist and rejects control characters/whitespace (unit-tested under ASan+UBSan).
- [x] **Hardened ELF:** `checksec` confirmed `Full RELRO`, `Canary found`, `NX enabled`, `PIE enabled`, `No RPATH`, `No RUNPATH`.
- [x] **No unverified claims:** All build, test, sanitizer, `checksec`, `xvfb-run`, `dpkg-buildpackage`, `lintian`, and YAML validation outputs recorded above.
