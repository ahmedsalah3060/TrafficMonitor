#!/usr/bin/env bash
set -euo pipefail

# Build a universal GLIBC 2.35 amd64 .deb inside an Ubuntu 22.04 container so it
# runs on Linux Mint 21/22, Ubuntu 22.04/24.04, Debian 12/13, and Kali Rolling.

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
OUT_DIR="${REPO_ROOT}/dist"
IMAGE="${TM_BUILD_IMAGE:-ubuntu:22.04}"
HOST_UID="${SUDO_UID:-$(id -u)}"
HOST_GID="${SUDO_GID:-$(id -g)}"

ENGINE=()
if [[ -n "${CONTAINER_ENGINE:-}" ]]; then
    ENGINE=("${CONTAINER_ENGINE}")
elif command -v docker >/dev/null 2>&1 && docker info >/dev/null 2>&1; then
    ENGINE=(docker)
elif command -v podman >/dev/null 2>&1 && podman info >/dev/null 2>&1; then
    ENGINE=(podman)
elif command -v docker >/dev/null 2>&1; then
    ENGINE=(sudo docker)
else
    echo "ERROR: Neither docker nor podman is available." >&2
    echo "Alternatively, build the universal GLIBC 2.35 .deb via GitHub Actions (.github/workflows/release-linux-deb.yml)." >&2
    exit 1
fi

mkdir -p "${OUT_DIR}"

echo "Building universal GLIBC 2.35 .deb using ${ENGINE[*]} (${IMAGE})..."

"${ENGINE[@]}" run --rm \
    -v "${REPO_ROOT}:/src:ro" \
    -v "${OUT_DIR}:/out" \
    -e DEBIAN_FRONTEND=noninteractive \
    -e HOST_UID="${HOST_UID}" \
    -e HOST_GID="${HOST_GID}" \
    "${IMAGE}" \
    bash -euo pipefail -c '
        apt-get update
        apt-get install -y --no-install-recommends \
            ca-certificates \
            build-essential \
            cmake \
            pkg-config \
            debhelper \
            dpkg-dev \
            patchelf \
            qt6-base-dev \
            libgl-dev \
            libx11-dev \
            libtinyxml2-dev \
            rsync
        for opt_pkg in qt6-wayland libqt6svg6; do
            apt-get install -y --no-install-recommends "$opt_pkg" || true
        done

        mkdir -p /tmp/build/repo
        rsync -a \
            --exclude=".git" \
            --exclude="dist" \
            --exclude="obj-*" \
            --exclude="linux/build*" \
            --exclude="debian/trafficmonitor" \
            --exclude="debian/.debhelper" \
            --exclude="debian/files" \
            --exclude="debian/*.substvars" \
            --exclude="debian/*.debhelper.log" \
            /src/ /tmp/build/repo/

        cd /tmp/build/repo
        dpkg-buildpackage -us -uc -b

        DEB_FILE=$(ls /tmp/build/trafficmonitor_*_amd64.deb)
        echo "Built: ${DEB_FILE}"
        dpkg-deb -I "${DEB_FILE}" | grep -E "Package:|Version:|Architecture:|Depends:"

        # Verify GLIBC ceiling <= 2.35 across the entire built package
        mkdir -p /tmp/verify
        dpkg-deb -x "${DEB_FILE}" /tmp/verify
        MAX_GLIBC=$(
            find /tmp/verify/usr/lib/trafficmonitor -type f \( -name trafficmonitor -o -name "*.so*" \) -print0 \
            | xargs -0 -r objdump -T 2>/dev/null \
            | grep -oE "GLIBC_[0-9]+(\.[0-9]+)+" \
            | sed "s/^GLIBC_//" \
            | sort -Vu \
            | tail -n 1 || true
        )
        echo "Verified max GLIBC required: ${MAX_GLIBC:-none}"
        if [[ -n "${MAX_GLIBC}" ]] && [[ "$(printf "%s\n%s\n" "2.35" "${MAX_GLIBC}" | sort -V | tail -n 1)" != "2.35" ]]; then
            echo "ERROR: Package requires GLIBC_${MAX_GLIBC} (> 2.35)!" >&2
            exit 1
        fi

        cp -f "${DEB_FILE}" /out/
        (cd /out && sha256sum "$(basename "${DEB_FILE}")" > SHA256SUMS-amd64.txt)
        chown "${HOST_UID}:${HOST_GID}" "/out/$(basename "${DEB_FILE}")" /out/SHA256SUMS-amd64.txt
    '

echo ""
echo "Universal GLIBC 2.35 package is ready in: ${OUT_DIR}"
ls -lh "${OUT_DIR}"/trafficmonitor_*_amd64.deb
