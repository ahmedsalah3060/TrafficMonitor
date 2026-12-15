# خطة تجهيز حزمة `.deb` شاملة (Universal) لـ TrafficMonitor — بدون Docker

## الهدف
إنتاج حزمة `trafficmonitor_<version>_amd64.deb` واحدة تشتغل بثبات على كل التوزيعات المبنية على Debian:
- **Ubuntu 22.04 / 24.04**
- **Linux Mint 21 / 22**
- **Debian 12 (Bookworm) / 13 (Trixie)**
- **Kali Rolling**

بدون استخدام Docker نهائياً، وبدون مشاكل `GLIBC` أو `t64` أو تعارض تعريفات الـ GPU/Mesa.

---

## الفكرة الأساسية (بدون Docker)
المشكلة الوحيدة في البناء المباشر على Kali هي إن Kali عنده **GLIBC 2.43**، بينما Ubuntu 22.04 / Debian 12 عندهم **GLIBC 2.35 / 2.36**، ومحاولة تجميع `ld-linux-x86-64.so.2` و `libc.so.6` جوا الـ `.deb` بتعمل crashes مع تعريفات Mesa/GPU و NSS و `libunistring.so.5`.

الحل النظيف بدون Docker:
1. **إزالة تجميع `glibc` و `ld-linux` و `libstdc++` من الحزمة تماماً** — البرنامج يعتمد على `libc` و `Mesa/EGL/GLX` بتوع نظام المستخدم، ويضمّن فقط `Qt6` + `tinyxml2` + المكتبات الفرعية الخاصة به.
2. **البناء على أساس GLIBC 2.35 (`ubuntu-22.04`) بدون Docker** بطريقتين متكاملتين:
   - **في GitHub Actions (الأساسي والأسهل):** تعديل [.github/workflows/release-linux-deb.yml](file:///home/mr_hacker/Downloads/TrafficMonitor/.github/workflows/release-linux-deb.yml) للبناء مباشرة على `ubuntu-22.04` VM (بدون Docker)، فتقدر تطلع الـ Universal `.deb` بضغطة زر (`workflow_dispatch` أو عند عمل release tag).
   - **محلياً على جهازك (بدون Docker):**
     - `dpkg-buildpackage -us -uc -b` المباشر يفضل شغال ويطلع `.deb` نظيف يشتغل على جهازك (Kali).
     - (اختياري) لو حبيت تبني نسخة الـ GLIBC 2.35 محلياً بدون Docker، نعمل سكربت خفيف يستخدم `mmdebstrap` + `bwrap` (`bwrap` متثبت عندك بالفعل في `/usr/bin/bwrap`) داخل مجلد rootfs عادي بدون أي daemon أو Docker.

---

## خطوات التنفيذ

### 1. تنظيف [bundle_offline_deps.sh](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/scripts/bundle_offline_deps.sh)
- حذف قسم نسخ `ld-linux-x86-64.so.2` و `libc.so.6` و `libm`/`libstdc++`/`libgcc_s` من `usr/lib/trafficmonitor/runtime`.
- تحديث قائمة `is_system_lib` بدقة بحيث:
  - المكتبات الأساسية وتعريفات النظام (`libc`, `libstdc++`, `libGL*`, `libEGL`, `libX11`, `libxcb`, `libdbus-1`, `libfontconfig`, `libfreetype`, `libglib-2.0`, `libz`, `libexpat`) تيجي من النظام.
  - لا نترك أي مكتبة بنسخة SONAME خاصة بـ Kali فقط (مثل `libunistring.so.5`) غير مدمجة أو غير متوفرة على Debian 12 / Ubuntu 22.04.
- ضبط `RUNPATH` (باستخدام `patchelf` إن وُجد، أو بـ `CMAKE_INSTALL_RPATH` + wrapper خفيف بدون `ld-linux`):
  - إزالة `RUNPATH /usr/lib/x86_64-linux-gnu/libproxy` الثابت من `libproxy.so.1` و `libpxbackend-1.0.so` (يحل أخطاء `lintian`).
  - جعل الـ launcher لا يمرّر `LD_LIBRARY_PATH` للعمليات الفرعية أو الاعتماد على `RUNPATH=$ORIGIN/../lib` مع `qt.conf`.

### 2. تحديث [debian/control](file:///home/mr_hacker/Downloads/TrafficMonitor/debian/control)
- ضبط `Depends` لتغطي كل مكتبات النظام غير المدمجة مع دعم انتقال **`t64`** (يعمل على Ubuntu 22.04/Debian 12 و Ubuntu 24.04/Debian 13/Kali معاً):
  - `libc6 (>= 2.35)` (أو `${shlibs:Depends}` محسوب فقط لمكتبات النظام)
  - `libstdc++6`, `libgcc-s1`
  - `libx11-6`, `libxcb1`
  - `libegl1`, `libglx0`, `libopengl0`
  - `libfontconfig1`, `libfreetype6`
  - `libdbus-1-3`
  - `libglib2.0-0t64 | libglib2.0-0`
  - `libssl3t64 | libssl3`
  - `zlib1g`, `libexpat1`

### 3. تحديث [debian/rules](file:///home/mr_hacker/Downloads/TrafficMonitor/debian/rules) و `lintian-overrides`
- إضافة `override_dh_makeshlibs:` لمنع تسجيل الـ 74 مكتبة الخاصة داخل `DEBIAN/shlibs` وحذف تحذير `ldconfig` trigger.
- إزالة `chmod 0755 .../runtime/ld-linux-x86-64.so.2`.
- إضافة `debian/trafficmonitor.lintian-overrides` للاستثناءات المقصودة فقط (مثل `embedded-library` الخاصة بالـ offline bundle)، بحيث ينجح `lintian --fail-on error` فعلياً بدون أخطاء.

### 4. تحديث [.github/workflows/release-linux-deb.yml](file:///home/mr_hacker/Downloads/TrafficMonitor/.github/workflows/release-linux-deb.yml)
- تغيير runner البناء لـ `ubuntu-22.04` (GLIBC 2.35) لـ `amd64` (و `ubuntu-22.04-arm` أو `ubuntu-24.04-arm` لـ `arm64`) — بدون Docker تماماً.
- تصحيح أمر `checksec` ليفحص الـ ELF الفعلي (`/usr/lib/trafficmonitor/bin/trafficmonitor`) بدل الـ shell wrapper.
- إضافة خطوة اختبار تثبيت وتشغيل على `ubuntu-24.04` (عشان نثبت إن حزمة `ubuntu-22.04` بتتثبت وتشتغل على التوزيعات الأحدث في الـ CI).

### 5. التحقق والاختبار (Verification Plan)
1. بناء الحزمة محلياً (`dpkg-buildpackage -us -uc -b`) بدون Docker.
2. فحص:
   - `dpkg-deb --info` و `dpkg-deb --contents` (التأكد من `Depends` وغياب `DEBIAN/shlibs` و `triggers`).
   - `lintian --fail-on error` (0 errors).
   - `ldd` على الـ binary وكل الـ Qt6 plugins (0 `not found`).
   - تشغيل smoke test بـ `QT_QPA_PLATFORM=offscreen` / `xvfb-run`.
3. التأكد من صحة ملف GitHub Actions (YAML) وجاهزيته لإخراج النسخة الـ Universal (GLIBC 2.35) مباشرة من GitHub بدون Docker.
