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
BUNDLE_RUNTIME="${BUNDLE_ROOT}/runtime"
BUNDLE_QT_PLUGINS="${BUNDLE_ROOT}/qt6/plugins"
REAL_BIN="${BUNDLE_BIN}/trafficmonitor"
LAUNCHER="${STAGE_DIR}/usr/bin/trafficmonitor"

if [[ ! -f "${LAUNCHER}" ]]; then
    echo "ERROR: Expected binary at ${LAUNCHER}" >&2
    exit 1
fi

mkdir -p "${BUNDLE_BIN}" "${BUNDLE_LIB}" "${BUNDLE_RUNTIME}" "${BUNDLE_QT_PLUGINS}"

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
for p in libqxcb.so libqwayland.so libqoffscreen.so libqminimal.so; do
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

# Write qt.conf next to the real binary so Qt always resolves bundled plugins.
cat > "${BUNDLE_BIN}/qt.conf" <<'EOF'
[Paths]
Plugins = ../qt6/plugins
EOF

# Universal base/driver libraries that MUST come from the target host OS.
is_system_lib() {
    local soname="$1"
    case "${soname}" in
        linux-vdso.so.*|ld-linux-*.so.*) return 0 ;;
        libc.so.*|libm.so.*|libdl.so.*|librt.so.*|libpthread.so.*|libresolv.so.*|libnsl.so.*|libutil.so.*) return 0 ;;
        libgcc_s.so.*|libstdc++.so.*) return 0 ;;
        libGL.so.*|libGLX.so.*|libGLdispatch.so.*|libEGL.so.*|libOpenGL.so.*|libdrm.so.*|libgbm.so.*|libvulkan.so.*) return 0 ;;
        libX11.so.*|libX11-xcb.so.*|libxcb.so.*|libXext.so.*|libXau.so.*|libXdmcp.so.*) return 0 ;;
        libfontconfig.so.*|libfreetype.so.*|libdbus-1.so.*) return 0 ;;
        libglib-2.0.so.*|libgobject-2.0.so.*|libgio-2.0.so.*|libgmodule-2.0.so.*) return 0 ;;
        libz.so.*|libexpat.so.*|libuuid.so.*|libsystemd.so.*|libselinux.so.*|libmount.so.*|libblkid.so.*) return 0 ;;
        libffi.so.*|libpcre2-8.so.*|libgmp.so.*|libgpg-error.so.*|libgcrypt.so.*|liblzma.so.*|libbz2.so.*|libcap.so.*) return 0 ;;
        libssl.so.*|libcrypto.so.*|libgnutls.so.*|libp11-kit.so.*|libtasn1.so.*|libhogweed.so.*|libnettle.so.*) return 0 ;;
        libidn2.so.*|libunistring.so.*|libcom_err.so.*|libkeyutils.so.*|libkrb5*.so.*|libk5crypto.so.*|libgssapi_krb5.so.*) return 0 ;;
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

# Bundle matching glibc + dynamic loader + C++ runtime so binaries built on
# newer rolling distros (e.g. Kali glibc 2.43) run cleanly on older LTS distros
# (e.g. Ubuntu 24.04 / Linux Mint 22 glibc 2.39) without GLIBC version errors.
LOADER_SRC="$(readlink -f /lib64/ld-linux-x86-64.so.2 || readlink -f /lib/x86_64-linux-gnu/ld-linux-x86-64.so.2)"
cp -L "${LOADER_SRC}" "${BUNDLE_RUNTIME}/ld-linux-x86-64.so.2"
chmod 0755 "${BUNDLE_RUNTIME}/ld-linux-x86-64.so.2"

for rt_lib in \
    libc.so.6 \
    libm.so.6 \
    libmvec.so.1 \
    libdl.so.2 \
    librt.so.1 \
    libpthread.so.0 \
    libresolv.so.2 \
    libstdc++.so.6 \
    libgcc_s.so.1; do
    for search_dir in /usr/lib/x86_64-linux-gnu /lib/x86_64-linux-gnu /usr/lib64 /lib64; do
        if [[ -f "${search_dir}/${rt_lib}" ]]; then
            cp -L "${search_dir}/${rt_lib}" "${BUNDLE_RUNTIME}/${rt_lib}"
            chmod 0644 "${BUNDLE_RUNTIME}/${rt_lib}"
            break
        fi
    done
done

# Create wrapper script at /usr/bin/trafficmonitor using the bundled loader.
# Using --library-path avoids exporting LD_LIBRARY_PATH into child processes.
cat > "${LAUNCHER}" <<'EOF'
#!/bin/sh
set -eu
BASE="/usr/lib/trafficmonitor"
export QT_PLUGIN_PATH="${BASE}/qt6/plugins"
export QT_QPA_PLATFORM_PLUGIN_PATH="${BASE}/qt6/plugins/platforms"
exec "${BASE}/runtime/ld-linux-x86-64.so.2" \
    --library-path "${BASE}/lib:${BASE}/runtime" \
    "${BASE}/bin/trafficmonitor" "$@"
EOF
chmod 0755 "${LAUNCHER}"

BUNDLED_COUNT=$(find "${BUNDLE_LIB}" -maxdepth 1 -type f | wc -l)
BUNDLE_SIZE=$(du -sh "${BUNDLE_ROOT}" | awk '{print $1}')
echo "Bundled ${BUNDLED_COUNT} shared libraries into ${BUNDLE_LIB} (total bundle: ${BUNDLE_SIZE})"
