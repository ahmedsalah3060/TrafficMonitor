#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"

APP_PATH="${APP_PATH:-}"
PLUGINS_DIR="${PLUGINS_DIR:-}"
ASSETS_DIR="${ASSETS_DIR:-${REPO_ROOT}/TrafficMonitor}"
VERSION="${VERSION:-}"
ARCH="${ARCH:-$(uname -m)}"
OUTPUT_DIR="${OUTPUT_DIR:-dist}"
ICON_PNG="${ICON_PNG:-${REPO_ROOT}/linux/assets/icons/hicolor/256x256/apps/trafficmonitor.png}"

usage() {
    cat <<EOF
Usage: $(basename "$0") [options]

Options:
  --app <path>          Path to built TrafficMonitor.app bundle (required)
  --plugins-dir <path>  Path to built plugin *.dylib directory
  --assets-dir <path>   Path to TrafficMonitor/ directory containing skins/ and language/ (default: TrafficMonitor)
  --version <ver>       Application version string (required, e.g. 1.86.0)
  --arch <arch>         Target architecture: arm64 or x86_64 (default: $(uname -m))
  --output-dir <dir>    Output directory for .dmg and SHA256SUMS (default: dist)
  --icon-png <path>     Source PNG for generating TrafficMonitor.icns
  -h, --help            Show this help message
EOF
}

while [[ $# -gt 0 ]]; do
    case "$1" in
        --app)
            APP_PATH="$2"
            shift 2
            ;;
        --plugins-dir)
            PLUGINS_DIR="$2"
            shift 2
            ;;
        --assets-dir)
            ASSETS_DIR="$2"
            shift 2
            ;;
        --version)
            VERSION="$2"
            shift 2
            ;;
        --arch)
            ARCH="$2"
            shift 2
            ;;
        --output-dir)
            OUTPUT_DIR="$2"
            shift 2
            ;;
        --icon-png)
            ICON_PNG="$2"
            shift 2
            ;;
        -h|--help)
            usage
            exit 0
            ;;
        *)
            echo "Error: unknown argument: $1" >&2
            usage >&2
            exit 1
            ;;
    esac
done

if [[ -z "${APP_PATH}" || ! -d "${APP_PATH}" ]]; then
    echo "Error: --app must point to an existing .app bundle (got: '${APP_PATH}')" >&2
    exit 1
fi

if [[ -z "${VERSION}" ]]; then
    echo "Error: --version is required" >&2
    exit 1
fi

if [[ "${ARCH}" != "arm64" && "${ARCH}" != "x86_64" ]]; then
    echo "Error: --arch must be 'arm64' or 'x86_64' (got: '${ARCH}')" >&2
    exit 1
fi

WORK_DIR="$(mktemp -d)"
TEMP_KEYCHAIN=""
ORIG_KEYCHAINS_COUNT=0

cleanup() {
    if [[ -n "${TEMP_KEYCHAIN}" && -f "${TEMP_KEYCHAIN}" ]]; then
        if [[ "${ORIG_KEYCHAINS_COUNT}" -gt 0 ]]; then
            security list-keychains -d user -s "${ORIG_KEYCHAINS[@]}" >/dev/null 2>&1 || true
        fi
        security delete-keychain "${TEMP_KEYCHAIN}" >/dev/null 2>&1 || true
    fi
    rm -rf "${WORK_DIR}"
}
trap cleanup EXIT

RESOURCES_DIR="${APP_PATH}/Contents/Resources"
FRAMEWORKS_DIR="${APP_PATH}/Contents/Frameworks"
BUNDLE_PLUGINS_DIR="${APP_PATH}/Contents/PlugIns/trafficmonitor"
mkdir -p "${RESOURCES_DIR}" "${FRAMEWORKS_DIR}" "${BUNDLE_PLUGINS_DIR}"

# 1. Generate/copy TrafficMonitor.icns
ICNS_DEST="${RESOURCES_DIR}/TrafficMonitor.icns"
if [[ ! -f "${ICNS_DEST}" ]]; then
    if [[ -f "${SCRIPT_DIR}/TrafficMonitor.icns" ]]; then
        cp "${SCRIPT_DIR}/TrafficMonitor.icns" "${ICNS_DEST}"
    else
        "${SCRIPT_DIR}/make_icns.sh" "${ICON_PNG}" "${ICNS_DEST}"
    fi
fi

# 2. Copy skins/ and language/ assets
if [[ -d "${ASSETS_DIR}/skins" ]]; then
    rm -rf "${RESOURCES_DIR}/skins"
    cp -R "${ASSETS_DIR}/skins" "${RESOURCES_DIR}/skins"
else
    echo "Warning: skins directory not found at ${ASSETS_DIR}/skins" >&2
fi

if [[ -d "${ASSETS_DIR}/language" ]]; then
    rm -rf "${RESOURCES_DIR}/language"
    cp -R "${ASSETS_DIR}/language" "${RESOURCES_DIR}/language"
else
    echo "Warning: language directory not found at ${ASSETS_DIR}/language" >&2
fi

# 3. Copy built-in *.dylib plugins
if [[ -n "${PLUGINS_DIR}" && -d "${PLUGINS_DIR}" ]]; then
    copied_plugins=0
    for pf in "${PLUGINS_DIR}"/*.dylib; do
        [[ -f "${pf}" ]] || continue
        cp -f "${pf}" "${BUNDLE_PLUGINS_DIR}/"
        copied_plugins=$((copied_plugins + 1))
    done
    if [[ "${copied_plugins}" -gt 0 ]]; then
        echo "Copied ${copied_plugins} plugin(s) into ${BUNDLE_PLUGINS_DIR}"
    fi
fi

# 4. Run macdeployqt
MACDEPLOYQT=""
if command -v macdeployqt >/dev/null 2>&1; then
    MACDEPLOYQT="$(command -v macdeployqt)"
elif command -v brew >/dev/null 2>&1; then
    for formula in qt qt@6; do
        prefix="$(brew --prefix "${formula}" 2>/dev/null || true)"
        if [[ -n "${prefix}" && -x "${prefix}/bin/macdeployqt" ]]; then
            MACDEPLOYQT="${prefix}/bin/macdeployqt"
            break
        fi
    done
fi

if [[ -z "${MACDEPLOYQT}" ]]; then
    echo "Error: macdeployqt not found in PATH or Homebrew Qt installation" >&2
    exit 1
fi

echo "Running ${MACDEPLOYQT} on ${APP_PATH}"
"${MACDEPLOYQT}" "${APP_PATH}" -verbose=1

# 5. Bundle any remaining non-system dylibs (e.g. libtinyxml2) and rewrite paths
collect_macho_files() {
    local root="$1"
    find "${root}" -type f \( -perm -111 -o -name '*.dylib' -o -name '*.so' \) | while IFS= read -r f; do
        if file -b "${f}" | grep -q "Mach-O"; then
            printf '%s\n' "${f}"
        fi
    done
}

bundle_non_system_dylibs() {
    local pass copied own_id dep dep_name dest
    for pass in 1 2 3 4 5 6 7 8 9 10; do
        copied=0
        while IFS= read -r binary; do
            own_id="$(otool -D "${binary}" | tail -n +2 | awk '{print $1}' | head -n 1 || true)"
            if [[ -n "${own_id}" && "${own_id}" =~ ^(/opt/homebrew/|/usr/local/) ]]; then
                chmod u+w "${binary}" 2>/dev/null || true
                install_name_tool -id "@rpath/$(basename "${binary}")" "${binary}"
            fi

            while IFS= read -r dep; do
                [[ -z "${dep}" ]] && continue
                if [[ -n "${own_id}" && "${dep}" == "${own_id}" ]]; then
                    continue
                fi
                dep_name="$(basename "${dep}")"
                dest="${FRAMEWORKS_DIR}/${dep_name}"
                if [[ ! -f "${dest}" ]]; then
                    if [[ ! -f "${dep}" ]]; then
                        echo "Error: referenced non-system library not found on disk: ${dep} (from ${binary})" >&2
                        exit 1
                    fi
                    cp -L "${dep}" "${dest}"
                    chmod 755 "${dest}"
                    install_name_tool -id "@executable_path/../Frameworks/${dep_name}" "${dest}"
                    copied=1
                    echo "Bundled extra dylib: ${dep} -> ${dest}"
                fi
                chmod u+w "${binary}" 2>/dev/null || true
                install_name_tool -change "${dep}" "@executable_path/../Frameworks/${dep_name}" "${binary}"
            done < <(otool -L "${binary}" | tail -n +2 | awk '{print $1}' | grep -E '^(/opt/homebrew/|/usr/local/)' || true)
        done < <(collect_macho_files "${APP_PATH}/Contents")

        if [[ "${copied}" -eq 0 ]]; then
            break
        fi
    done
}

bundle_non_system_dylibs

# 6. Strictly verify ZERO /opt/homebrew or /usr/local references remain
echo "Verifying Mach-O library references with otool -L..."
LEAKED=0
while IFS= read -r binary; do
    bad_deps="$(otool -L "${binary}" | tail -n +2 | awk '{print $1}' | grep -E '^(/opt/homebrew/|/usr/local/)' || true)"
    if [[ -n "${bad_deps}" ]]; then
        echo "Error: dangling non-system library reference in ${binary}:" >&2
        echo "${bad_deps}" >&2
        LEAKED=1
    fi
done < <(collect_macho_files "${APP_PATH}/Contents")

if [[ "${LEAKED}" -ne 0 ]]; then
    echo "Error: bundle verification failed due to external Homebrew/usr/local library references" >&2
    exit 1
fi
echo "otool -L verification passed: zero /opt/homebrew or /usr/local references remain."

# 7. Code signing
SIGNED_WITH_DEVID=0
if [[ -n "${MACOS_CERT_P12:-}" && -n "${MACOS_CERT_PASSWORD:-}" && -n "${MACOS_SIGN_IDENTITY:-}" ]]; then
    echo "Signing with Developer ID identity: ${MACOS_SIGN_IDENTITY}"
    TEMP_KEYCHAIN="${WORK_DIR}/signing.keychain-db"
    KEYCHAIN_PASS="$(uuidgen)"
    CERT_PATH="${WORK_DIR}/cert.p12"

    while IFS= read -r kc; do
        kc="${kc#"${kc%%[![:space:]]*}"}"
        kc="${kc#\"}"
        kc="${kc%\"}"
        if [[ -n "${kc}" ]]; then
            ORIG_KEYCHAINS+=("${kc}")
            ORIG_KEYCHAINS_COUNT=$((ORIG_KEYCHAINS_COUNT + 1))
        fi
    done < <(security list-keychains -d user)

    printf '%s' "${MACOS_CERT_P12}" | base64 --decode > "${CERT_PATH}"
    security create-keychain -p "${KEYCHAIN_PASS}" "${TEMP_KEYCHAIN}"
    security set-keychain-settings -lut 21600 "${TEMP_KEYCHAIN}"
    security unlock-keychain -p "${KEYCHAIN_PASS}" "${TEMP_KEYCHAIN}"
    security import "${CERT_PATH}" -k "${TEMP_KEYCHAIN}" -P "${MACOS_CERT_PASSWORD}" -T /usr/bin/codesign
    security set-key-partition-list -S apple-tool:,apple:,codesign: -s -k "${KEYCHAIN_PASS}" "${TEMP_KEYCHAIN}"
    if [[ "${ORIG_KEYCHAINS_COUNT}" -gt 0 ]]; then
        security list-keychains -d user -s "${TEMP_KEYCHAIN}" "${ORIG_KEYCHAINS[@]}"
    else
        security list-keychains -d user -s "${TEMP_KEYCHAIN}"
    fi

    codesign --force --deep --options runtime --timestamp --sign "${MACOS_SIGN_IDENTITY}" "${APP_PATH}"
    SIGNED_WITH_DEVID=1
else
    echo "Signing with ad-hoc signature"
    codesign --force --deep --sign - "${APP_PATH}"
fi

codesign --verify --deep --strict "${APP_PATH}"

# 8. Create compressed .dmg
STAGING_DIR="${WORK_DIR}/dmg-staging"
mkdir -p "${STAGING_DIR}" "${OUTPUT_DIR}"
cp -R "${APP_PATH}" "${STAGING_DIR}/TrafficMonitor.app"
ln -s /Applications "${STAGING_DIR}/Applications"

DMG_NAME="TrafficMonitor-${VERSION}-macos-${ARCH}.dmg"
DMG_PATH="${OUTPUT_DIR}/${DMG_NAME}"
rm -f "${DMG_PATH}"

hdiutil create \
    -volname "TrafficMonitor ${VERSION}" \
    -srcfolder "${STAGING_DIR}" \
    -ov \
    -format UDZO \
    "${DMG_PATH}"

# 9. Optional notarization and stapling
if [[ "${SIGNED_WITH_DEVID}" -eq 1 && -n "${APPLE_ID:-}" && -n "${APPLE_TEAM_ID:-}" && -n "${APPLE_APP_PASSWORD:-}" ]]; then
    echo "Signing and notarizing ${DMG_PATH}..."
    codesign --force --timestamp --sign "${MACOS_SIGN_IDENTITY}" "${DMG_PATH}"
    xcrun notarytool submit "${DMG_PATH}" \
        --apple-id "${APPLE_ID}" \
        --team-id "${APPLE_TEAM_ID}" \
        --password "${APPLE_APP_PASSWORD}" \
        --wait
    xcrun stapler staple "${DMG_PATH}"
fi

# 10. Generate SHA256SUMS
CHECKSUM_FILE="SHA256SUMS-macos-${ARCH}.txt"
(
    cd "${OUTPUT_DIR}"
    shasum -a 256 "${DMG_NAME}" > "${CHECKSUM_FILE}"
)

echo "Created ${DMG_PATH} and ${OUTPUT_DIR}/${CHECKSUM_FILE}"
