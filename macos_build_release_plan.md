# خطة بناء وإصدار TrafficMonitor لنظام macOS ورفعه على GitHub Releases

## 1. تحليل الوضع الحالي للمستودع (Ground-Truth Audit)

بعد فحص مستودع `ahmedsalah3060/TrafficMonitor`، يتضح أن لدينا أساسًا ممتازًا يوفّر حوالي **85%** من العمل:

- **الكود الأساسي (C++17 + Qt 6):** موجود بالفعل في [linux/](file:///home/mr_hacker/Downloads/TrafficMonitor/linux) بنسخة `1.86.0` ([linux/CMakeLists.txt](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/CMakeLists.txt)) ومقسّم بنظافة إلى:
  - `tm_core` (الإعدادات، السكنات، اللغات، السجل اليومي، سجل التطبيقات، فحص التحديثات، مدير الإضافات)
  - `tm_telemetry` (مراقبة الشبكة، تفاصيل الواجهات، حركة الشبكة لكل تطبيق، المعالج والذاكرة والقرص، الحرارة)
  - `tm_platform` (اكتشاف ملء الشاشة، الاختصارات العامة، D-Bus، XFCE helper)
  - `trafficmonitor` UI (النافذة العائمة، شريط المهام، أيقونة التراي، نوافذ الإعدادات والسجل)
- **الإصدار الحالي على GitHub:** يوجد Draft Release للوسم `v1.86.0` باسم `TrafficMonitor v1.86.0 (Linux Native + Universal)` ويتم بناء حزم Linux `.deb` عبر [.github/workflows/release-linux-deb.yml](file:///home/mr_hacker/Downloads/TrafficMonitor/.github/workflows/release-linux-deb.yml).
- **بيئة العمل الحالية:** جهازك يعمل على Linux (`x86_64`)، لذلك البناء الفعلي لحزم macOS (`.app` و `.dmg`) سيتم تلقائيًا ومجانًا على **GitHub Actions macOS Runners**:
  - `macos-15` لمعالجات **Apple Silicon (`arm64`)**
  - `macos-15-intel` لمعالجات **Intel (`x86_64`)**
  > [!IMPORTANT]
  > تم إيقاف `macos-14` نهائيًا في نوفمبر 2026، لذا سنعتمد على `macos-15` و `macos-15-intel` مباشرةً.

---

## 2. الاستراتيجية المعمارية

نُبقي مشروع [linux/CMakeLists.txt](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/CMakeLists.txt) متوافقًا مع Linux و macOS عبر عزل الكود الخاص بكل نظام (`#ifdef __APPLE__` / `if(APPLE)` أو ملفات backend منفصلة)، مع إضافة مجلد `macos/` لملفات التغليف (`Info.plist.in`، سكربت `.dmg`، سكربت توليد `.icns`).

**لماذا هذا الخيار هو الأفضل؟**
- صفر تأثير أو كسر على حزم Debian الحالية (`debian/rules` و `release-linux-deb.yml`).
- مشاركة كاملة للواجهات (Qt 6 Widgets)، السكنات ([TrafficMonitor/skins](file:///home/mr_hacker/Downloads/TrafficMonitor/TrafficMonitor))، اللغات، والسجلات.
- الحفاظ على نفس رقم الإصدار والمزايا بين Linux و macOS.

---

## 3. مراحل التنفيذ (Phased Implementation Plan)

### المرحلة 1: تهيئة CMake وطبقة Core و Plugins لنظام macOS
**الملفات المستهدفة:**
- [linux/CMakeLists.txt](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/CMakeLists.txt)
- [linux/src/core/paths.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/core/paths.cpp)
- [linux/src/core/plugin_manager.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/core/plugin_manager.cpp)
- [linux/src/core/update_checker.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/core/update_checker.cpp)
- [linux/plugins/battery/battery_plugin.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/plugins/battery/battery_plugin.cpp)

**التعديلات المطلوبة:**
1. **إعدادات CMake لـ Apple Clang / macOS:**
   - حصر أعلام ELF (`-fPIE`, `-pie`, `-Wl,-z,relro`, `-Wl,-z,now`, `-Wl,--disable-new-dtags`) داخل `if(UNIX AND NOT APPLE)`.
   - جعل `Qt6::DBus` و `X11::X11` للينكس فقط (`if(NOT APPLE)`).
   - إضافة دعم `MACOSX_BUNDLE` لهدف `trafficmonitor` وتحديد `CMAKE_OSX_DEPLOYMENT_TARGET` (`13.0` أو `14.0`).
   - ربط أطر macOS النظامية: `Cocoa`, `IOKit`, `CoreFoundation`, `SystemConfiguration`.
2. **مسارات macOS القياسية في [paths.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/core/paths.cpp):**
   - `config_dir` و `data_dir`: `~/Library/Application Support/TrafficMonitor`
   - `system_data`: `<App.app>/Contents/Resources` (عبر `_NSGetExecutablePath` / مسار التنفيذي).
   - `autostart_dir`: `~/Library/LaunchAgents`
3. **دعم `.dylib` في [plugin_manager.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/core/plugin_manager.cpp):**
   - البحث عن امتداد `.dylib` على macOS بدل `.so` فقط، وإضافة `<App.app>/Contents/PlugIns/trafficmonitor` لمسارات البحث في [tray_controller.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/ui/tray_controller.cpp).
4. **الإضافات المدمجة (`plugins/`):**
   - `local_ip_plugin.cpp` و `demo_plugin.cpp`: يعملان على macOS بدون تعديل (`getifaddrs` مدعومة).
   - `battery_plugin.cpp`: إضافة فرع `#ifdef __APPLE__` لقراءة نسبة البطارية وحالة الشحن عبر `IOKit/ps/IOPowerSources.h` (`IOPSCopyPowerSourcesInfo`).

---

### المرحلة 2: طبقة القياسات (Telemetry Backends لنظام macOS)
حاليًا تقرأ ملفات `linux/src/telemetry/` من `/proc` و `/sys` و `NETLINK_SOCK_DIAG` (غير موجودة على macOS). سنضيف تنفيذًا أصيلًا لـ macOS بدون الحاجة لصلاحيات `root`:

| الملف | بديل macOS الأصيل (Unprivileged) |
| :--- | :--- |
| [net_monitor.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/telemetry/net_monitor.cpp) | `getifaddrs()` مع `AF_LINK` و `struct if_data` (`ifi_ibytes`, `ifi_obytes`) لحساب سرعة الرفع والتحميل لكل واجهة |
| [net_details.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/telemetry/net_details.cpp) | `getifaddrs()` (`AF_LINK` لعنوان MAC عبر `LLADDR`، و `ifi_mtu` و `ifi_baudrate` و `ifi_ipackets/opackets` و `IFF_UP/RUNNING`) |
| [sys_monitor.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/telemetry/sys_monitor.cpp) | **CPU:** `host_processor_info(PROCESSOR_CPU_LOAD_INFO)` · **RAM:** `sysctl("hw.memsize")` + `host_statistics64(HOST_VM_INFO64)` · **Disk:** إحصائيات `IOBlockStorageDriver` عبر IOKit |
| [hwmon_monitor.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/telemetry/hwmon_monitor.cpp) | إرجاع آمن (`std::nullopt`) عند عدم توفر قراءات SMC/IOHID، مع قابلية قراءة حساسات حرارة غير مميزة لاحقًا بدون كراش |
| [process_net_monitor.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/telemetry/process_net_monitor.cpp) | عزل `<linux/sock_diag.h>` داخل `#ifdef __linux__`، وتوفير بديل macOS عبر `nettop -P -L 1 -J bytes_in,bytes_out` (أو `libproc`) لحساب استهلاك الشبكة لكل تطبيق بدون root |

---

### المرحلة 3: طبقة النظام وتجربة المستخدم على macOS (`platform/` و `ui/`)
**الملفات المستهدفة:**
- [dbus_service.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/platform/dbus_service.cpp) و [xfce_panel_helper.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/platform/xfce_panel_helper.cpp)
- [fullscreen_detector.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/platform/fullscreen_detector.cpp) و [hotkey_manager.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/platform/hotkey_manager.cpp)
- [autostart.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/ui/autostart.cpp)
- [tray_controller.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/ui/tray_controller.cpp)
- [floating_window.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/ui/floating_window.cpp) و [taskbar_window.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/ui/taskbar_window.cpp)

**التعديلات المطلوبة:**
1. **تجاوز مكونات Linux فقط:** جعل `DbusTelemetryService` و `XfcePanelHelper` stubs نظيفة على macOS، وإخفاء خيارات XFCE من القوائم في macOS.
2. **التشغيل التلقائي ([autostart.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/ui/autostart.cpp)):** إنشاء وحذف ملف `~/Library/LaunchAgents/com.trafficmonitor.app.plist` بدل `.desktop`.
3. **الإشعارات والتراي ([tray_controller.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/ui/tray_controller.cpp)):** استبدال استدعاءات `org.freedesktop.Notifications` بـ `tray_icon_.showMessage(...)` على macOS.
4. **النوافذ العائمة ([floating_window.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/ui/floating_window.cpp), [taskbar_window.cpp](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/src/ui/taskbar_window.cpp)):**
   - إزالة `Qt::X11BypassWindowManagerHint` على macOS.
   - ضبط النافذة العائمة لتبقى فوق النوافذ وعبر جميع المساحات (Spaces) بشكل طبيعي.
5. **اختبارات الوحدة ([linux/tests/](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/tests)):**
   - تعديل `test_telemetry.cpp` و `test_plugins.cpp` و `test_platform.cpp` للعمل بنجاح على كلٍ من Linux و macOS (مثلاً استخدام امتداد الإضافة الديناميكي `.dylib`/`.so` وعدم افتراض وجود `/proc/meminfo` على macOS).

---

### المرحلة 4: تغليف التطبيق كـ `.app` و `.dmg` (`macos/`)
إنشاء مجلد `macos/` يحتوي على:
1. `macos/Info.plist.in`:
   - `CFBundleName = TrafficMonitor`
   - `CFBundleIdentifier = io.github.ahmedsalah3060.trafficmonitor`
   - `CFBundleShortVersionString = @PROJECT_VERSION@`
   - `LSUIElement = true` (تشغيل نظيف في Menu Bar بدون ازدحام الـ Dock)
   - `NSHighResolutionCapable = true` (دعم شاشات Retina)
2. `macos/make_icns.sh`: توليد `TrafficMonitor.icns` تلقائيًا من الأيقونة الموجودة [linux/assets/icons/hicolor/256x256/apps/trafficmonitor.png](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/assets/icons/hicolor/256x256/apps/trafficmonitor.png) باستخدام `sips` و `iconutil` على macOS.
3. `macos/package_dmg.sh`:
   - تجميع ملفات `TrafficMonitor/skins/` و `TrafficMonitor/language/` داخل `TrafficMonitor.app/Contents/Resources/`.
   - نسخ إضافات `.dylib` داخل `TrafficMonitor.app/Contents/PlugIns/trafficmonitor/`.
   - تشغيل `macdeployqt TrafficMonitor.app` لدمج مكتبات Qt6 و `tinyxml2` وإصلاح مسارات `@rpath` / `@executable_path`.
   - فحص `otool -L` للتأكد من عدم وجود أي مسارات معلّقة لـ `/opt/homebrew` أو `/usr/local`.
   - التوقيع الرقمي (`codesign`):
     - **تلقائي (مجاني):** Ad-hoc signing (`codesign --force --deep --sign -`) يعمل فورًا بدون حساب Apple Developer.
     - **اختياري (احترافي):** إذا أضفت أسرار Apple Developer (`MACOS_CERT_P12` وغيرها) في GitHub Secrets، يقوم السكربت تلقائيًا بـ Developer ID Signing + Notarization عبر `xcrun notarytool`.
   - إنشاء صورة قرص `.dmg` مضغوطة عبر `hdiutil create` تحتوي على `TrafficMonitor.app` واختصار `/Applications`، وتوليد ملف `SHA256SUMS-macos-<arch>.txt`.

---

### المرحلة 5: أتمتة البناء والرفع إلى GitHub Release (CI/CD)
إنشاء Workflow جديد [.github/workflows/release-macos-dmg.yml](file:///home/mr_hacker/Downloads/TrafficMonitor/.github/workflows/release-macos-dmg.yml):

```mermaid
flowchart LR
    T["Push Tag v*.*.* / PR / workflow_dispatch"] --> M1["macos-15 (arm64)"]
    T --> M2["macos-15-intel (x86_64)"]
    M1 --> B1["Homebrew Qt6 + CMake + ctest + .app/.dmg + otool check"]
    M2 --> B2["Homebrew Qt6 + CMake + ctest + .app/.dmg + otool check"]
    B1 --> R["Upload to GitHub Release (DMGs + SHA256SUMS-macos.txt)"]
    B2 --> R
```

- **المُشغّلات (Triggers):**
  - `push` على `tags: ['v*.*.*']` (يعمل بالتوازي مع `release-linux-deb.yml`).
  - `pull_request` على تغييرات `linux/**` و `macos/**` للتحقق قبل الدمج.
  - `workflow_dispatch` مع خيار إدخال `release_tag` (مثلاً `v1.86.0`) لرفع ملفات الماك فورًا على الإصدار الحالي بدون الحاجة لإنشاء وسم جديد!
- **الملفات الناتجة في الـ Release:**
  - `TrafficMonitor-1.86.0-macos-arm64.dmg` (Apple Silicon)
  - `TrafficMonitor-1.86.0-macos-x86_64.dmg` (Intel)
  - `SHA256SUMS-macos.txt` (اسم منفصل عن `SHA256SUMS` الخاص باللينكس لمنع الكتابة فوق بعضهما).

---

### المرحلة 6: التحقق والرفع على GitHub
1. **اختبار محلي على Linux:** التأكد أن التعديلات لم تكسر بناء Linux أو اختبارات `ctest` أو حزمة `.deb`.
2. **رفع التغييرات إلى GitHub:** عمل commit منظم و `git push origin master` (أو عبر PR) ومتابعة نجاح GitHub Actions على `ubuntu-22.04` و `ubuntu-24.04-arm` و `macos-15` و `macos-15-intel`.
3. **إضافة ملفات الماك إلى الـ Release ونشره:**
   - إما عبر تشغيل `workflow_dispatch` لربط ملفات `.dmg` بالـ Draft Release الحالي `v1.86.0`، أو إنشاء وسم جديد (`v1.86.1`) لينشر Linux + macOS معًا تلقائيًا.
   - تحديث ملاحظات الإصدار (Release Notes) لتشمل خطوات التثبيت على macOS (بما فيها أمر `xattr -cr` في حالة التوقيع Ad-hoc).

---

## قرارات سريعة قبل البدء في التنفيذ

قبل ما نبدأ نكتب الكود، أكّد لي تفضيلاتك في الـ 3 نقاط دي:
1. **التوقيع الرقمي لـ macOS:** هل لديك شهادة Apple Developer ID، أم نستخدم التوقيع المجاني (Ad-hoc) مع تجهيز الـ Workflow لدعم Developer ID لاحقًا؟ (الموصى به: Ad-hoc + دعم اختياري للـ Secrets).
2. **المعماريات المستهدفة:** بناء النسختين معًا **Apple Silicon (`arm64`) + Intel (`x86_64`)** (الموصى به)، أم Apple Silicon فقط؟
3. **الـ Release المستهدف:** هل نضيف ملفات الماك للـ Draft Release الحالي **`v1.86.0`** مباشرة، أم نرفع إصدار جديد **`v1.86.1`**؟
