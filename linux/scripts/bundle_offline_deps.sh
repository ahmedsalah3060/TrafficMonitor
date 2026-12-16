#!/usr/bin/env bash
set -euo pipefail

if [[ $# -ne 1 ]]; then
    echo "Usage: $0 <deb-stage-dir>" >&2
    exit 1
fi

STAGE_DIR="$(realpath "$1")"
BUNDLE_ROOT="${STAGE_DIR}/usr/lib/trafficmonitor"
BUNDLE_BIN="${BUNDLE_ROOT}/bin"
BUNDLE_LIB="${BUNDLE_ROOT}/lib"
BUNDLE_QT_PLUGINS="${BUNDLE_ROOT}/qt6/plugins"
REAL_BIN="${BUNDLE_BIN}/trafficmonitor"
LAUNCHER="${STAGE_DIR}/usr/bin/trafficmonitor"

if [[ ! -f "${LAUNCHER}" ]]; then
    echo "ERROR: Expected binary at ${LAUNCHER}" >&2
    exit 1
fi

mkdir -p "${BUNDLE_BIN}" "${BUNDLE_LIB}" "${BUNDLE_QT_PLUGINS}"

# Move the real ELF binary into the private bundle directory.
mv "${LAUNCHER}" "${REAL_BIN}"
chmod 0755 "${REAL_BIN}"

# Locate host Qt6 plugins directory.
QT6_PLUGIN_SRC=""
for candidate in \
    /usr/lib/x86_64-linux-gnu/qt6/plugins \
    /usr/lib/aarch64-linux-gnu/qt6/plugins \
    /usr/lib/qt6/plugins; do
    if [[ -d "${candidate}" ]]; then
        QT6_PLUGIN_SRC="${candidate}"
        break
    fi
done

if [[ -z "${QT6_PLUGIN_SRC}" ]]; then
    echo "ERROR: Could not locate host qt6 plugins directory" >&2
    exit 1
fi

# Copy essential Qt6 plugins for X11, Wayland, images, icons, TLS, and input.
mkdir -p "${BUNDLE_QT_PLUGINS}/platforms"
for p in libqxcb.so libqwayland.so libqwayland-generic.so libqwayland-egl.so libqoffscreen.so libqminimal.so; do
    if [[ -f "${QT6_PLUGIN_SRC}/platforms/${p}" ]]; then
        cp -L "${QT6_PLUGIN_SRC}/platforms/${p}" "${BUNDLE_QT_PLUGINS}/platforms/"
    fi
done

for subdir in \
    xcbglintegrations \
    imageformats \
    iconengines \
    tls \
    platforminputcontexts \
    wayland-decoration-client \
    wayland-graphics-integration-client \
    wayland-shell-integration; do
    if [[ -d "${QT6_PLUGIN_SRC}/${subdir}" ]]; then
        mkdir -p "${BUNDLE_QT_PLUGINS}/${subdir}"
        cp -L "${QT6_PLUGIN_SRC}/${subdir}"/*.so "${BUNDLE_QT_PLUGINS}/${subdir}/" 2>/dev/null || true
    fi
done

# Write qt.conf next to the real binary so Qt always resolves bundled plugins
# without needing QT_PLUGIN_PATH in the environment.
cat > "${BUNDLE_BIN}/qt.conf" <<'EOF'
[Paths]
Plugins = ../qt6/plugins
EOF

# Universal base/driver libraries that MUST come from the target host OS.
# Never bundle glibc, ld-linux, libstdc++, or GPU/X11/system-bus libraries.
# Every library excluded here MUST have a stable SONAME across Ubuntu 22.04/24.04,
# Linux Mint 21/22, Debian 12/13, and Kali, and be covered by debian/control Depends.
is_system_lib() {
    local soname="$1"
    case "${soname}" in
        linux-vdso.so.*|ld-linux-*.so.*) return 0 ;;
        libc.so.*|libm.so.*|libmvec.so.*|libdl.so.*|librt.so.*|libpthread.so.*|libresolv.so.*|libnsl.so.*|libutil.so.*) return 0 ;;
        libgcc_s.so.*|libstdc++.so.*) return 0 ;;
        libGL.so.*|libGLX.so.*|libGLdispatch.so.*|libEGL.so.*|libOpenGL.so.*|libdrm.so.*|libgbm.so.*|libvulkan.so.*) return 0 ;;
        libX11.so.*|libX11-xcb.so.*|libxcb.so.*|libXext.so.*|libXau.so.*|libXdmcp.so.*) return 0 ;;
        libfontconfig.so.*|libfreetype.so.*|libdbus-1.so.*) return 0 ;;
        libglib-2.0.so.*|libgobject-2.0.so.*|libgio-2.0.so.*|libgmodule-2.0.so.*) return 0 ;;
        libz.so.*|libexpat.so.*|libuuid.so.*|libffi.so.*) return 0 ;;
        libssl.so.*|libcrypto.so.*) return 0 ;;
        *) return 1 ;;
    esac
}

# Collect all ELF files whose dependencies need bundling.
declare -A VISITED=()
QUEUE=("${REAL_BIN}")

while IFS= read -r -d '' so_file; do
    QUEUE+=("${so_file}")
done < <(find "${BUNDLE_QT_PLUGINS}" "${STAGE_DIR}/usr/lib" -maxdepth 4 -type f -name '*.so*' -print0 2>/dev/null)

idx=0
while (( idx < ${#QUEUE[@]} )); do
    target="${QUEUE[$idx]}"
    (( idx += 1 ))

    while IFS= read -r line; do
        # Parse lines like: "\tlibQt6Core.so.6 => /usr/lib/x86_64-linux-gnu/libQt6Core.so.6 (0x...)"
        if [[ "${line}" =~ ^[[:space:]]*([^[:space:]]+)[[:space:]]*=\>[[:space:]]*([^[:space:]]+) ]]; then
            soname="${BASH_REMATCH[1]}"
            resolved="${BASH_REMATCH[2]}"
            if [[ "${resolved}" == "not" || ! -f "${resolved}" ]]; then
                continue
            fi
            if is_system_lib "${soname}"; then
                continue
            fi
            if [[ -n "${VISITED[$soname]:-}" ]]; then
                continue
            fi
            VISITED["$soname"]=1
            dest="${BUNDLE_LIB}/${soname}"
            if [[ ! -f "${dest}" ]]; then
                cp -L "${resolved}" "${dest}"
                chmod 0644 "${dest}"
                QUEUE+=("${dest}")
            fi
        fi
    done < <(ldd "${target}" 2>/dev/null || true)
done

# Remove any foreign RUNPATH/RPATH on bundled shared libraries and Qt plugins
# (for example libproxy's /usr/lib/x86_64-linux-gnu/libproxy or Qt6 plugins'
# $ORIGIN/../../../). Leaving a foreign DT_RUNPATH causes ld.so to ignore the
# executable's DT_RPATH=$ORIGIN/../lib and resolve transitive dependencies
# (like libQt6XcbQpa.so.6) from incompatible host Qt paths instead of our
# private bundle.
strip_bundled_rpaths() {
    if command -v patchelf >/dev/null 2>&1; then
        while IFS= read -r -d '' lib_file; do
            if patchelf --print-rpath "${lib_file}" 2>/dev/null | grep -q '.'; then
                patchelf --remove-rpath "${lib_file}"
            fi
        done < <(find "${BUNDLE_ROOT}" -type f -name '*.so*' -print0 2>/dev/null)
    elif command -v python3 >/dev/null 2>&1; then
        python3 - "${BUNDLE_ROOT}" <<'PYEOF'
import os, struct, sys

DT_NULL = 0
DT_RPATH = 15
DT_RUNPATH = 29
PT_DYNAMIC = 2

def strip_rpath_elf64(path):
    with open(path, "r+b") as f:
        hdr = f.read(64)
        if len(hdr) < 64 or hdr[:4] != b"\x7fELF" or hdr[4] != 2 or hdr[5] != 1:
            return
        e_phoff, e_phentsize, e_phnum = struct.unpack_from("<Q14xHH", hdr, 32)
        if e_phoff == 0 or e_phnum == 0 or e_phentsize < 56:
            return
        dyn_off = dyn_sz = 0
        for i in range(e_phnum):
            f.seek(e_phoff + i * e_phentsize)
            ph = f.read(56)
            p_type, _p_flags, p_offset, _p_vaddr, _p_paddr, p_filesz = struct.unpack("<IIQQQQ", ph[:40])
            if p_type == PT_DYNAMIC:
                dyn_off, dyn_sz = p_offset, p_filesz
                break
        if dyn_sz < 16:
            return
        f.seek(dyn_off)
        raw = f.read(dyn_sz)
        entries = []
        removed = False
        for off in range(0, len(raw) - 15, 16):
            tag, val = struct.unpack_from("<qQ", raw, off)
            if tag == DT_NULL:
                break
            if tag in (DT_RPATH, DT_RUNPATH):
                removed = True
                continue
            entries.append((tag, val))
        if not removed:
            return
        out = bytearray()
        for tag, val in entries:
            out += struct.pack("<qQ", tag, val)
        out += b"\x00" * (len(raw) - len(out))
        f.seek(dyn_off)
        f.write(out)

for root, _dirs, files in os.walk(sys.argv[1]):
    for fn in files:
        if ".so" in fn:
            p = os.path.join(root, fn)
            if os.path.isfile(p) and not os.path.islink(p):
                strip_rpath_elf64(p)
PYEOF
    fi
}

strip_bundled_rpaths

# Verify no bundled shared library or Qt plugin still has an RPATH/RUNPATH.
if command -v readelf >/dev/null 2>&1; then
    while IFS= read -r -d '' lib_file; do
        if readelf -d "${lib_file}" 2>/dev/null | grep -qE '\((RPATH|RUNPATH)\)'; then
            echo "ERROR: Foreign RPATH/RUNPATH remains on bundled file: ${lib_file}" >&2
            exit 1
        fi
    done < <(find "${BUNDLE_ROOT}" -type f -name '*.so*' -print0 2>/dev/null)
fi

# Ensure the real binary has literal DT_RPATH='$ORIGIN/../lib' (single '$', not '$$ORIGIN').
if command -v patchelf >/dev/null 2>&1; then
    patchelf --force-rpath --set-rpath '$ORIGIN/../lib' "${REAL_BIN}"
fi

# Expose /usr/bin/trafficmonitor as a relative symlink to the real binary.
# The binary has DT_RPATH=$ORIGIN/../lib and qt.conf next to it, so it resolves
# bundled libraries and Qt plugins cleanly without polluting LD_LIBRARY_PATH
# or QT_PLUGIN_PATH in child processes, and uses the host OS's native glibc/Mesa.
ln -s ../lib/trafficmonitor/bin/trafficmonitor "${LAUNCHER}"

BUNDLED_COUNT=$(find "${BUNDLE_LIB}" -maxdepth 1 -type f | wc -l)
BUNDLE_SIZE=$(du -sh "${BUNDLE_ROOT}" | awk '{print $1}')

# Detect the highest GLIBC symbol version required by the binary or any bundled library.
MAX_GLIBC="2.35"
if command -v objdump >/dev/null 2>&1; then
    DETECTED_GLIBC=$(
        find "${BUNDLE_ROOT}" "${STAGE_DIR}/usr/lib" -type f \( -path "${REAL_BIN}" -o -name '*.so*' \) -print0 2>/dev/null \
        | xargs -0 -r objdump -T 2>/dev/null \
        | grep -oE 'GLIBC_[0-9]+(\.[0-9]+)+' \
        | sed 's/^GLIBC_//' \
        | sort -Vu \
        | tail -n 1 || true
    )
    if [[ -n "${DETECTED_GLIBC}" ]]; then
        MAX_GLIBC=$(printf '%s\n%s\n' "2.35" "${DETECTED_GLIBC}" | sort -V | tail -n 1)
    fi
fi

# Record the actual minimum libc6 version in debian/trafficmonitor.substvars so the
# resulting .deb never advertises libc6 (>= 2.35) when built on a newer GLIBC host.
SUBSTVARS_FILE="$(dirname "${STAGE_DIR}")/trafficmonitor.substvars"
if [[ -d "$(dirname "${SUBSTVARS_FILE}")" ]]; then
    touch "${SUBSTVARS_FILE}"
    grep -v '^tm:LibcDep=' "${SUBSTVARS_FILE}" > "${SUBSTVARS_FILE}.tmp" || true
    echo "tm:LibcDep=libc6 (>= ${MAX_GLIBC})" >> "${SUBSTVARS_FILE}.tmp"
    mv "${SUBSTVARS_FILE}.tmp" "${SUBSTVARS_FILE}"
fi

echo "Bundled ${BUNDLED_COUNT} shared libraries into ${BUNDLE_LIB} (total bundle: ${BUNDLE_SIZE}, min GLIBC: ${MAX_GLIBC})"
if [[ "${MAX_GLIBC}" != "2.35" ]]; then
    echo "WARNING: This .deb requires GLIBC >= ${MAX_GLIBC} (inherited from this build host)." >&2
    echo "WARNING: It will NOT run on Linux Mint 21/22, Ubuntu 22.04/24.04, or Debian 12/13." >&2
    echo "WARNING: Use linux/scripts/build_universal_deb.sh (Ubuntu 22.04) or GitHub Actions for a universal GLIBC 2.35 .deb." >&2
fi
