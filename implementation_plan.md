# خطة تجهيز حزمة `.deb` شاملة (Universal) لـ TrafficMonitor

## الهدف
إنتاج حزمة `trafficmonitor_<version>_amd64.deb` واحدة تشتغل بثبات على كل التوزيعات المبنية على Debian:
- **Ubuntu 22.04 / 24.04**
- **Linux Mint 21 / 22**
- **Debian 12 (Bookworm) / 13 (Trixie)**
- **Kali Rolling**

بدون مشاكل `GLIBC` أو `t64` أو نقص مكتبات `Qt6` / `tinyxml2` أو تعارض مع تعريفات الـ GPU/Mesa.

---

## الفكرة الأساسية (Architecture)
بدل البناء على Kali (GLIBC 2.43) ومحاولة تجميع `libc.so.6` + `ld-linux-x86-64.so.2` جوا الحزمة (اللي بيعمل تعارض مع Mesa و NSS و `libunistring.so.5` على التوزيعات الأقدم):
1. **نبني الحزمة جوا بيئة أساسية قديمة (`ubuntu:22.04` — GLIBC 2.35):**
   - لأن `glibc` متوافقة لقدّام 100%، أي binary متبني على GLIBC 2.35 يشتغل طبيعي على 2.35 (Ubuntu 22.04 / Mint 21)، و 2.36 (Debian 12)، و 2.39 (Ubuntu 24.04 / Mint 22)، و 2.41–2.43 (Debian 13 / Kali).
2. **نشيل تجميع `glibc` و `ld-linux` و `libstdc++` تماماً:**
   - البرنامج يستخدم `ld-linux` و `libc` و `Mesa/EGL/GLX` بتوع نظام المستخدم مباشرة (مفيش crashes مع تعريفات كارت الشاشة أو DNS/NSS).
3. **نضمّن Qt6 + tinyxml2 + المكتبات الفرعية الخاصة فقط** في `/usr/lib/trafficmonitor/lib` و `/usr/lib/trafficmonitor/qt6/plugins`، ونربطها بـ `RUNPATH` (`$ORIGIN/../lib`) بدل `LD_LIBRARY_PATH` أو `ld-linux` wrapper.

---

## خطوات التنفيذ

### 1. تحديث [bundle_offline_deps.sh](file:///home/mr_hacker/Downloads/TrafficMonitor/linux/scripts/bundle_offline_deps.sh)
- حذف قسم نسخ `ld-linux-x86-64.so.2` و `libc.so.6` و `libm`/`libstdc++`/`libgcc_s` من `usr/lib/trafficmonitor/runtime`.
- مراجعة قائمة `is_system_lib` بحيث:
  - المكتبات الأساسية وتعريفات النظام (`libc`, `libstdc++`, `libGL*`, `libEGL`, `libX11`, `libxcb`, `libdbus-1`, `libfontconfig`, `libfreetype`, `libglib-2.0`, `libz`, `libexpat`) تيجي من النظام.
  - مكتبات زي `libunistring` أو `libcurl`/`libproxy` ما تسيبش اعتماد على SONAME غير موجود في Debian 12 / Ubuntu 22.04.
- استخدام `patchelf` لضبط `RUNPATH`:
  - `$ORIGIN/../lib` على `/usr/lib/trafficmonitor/bin/trafficmonitor`
  - `$ORIGIN` على المكتبات داخل `/usr/lib/trafficmonitor/lib/*.so*` (وإزالة أي `RUNPATH` ثابت زي `/usr/lib/x86_64-linux-gnu/libproxy`)
  - `$ORIGIN/../../../lib` على `/usr/lib/trafficmonitor/qt6/plugins/*/*.so`
- جعل `/usr/bin/trafficmonitor` إما symlink لـ `../lib/trafficmonitor/bin/trafficmonitor` (مع `qt.conf` بجانب الـ binary) أو wrapper خفيف لا يلمس `ld-linux` ولا يلوّث `LD_LIBRARY_PATH` للعمليات الفرعية.

### 2. تحديث [debian/control](file:///home/mr_hacker/Downloads/TrafficMonitor/debian/control)
- إضافة `patchelf` في `Build-Depends`.
- ضبط `Depends` لتشمل المكتبات الفعلية اللي بتيجي من النظام، مع دعم انتقال **`t64`** (Ubuntu 24.04 / Debian 13 / Kali) والأسماء القديمة (Ubuntu 22.04 / Debian 12) في نفس الوقت، مثال:
  - `libc6 (>= 2.35)`
  - `libstdc++6`, `libgcc-s1`
  - `libx11-6`, `libxcb1`
  - `libegl1`, `libglx0`, `libopengl0`
  - `libfontconfig1`, `libfreetype6`
  - `libdbus-1-3`
  - `libglib2.0-0t64 | libglib2.0-0`
  - `libssl3t64 | libssl3`
  - `zlib1g`, `libexpat1`

### 3. تحديث [debian/rules](file:///home/mr_hacker/Downloads/TrafficMonitor/debian/rules) وإضافة `lintian-overrides`
- إضافة `override_dh_makeshlibs:` لمنع تسجيل الـ 74 مكتبة الخاصة في `DEBIAN/shlibs` وإزالة تحذير `ldconfig` trigger غير الضروري.
- حذف `chmod 0755 .../runtime/ld-linux-x86-64.so.2` (لم يعد موجوداً).
- إضافة ملف `debian/trafficmonitor.lintian-overrides` موثّق فقط للاستثناءات المقصودة للـ self-contained bundle (مثل `embedded-library`)، مع إبقاء فحص `lintian --fail-on error` فعّال للأخطاء الحقيقية.

### 4. إضافة سكربت بناء محلي عبر Docker + تحديث GitHub Actions
- إنشاء سكربت `linux/scripts/build_universal_deb.sh` يبني الـ `.deb` داخل container `ubuntu:22.04` ويخرج الملف النهائي في `dist/trafficmonitor_<version>_amd64.deb` (مع خيار تشغيل سريع بمجرد تشغيل `docker`).
- تحديث [.github/workflows/release-linux-deb.yml](file:///home/mr_hacker/Downloads/TrafficMonitor/.github/workflows/release-linux-deb.yml):
  - تشغيل البناء داخل container `ubuntu:22.04` (لـ `amd64` و `arm64`).
  - التأكد من أن `checksec` يفحص الـ ELF الحقيقي (`/usr/lib/trafficmonitor/bin/trafficmonitor`).
  - التأكد من نجاح `lintian --fail-on error`.

### 5. التحقق والاختبار (Verification Plan)
بعد البناء، نتحقق من الـ `.deb` الناتج بـ:
1. `dpkg-deb --info` و `dpkg-deb --contents` و `lintian --fail-on error` (0 errors).
2. فحص أقصى نسخة مطلوبة من `GLIBC` و `GLIBCXX` (`<= GLIBC_2.35`).
3. **اختبار تثبيت وتشغيل فعلي (`apt-get install` + `ldd` + `xvfb-run` + `apt-get purge`) داخل containers نظيفة لكل من:**
   - `ubuntu:22.04` (يمثل Ubuntu 22.04 + Mint 21)
   - `debian:12` (Bookworm)
   - `ubuntu:24.04` (يمثل Ubuntu 24.04 + Mint 22)
   - النظام المحلي (Kali Rolling)

---

## ملاحظة قبل البدء
- `docker` متثبت عندك في `/usr/bin/docker` لكن الـ daemon مش شغال حالياً (أو محتاج `sudo` / تشغيل الخدمة `sudo systemctl start docker`).
- لما توافق على الخطة، هنعدّل الملفات الأول، وبعدها نقدر نبني الـ `.deb` ونختبره عبر Docker (أو نجهزلك الأمر تشغله بصلاحية Docker لو محتاج).
