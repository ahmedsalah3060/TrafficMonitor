# TrafficMonitor Linux Port — Compact Specification

> Extracted from ground-truth source reads in Phase 0. Downstream phases read this spec instead of legacy Windows/MFC `.cpp` files.

---

## 1. Host Environment & Verified Debian/APT Packages

- **Host OS:** Kali GNU/Linux Rolling (`2026.3`, `kali-rolling`, `amd64`)
- **Compiler:** `g++ 16.2.0` (`Debian 16.2.0-3`), C++17 target
- **Build Tools:** `cmake 4.3.4`, `pkg-config 2.5.1`, `dpkg-dev 1.23.11+kali1`, `debhelper 14.5` (provides `debhelper-compat (= 13)` and `(= 14)`), `xvfb 2:21.1.24-1`
- **Verified `apt` Build-Depends / Tooling Packages:**
  - `qt6-base-dev` (candidate `6.11.2+dfsg-5`) — Qt 6 Core, Gui, Widgets, Network
  - `libtinyxml2-dev` (candidate `11.0.0+dfsg-1+b3`) — replaces bundled `TrafficMonitor/tinyxml2/tinyxml2.h` v`8.0.0` (lines 101–107)
  - `debhelper-compat (= 13)` (virtual package provided by `debhelper 14.5`)
  - `lintian` (candidate `2.144.0`) — `.deb` policy check
  - `checksec` (candidate `2.6.0-2`) — ELF hardening check
- **Verified Runtime Libraries (auto-resolved via `${shlibs:Depends}`):**
  - `libqt6core6t64`, `libqt6gui6`, `libqt6widgets6`, `libqt6network6`, `libtinyxml2-*`

---

## 2. Skin Format Specification

Source: [SkinFile.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/TrafficMonitor/SkinFile.cpp), [SkinFile.h](file:///home/mr_hacker/Downloads/TrafficMonitor/TrafficMonitor/SkinFile.h)

### 2.1 File Resolution & Assets (`SkinFile.cpp:89-156`)
- Directory: `<skin_dir>/<skin_name>/`
- Metadata: prefer `skin.xml`; fallback to `skin.ini` if `skin.xml` does not exist (`SkinFile.cpp:91-93`).
- Background images (`SkinFile.cpp:131-154`, verified in `TrafficMonitor/skins/`):
  - Prefer PNG: `background.png` (compact `layout_s`) and `background_l.png` (expanded `layout_l`).
  - Fallback to BMP if either PNG is missing: `background.bmp` and `background_l.bmp`.

### 2.2 Alignment Enum (`SkinFile.h:42-48`, `SkinFile.cpp:67-87`)
| Value | Enum | Behavior |
| :--- | :--- | :--- |
| `0` | `LEFT` | Left-aligned `label + value` |
| `1` | `RIGHT` | Right-aligned `label + value` |
| `2` | `CENTER` | Center-aligned `label + value` |
| `3` | `SIDE` | Label left-aligned, value right-aligned (when total text width < item width) |

### 2.3 Display Item XML Node Names (`SkinFile.cpp:713-760`)
| Enum | XML Node Name |
| :--- | :--- |
| `TDI_UP` | `up` |
| `TDI_DOWN` | `down` |
| `TDI_TOTAL_SPEED` | `total_speed` |
| `TDI_TODAY_TRAFFIC` | `today_traffic` |
| `TDI_CPU` | `cpu` |
| `TDI_MEMORY` | `memory` |
| `TDI_GPU_USAGE` | `gpu` |
| `TDI_CPU_TEMP` | `cpu_temperature` |
| `TDI_GPU_TEMP` | `gpu_temperature` |
| `TDI_HDD_TEMP` | `hdd_temperature` |
| `TDI_MAIN_BOARD_TEMP` | `main_board_temperature` |
| `TDI_HDD_USAGE` | `hdd` |
| `TDI_CPU_FREQ` | `cpu_freq` |

### 2.4 `skin.xml` Schema (`SkinFile.cpp:24-65, 158-301`)
Root element contains child sections:
- `<skin>`:
  - `<text_color>`: comma-separated integer `COLORREF` (`0x00BBGGRR`, i.e., `R = val & 0xFF`, `G = (val >> 8) & 0xFF`, `B = (val >> 16) & 0xFF`) values (`SkinFile.cpp:176-192`).
  - `<specify_each_item_color>`: boolean (`"true"`/`"1"` vs `"false"`/`"0"`) (`SkinFile.cpp:194-197`).
  - `<skin_author>`: UTF-8 string (`SkinFile.cpp:199-202`).
  - `<font name="..." size="..." style="..."/>`: `style` bitmask: bit 0 = bold, bit 1 = italic, bit 2 = underline, bit 3 = strike_out (`SkinFile.cpp:204-213`).
  - `<display_text>`: child elements named by XML node name (e.g. `<up>UP: </up>`) (`SkinFile.cpp:214-222`).
- `<layout text_height="..." no_label="...">`:
  - `<layout_l width="..." height="...">` (expanded / "show more info")
  - `<layout_s width="..." height="...">` (compact)
  - Each contains item elements (`<up>`, `<down>`, `<cpu>`, `<memory>`, etc.) with attributes: `x`, `y`, `width`, `align` (0–3), `show` (bool) (`SkinFile.cpp:24-33, 226-237`).
- `<preview width="..." height="...">`:
  - `<l x="..." y="..."/>`, `<s x="..." y="..."/>` (`SkinFile.cpp:239-256`).
- `<plugin_map>`: optional `<node_name>plugin_id</node_name>` (`SkinFile.cpp:258-265`).

### 2.5 `skin.ini` Schema (`SkinFile.cpp:303-394`)
- `[skin]`:
  - `text_color` (comma-separated `COLORREF` ints), `specify_each_item_color` (bool), `skin_author` (string, default `"unknow"`)
  - Font keys: `font_name`, `font_size`, `font_style` (or defaults: system font, size `10`)
  - Display text keys: `up_string`, `down_string`, `cpu_string`, `memory_string` (`SkinFile.cpp:333-336`)
- `[layout]`:
  - Global: `text_height` (20), `no_text` (false), `preview_width` (238), `preview_height` (105), `preview_x_l` (0), `preview_y_l` (47), `preview_x_s` (0), `preview_y_s` (0)
  - Large (`_l`): `width_l` (220), `height_l` (43); for `<item>` in `{up, down, cpu, memory}`: `<item>_x_l`, `<item>_y_l`, `<item>_width_l`, `<item>_align_l`, `show_<item>_l` (all default `true`)
  - Small (`_s`): `width_s` (220), `height_s` (28); for `<item>` in `{up, down, cpu, memory}`: `<item>_x_s`, `<item>_y_s`, `<item>_width_s`, `<item>_align_s`, `show_<item>_s` (`up`/`down` default `true`, `cpu`/`memory` default `false`)

---

## 3. Language `.ini` Format Specification

Source: [English.ini](file:///home/mr_hacker/Downloads/TrafficMonitor/TrafficMonitor/language/English.ini) (lines 1–120)

- Encoding: UTF-8 (may contain UTF-8 BOM).
- Comments: lines starting with `;`.
- `[general]` section (`English.ini:1-6`):
  - `BCP_47 = "en-US"`
  - `DISPLAY_NAME = "English"`
  - `TRANSLATOR = ""`
  - `TRANSLATOR_URL = ""`
  - `DEFAULT_FONT = "Segoe UI"`
- `[text]` section (`English.ini:8-120`):
  - `KEY = "Value"` (optional spaces around `=`; outer double quotes stripped; escaped `\r\n` or `\n` unescaped; doubled quotes `""` inside value unescaped to `"`).
  - Key examples: `IDS_TRAFFICMONITOR`, `IDS_UPLOAD`, `IDS_DOWNLOAD`, `IDS_MEMORY`, `IDS_UPLOAD_DISP` (`"UP"`), `IDS_DOWNLOAD_DISP` (`"DN"`), `IDS_MEMORY_DISP` (`"MEM"`), `IDS_TRAFFIC_USED_TODAY`, `IDS_CPU_USAGE`, `IDS_MEMORY_USAGE`, `IDS_NO_CONNECTION`, `IDS_CHANGE_SKIN`, `IDS_OPEN_HISTORICAL_TRAFFIC`, `IDS_OPEN_OPTION_SETTINGS`, `IDS_SHOW_HIDE_MORE_INFO`.

---

## 4. History Traffic File Format Specification

Source: [HistoryTrafficFile.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/TrafficMonitor/HistoryTrafficFile.cpp) (lines 14–248)

- File name (Linux XDG data dir): `$XDG_DATA_HOME/trafficmonitor/history_traffic.dat`
- Line 1 (header, `HistoryTrafficFile.cpp:64-66, 238-246`):
  - `lines: "<N>"` where `<N>` is total number of daily records.
- Line 2+ (records, newest first; line 2 is today, `HistoryTrafficFile.cpp:28-42, 169-226`):
  - Standard (separate up/down in KiB): `YYYY/MM/DD <up_kBytes>/<down_kBytes>`
  - Legacy mixed (total in KiB): `YYYY/MM/DD <down_kBytes>` (no `/` after index 11; `mixed = true`, `up_kBytes = 0`).
- Validation on load (`HistoryTrafficFile.cpp:173-195`):
  - Skip lines with length `< 12`, year outside `[1900, 3000]`, month outside `[1, 12]`, day outside `[1, 31]`, or `up_kBytes + down_kBytes == 0`.

---

## 5. Linux Architecture & Security Guardrails

- **XDG Directories:**
  - Config: `$XDG_CONFIG_HOME/trafficmonitor` (default `~/.config/trafficmonitor`)
  - Data: `$XDG_DATA_HOME/trafficmonitor` (default `~/.local/share/trafficmonitor`)
  - System read-only assets: `/usr/share/trafficmonitor/{skins,language}`
  - Autostart: `~/.config/autostart/trafficmonitor.desktop`
- **Telemetry (Unprivileged, No Kernel Drivers):**
  - Network: `/proc/net/dev` + `getifaddrs()`
  - CPU/Memory/Disk: `/proc/stat`, `/proc/meminfo`, `/proc/cpuinfo`, `/proc/diskstats`
  - Temperatures: `/sys/class/hwmon/hwmon*/temp*_input` + optional `dlopen("libnvidia-ml.so.1")`
- **Security:**
  - External URL allowlist: `https://`, `http://`, `mailto:` only.
  - Hardened ELF build flags: `-fstack-protector-strong -D_FORTIFY_SOURCE=2 -fPIE -Wl,-z,relro,-z,now`.
  - System `libtinyxml2-dev` (>= 10), zero `WinRing0` / Windows binaries.
