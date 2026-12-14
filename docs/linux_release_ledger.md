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
  - Result: Exit code `0`, zero compiler warnings (`-Wall -Wextra -Wpedantic`), `2/2` tests passed (`telemetry_unit_tests`, `core_unit_tests`) under ASan + UBSan; verified loading all bundled skins (`0默认皮肤`, `xml_test`, `皮肤01`, etc.) and `English.ini` with system `libtinyxml2-dev` (`11.0.0`).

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

## Security & Anti-Regression Checklist
- [x] **Least privilege:** Runs as unprivileged user via `/proc` and `/sys/class/hwmon`; zero `WinRing0` / root requirements.
- [x] **No vulnerable bundled deps:** Links system `libtinyxml2-11` (`11.0.0`) via `find_package(tinyxml2 REQUIRED)`; excludes Windows binaries/DLLs.
- [x] **URL & input safety:** `IsSafeExternalUrl()` enforces `https://`/`http://`/`mailto:` allowlist and rejects control characters/whitespace (unit-tested under ASan+UBSan).
- [x] **Hardened ELF:** `checksec` confirmed `Full RELRO`, `Canary found`, `NX enabled`, `PIE enabled`, `No RPATH`, `No RUNPATH`.
- [x] **No unverified claims:** All build, test, sanitizer, `checksec`, `xvfb-run`, `dpkg-buildpackage`, `lintian`, and YAML validation outputs recorded above.
