#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"

DEFAULT_SOURCE_PNG="linux/assets/icons/hicolor/256x256/apps/trafficmonitor.png"
SOURCE_PNG="${1:-${DEFAULT_SOURCE_PNG}}"
OUTPUT_ICNS="${2:-TrafficMonitor.icns}"

if [[ ! -f "${SOURCE_PNG}" && -f "${REPO_ROOT}/${SOURCE_PNG}" ]]; then
    SOURCE_PNG="${REPO_ROOT}/${SOURCE_PNG}"
fi

if [[ ! -f "${SOURCE_PNG}" ]]; then
    echo "Error: source PNG not found: ${SOURCE_PNG}" >&2
    exit 1
fi

for tool in sips iconutil; do
    if ! command -v "${tool}" >/dev/null 2>&1; then
        echo "Error: required macOS tool not found in PATH: ${tool}" >&2
        exit 1
    fi
done

TMP_DIR="$(mktemp -d)"
cleanup() {
    rm -rf "${TMP_DIR}"
}
trap cleanup EXIT

ICONSET_DIR="${TMP_DIR}/TrafficMonitor.iconset"
mkdir -p "${ICONSET_DIR}"

generate_icon() {
    local size="$1"
    local filename="$2"
    sips -s format png -z "${size}" "${size}" "${SOURCE_PNG}" --out "${ICONSET_DIR}/${filename}" >/dev/null
}

generate_icon 16   "icon_16x16.png"
generate_icon 32   "icon_16x16@2x.png"
generate_icon 32   "icon_32x32.png"
generate_icon 64   "icon_32x32@2x.png"
generate_icon 128  "icon_128x128.png"
generate_icon 256  "icon_128x128@2x.png"
generate_icon 256  "icon_256x256.png"
generate_icon 512  "icon_256x256@2x.png"
generate_icon 512  "icon_512x512.png"
generate_icon 1024 "icon_512x512@2x.png"

mkdir -p "$(dirname "${OUTPUT_ICNS}")"
iconutil -c icns "${ICONSET_DIR}" -o "${OUTPUT_ICNS}"

echo "Generated ${OUTPUT_ICNS} from ${SOURCE_PNG}"
