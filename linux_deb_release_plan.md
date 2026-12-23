# TrafficMonitor Linux `.deb` Release Plan (Context-Aware & Anti-Hallucination)

## 0. Execution Guardrails (Context Budget & Anti-Hallucination Rules)

To prevent context-window overflow and hallucinated APIs, file paths, or Debian package names during execution, every phase in this plan follows five mandatory rules:

1. **Extract-Once Spec (`docs/linux_spec.md`):** Never load the 100+ legacy Windows/MFC `.cpp` files into the same context as Linux implementation. In Phase 0, extract the exact skin XML/INI keys, language `.ini` keys, and history file format into a compact (<300 lines) `docs/linux_spec.md` with source line citations. Downstream phases read `docs/linux_spec.md` instead of legacy MFC code.
2. **Bounded Execution Units (1–4 Files per Unit):** Every unit has an explicit **Read Scope** (max ~3–5 files) and **Write Scope** (max 1–4 files). Do not bundle UI, telemetry, and Debian packaging into one turn.
3. **Checkpoint & Compaction Boundaries:** After each phase passes its verification gate, record the exact status, file paths, and command outputs in `docs/linux_release_ledger.md` and compact context (or start a fresh subagent) before starting the next phase.
4. **Zero-Guessing Verification (No Hallucinated Packages/APIs):**
   - Before writing `CMakeLists.txt` or `debian/control`, query the actual host/container environment (`apt-cache policy`, `pkg-config --list-all`, `cmake --version`) to confirm exact package names and library versions.
   - Before claiming any step is complete, run the real build/packaging/lint command and verify exit code `0`. Never assume a `.deb` builds or installs without running it.
5. **Ground-Truth File Citations:** Every symbol, config key, or file path referenced must come from direct file reads or command output in the current or ledger-recorded session—never from memory.

---

## 1. Strategic Choice (Decide Before Phase 0)

The existing codebase in [TrafficMonitor](file:///home/mr_hacker/Downloads/TrafficMonitor/TrafficMonitor) is Windows-only C++/MFC (GDI/Direct2D/DirectComposition, Win32 Taskbar, IP Helper API, PDH, WinINet, Task Scheduler). Choose one path:

| Dimension | Option A: Native Linux Port (Recommended) | Option B: Wine-Wrapped Lite `.deb` |
| :--- | :--- | :--- |
| **Runtime** | Native C++17 + Qt 6 (`linux/` subproject) | Pre-built Windows `TrafficMonitor Lite` via `wine` |
| **System Integration** | Native floating widget, StatusNotifierItem tray, XDG autostart, `/sys/class/hwmon` temps (no root) | Floating window via Wine (`WineTaskbarDlg`); no native panel embedding or hardware temps |
| **Dependencies** | Lightweight (`libqt6widgets6`, `libqt6network6`, etc.) | Heavy (`wine64` / `wine`) |
| **Effort** | 6 bounded phases (~2–4 weeks) | 3 bounded phases (~1–2 days) |
| **Security Posture** | Unprivileged user only, no `WinRing0`, hardened ELF | No `WinRing0` (Lite build), isolated Wine prefix |

---

## 2. Option A: Native Linux Port + `.deb` Packaging (Bounded Phases)

### Phase 0 — Environment Discovery & Compact Spec Extraction (Read-Only)
- **Read Scope (strict):**
  - [SkinFile.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/TrafficMonitor/SkinFile.cpp) (XML/INI key names only)
  - [HistoryTrafficFile.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/TrafficMonitor/HistoryTrafficFile.cpp) (file format only)
  - [English.ini](file:///home/mr_hacker/Downloads/TrafficMonitor/TrafficMonitor/language/English.ini) (header & key format only)
  - [tinyxml2.h](file:///home/mr_hacker/Downloads/TrafficMonitor/TrafficMonitor/tinyxml2/tinyxml2.h) (version check)
- **Commands to Ground Environment (No Guessing):**
  - Check host distro, compiler, CMake, Qt6, and Debian packaging tools (`lsb_release -a`, `g++ --version`, `cmake --version`, `apt-cache policy qt6-base-dev debhelper lintian`).
- **Write Scope:** `docs/linux_spec.md` (≤300 lines) + `docs/linux_release_ledger.md`.
- **Gate:** Spec lists exact verified XML/INI keys with source line links + verified `apt` package names. **→ Checkpoint & compact context.**

### Phase 1 — Linux Telemetry Library (`linux/src/telemetry/`)
- **Read Scope:** `docs/linux_spec.md` only.
- **Write Scope (1 unit per module):**
  1. `net_monitor.{h,cpp}` — parse `/proc/net/dev` (and `getifaddrs`) for per-interface RX/TX bytes/sec.
  2. `sys_monitor.{h,cpp}` — parse `/proc/stat`, `/proc/meminfo`, `/proc/cpuinfo`, `/proc/diskstats`.
  3. `hwmon_monitor.{h,cpp}` — read `/sys/class/hwmon/*/temp*_input` (unprivileged; no kernel driver). Optional `dlopen("libnvidia-ml.so.1")` for NVIDIA GPU.
  4. Unit tests (`linux/tests/test_telemetry.cpp`) with fixture files (synthetic `/proc` and `hwmon` samples) so tests are deterministic.
- **Gate:** `cmake --build build && ctest --test-dir build --output-on-failure` passes 100%. **→ Update ledger & compact context.**

### Phase 2 — Core Config, Skin, Language, & History (`linux/src/core/`)
- **Read Scope:** `docs/linux_spec.md` + 1 sample skin (`TrafficMonitor/skins/0_default/`) + `linux/src/telemetry/` headers.
- **Write Scope:**
  1. `paths.{h,cpp}` — XDG paths (`$XDG_CONFIG_HOME/trafficmonitor`, `$XDG_DATA_HOME/trafficmonitor`, `/usr/share/trafficmonitor`).
  2. `skin_loader.{h,cpp}` — parse `skin.xml` / `skin.ini` using system `libtinyxml2-dev` (avoids bundling vulnerable v8.0.0) + PNG/BMP assets.
  3. `lang_loader.{h,cpp}` & `history_store.{h,cpp}` — load `language/*.ini` and persist daily traffic history.
  4. `url_guard.{h,cpp}` — strict allowlist (`https://`, `http://`, `mailto:`) before opening any external link.
- **Gate:** Unit tests successfully load at least 3 real skins from `TrafficMonitor/skins/` and `English.ini` with zero crashes or sanitizer errors (`-fsanitize=address,undefined`). **→ Update ledger & compact context.**

### Phase 3 — Qt 6 Desktop UI & Autostart (`linux/src/ui/`)
- **Read Scope:** `docs/linux_spec.md` + headers from `linux/src/telemetry/` and `linux/src/core/` (no `.cpp` internals).
- **Write Scope:**
  1. `floating_window.{h,cpp}` — frameless, translucent, always-on-top `QWidget` rendering skin background + live metrics.
  2. `tray_controller.{h,cpp}` — `QSystemTrayIcon` (StatusNotifierItem) with adapter switcher, skin selector, history dialog, settings, and quit.
  3. `autostart.{h,cpp}` — create/remove `~/.config/autostart/trafficmonitor.desktop`.
  4. `main.cpp` — single-instance lock (`QLockFile`), signal handling, Qt event loop.
- **Gate:** Binary compiles with hardening flags (`-fstack-protector-strong -D_FORTIFY_SOURCE=2 -fPIE -Wl,-z,relro,-z,now`), launches cleanly under `xvfb-run` (smoke test) and desktop session, and passes `checksec`. **→ Update ledger & compact context.**

### Phase 4 — Debian Packaging (`debian/`)
- **Read Scope:** `docs/linux_release_ledger.md` + `linux/CMakeLists.txt` only.
- **Write Scope:**
  - `debian/control` (using only `apt-cache`-verified package names; `${shlibs:Depends}`, `${misc:Depends}`)
  - `debian/rules` (`dh $@ --buildsystem=cmake --sourcedirectory=linux`)
  - `debian/changelog`, `debian/copyright` (DEP-5), `debian/source/format`
  - `linux/assets/trafficmonitor.desktop` + hicolor PNG icons
- **FHS Install Layout:**
  - `/usr/bin/trafficmonitor`
  - `/usr/share/trafficmonitor/{skins,language}/`
  - `/usr/share/applications/trafficmonitor.desktop`
  - `/usr/share/icons/hicolor/*/apps/trafficmonitor.png`
- **Gate (Mandatory Evidence):**
  ```bash
  dpkg-buildpackage -us -uc -b
  dpkg-deb -c ../trafficmonitor_*.deb
  lintian --fail-on error ../trafficmonitor_*.deb
  ```
  Verify zero `lintian` errors and test `apt install ./trafficmonitor_*.deb` + `apt purge trafficmonitor` in a clean Ubuntu/Debian container. **→ Update ledger & compact context.**

### Phase 5 — CI/CD Release Workflow (`.github/workflows/release-linux-deb.yml`)
- **Read Scope:** `docs/linux_release_ledger.md` + `debian/control`.
- **Write Scope:** `.github/workflows/release-linux-deb.yml`
  - Matrix build (`ubuntu-24.04` `amd64`, optional `arm64`) on tags `v*.*.*` and `workflow_dispatch`.
  - Runs `ctest`, `dpkg-buildpackage`, `lintian`, `sha256sum`, and uploads `.deb` + `SHA256SUMS` to GitHub Releases.
- **Gate:** Validate workflow YAML syntax and run a test build on a branch/PR before tagging a release.

---

## 3. Option B: Wine-Wrapped Lite `.deb` (Bounded Fast Path)

If shipping the existing Windows **Lite** binary (`WITHOUT_TEMPERATURE`) via Wine:

1. **Phase B1 — Artifact Verification:** Obtain/verify the `TrafficMonitor_Lite` x64 zip and its `SHA256` checksum (confirm no `LibreHardwareMonitorLib.dll` / `WinRing0` is present).
2. **Phase B2 — Wrapper & Packaging:**
   - Install files under `/opt/trafficmonitor/` (`TrafficMonitor.exe`, `skins/`, `language/`).
   - Add `/usr/bin/trafficmonitor` launcher setting per-user `WINEPREFIX="$HOME/.local/share/trafficmonitor/wine"`.
   - Add `.desktop` entry, icon, and `DEBIAN/control` (`Architecture: amd64`, `Depends: wine64 | wine`).
3. **Phase B3 — Build & Clean-Room Test:**
   - Build with `dpkg-deb --build --root-owner-group` (or `dpkg-buildpackage`), verify with `lintian`, and test install/launch/purge in a clean container/VM.

---

## 4. Security & Anti-Regression Checklist (Verified Before Tagging)

- [ ] **Least privilege:** Runs as normal user; never requires `sudo`/root or kernel drivers.
- [ ] **No vulnerable bundled deps:** Uses system `libtinyxml2` (or updated v10+); excludes `WinRing0` / `LibreHardwareMonitorLib.dll`.
- [ ] **URL & input safety:** External URLs validated for `https://`/`http://`/`mailto:` before `xdg-open` / `QDesktopServices::openUrl`; HTTP responses size- and timeout-bounded.
- [ ] **Hardened ELF (Option A):** `checksec` confirms Full RELRO, Stack Canary, NX, and PIE.
- [ ] **No unverified claims:** Every checklist item has recorded command output in `docs/linux_release_ledger.md`.
