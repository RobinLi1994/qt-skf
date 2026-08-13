#!/usr/bin/env bash
# 从 logo.svg 生成 macOS .icns 图标文件

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"
SVG_FILE="${PROJECT_ROOT}/resources/icons/trustasia-logo-official.svg"
ICONSET_DIR="${PROJECT_ROOT}/resources/icons/app.iconset"
ICNS_FILE="${PROJECT_ROOT}/resources/icons/app.icns"
APP_SVG_FILE="${PROJECT_ROOT}/resources/icons/.trustasia-app-icon.svg"

echo "==> Generating macOS .icns from the official TrustAsia logo"

if [ ! -f "${SVG_FILE}" ]; then
    echo "ERROR: ${SVG_FILE} not found"
    exit 1
fi

sed 's/#C6272A/#3F4A56/g' "${SVG_FILE}" > "${APP_SVG_FILE}"

if ! command -v rsvg-convert &>/dev/null; then
    echo "ERROR: rsvg-convert not found"
    echo "Please install: brew install librsvg"
    exit 1
fi

rm -rf "${ICONSET_DIR}"
mkdir -p "${ICONSET_DIR}"

SIZES=(16 32 64 128 256 512 1024)

for SIZE in "${SIZES[@]}"; do
    echo "Generating ${SIZE}x${SIZE}..."
    rsvg-convert -w ${SIZE} -h ${SIZE} "${APP_SVG_FILE}" \
        -o "${ICONSET_DIR}/icon_${SIZE}x${SIZE}.png"
    
done

echo "Creating .icns file..."
python3 "${SCRIPT_DIR}/png_to_icns.py" "${ICNS_FILE}" \
    16="${ICONSET_DIR}/icon_16x16.png" \
    32="${ICONSET_DIR}/icon_32x32.png" \
    64="${ICONSET_DIR}/icon_64x64.png" \
    128="${ICONSET_DIR}/icon_128x128.png" \
    256="${ICONSET_DIR}/icon_256x256.png" \
    512="${ICONSET_DIR}/icon_512x512.png" \
    1024="${ICONSET_DIR}/icon_1024x1024.png"

rm -rf "${ICONSET_DIR}"
rm -f "${APP_SVG_FILE}"

echo "==> Generated: ${ICNS_FILE}"
ls -lh "${ICNS_FILE}"
