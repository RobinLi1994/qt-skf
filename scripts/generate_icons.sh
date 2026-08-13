#!/usr/bin/env bash
# 从 logo.svg 生成所有平台的图标文件
# - macOS: app.icns
# - Windows: app.ico
# - Linux: app.png (多种尺寸)

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"
SVG_FILE="${PROJECT_ROOT}/resources/icons/trustasia-logo-official.svg"
ICONS_DIR="${PROJECT_ROOT}/resources/icons"
APP_SVG_FILE="${ICONS_DIR}/.trustasia-app-icon.svg"

echo "==> Generating application icons from the official TrustAsia logo"

if [ ! -f "${SVG_FILE}" ]; then
    echo "ERROR: ${SVG_FILE} not found"
    exit 1
fi

if ! command -v rsvg-convert &>/dev/null; then
    echo "ERROR: rsvg-convert not found"
    echo "Please install: brew install librsvg"
    exit 1
fi

# 官网红色原稿保留不动；桌面应用使用更贴合当前中性界面的深灰蓝派生色。
sed 's/#C6272A/#3F4A56/g' "${SVG_FILE}" > "${APP_SVG_FILE}"

# ==============================================================================
# 1. 生成 macOS .icns 文件
# ==============================================================================
echo ""
echo "--- Generating macOS .icns ---"
ICONSET_DIR="${ICONS_DIR}/app.iconset"
ICNS_FILE="${ICONS_DIR}/app.icns"

rm -rf "${ICONSET_DIR}"
mkdir -p "${ICONSET_DIR}"

SIZES=(16 32 64 128 256 512 1024)

for SIZE in "${SIZES[@]}"; do
    echo "  ${SIZE}x${SIZE}..."
    rsvg-convert -w ${SIZE} -h ${SIZE} "${APP_SVG_FILE}" \
        -o "${ICONSET_DIR}/icon_${SIZE}x${SIZE}.png"
done

python3 "${SCRIPT_DIR}/png_to_icns.py" "${ICNS_FILE}" \
    16="${ICONSET_DIR}/icon_16x16.png" \
    32="${ICONSET_DIR}/icon_32x32.png" \
    64="${ICONSET_DIR}/icon_64x64.png" \
    128="${ICONSET_DIR}/icon_128x128.png" \
    256="${ICONSET_DIR}/icon_256x256.png" \
    512="${ICONSET_DIR}/icon_512x512.png" \
    1024="${ICONSET_DIR}/icon_1024x1024.png"
rm -rf "${ICONSET_DIR}"
echo "✓ Generated: ${ICNS_FILE}"
ls -lh "${ICNS_FILE}"

# ==============================================================================
# 2. 生成 Windows .ico 文件
# ==============================================================================
echo ""
echo "--- Generating Windows .ico ---"
ICO_FILE="${ICONS_DIR}/app.ico"
TEMP_DIR="${ICONS_DIR}/temp_ico"

rm -rf "${TEMP_DIR}"
mkdir -p "${TEMP_DIR}"

WIN_SIZES=(16 32 48 64 128 256)

for SIZE in "${WIN_SIZES[@]}"; do
    echo "  ${SIZE}x${SIZE}..."
    rsvg-convert -w ${SIZE} -h ${SIZE} "${APP_SVG_FILE}" -o "${TEMP_DIR}/icon_${SIZE}.png"
done

if command -v magick &>/dev/null; then
    # 使用 ImageMagick 合并为 .ico
    magick "${TEMP_DIR}"/icon_*.png "${ICO_FILE}"
    echo "✓ Generated: ${ICO_FILE}"
    ls -lh "${ICO_FILE}"
elif command -v convert &>/dev/null; then
    # 旧版 ImageMagick
    convert "${TEMP_DIR}"/icon_*.png "${ICO_FILE}"
    echo "✓ Generated: ${ICO_FILE}"
    ls -lh "${ICO_FILE}"
else
    echo "WARN: ImageMagick not found, cannot generate .ico file"
    echo "Please install: brew install imagemagick"
    echo "PNG files saved in: ${TEMP_DIR}"
    exit 1
fi

rm -rf "${TEMP_DIR}"

# ==============================================================================
# 3. 生成标准 PNG 图标 (用于 Linux 和其他用途)
# ==============================================================================
echo ""
echo "--- Generating standard PNG icons ---"
PNG_SIZES=(16 24 32 48 64 128 256 512)

for SIZE in "${PNG_SIZES[@]}"; do
    PNG_FILE="${ICONS_DIR}/app_${SIZE}.png"
    rsvg-convert -w ${SIZE} -h ${SIZE} "${APP_SVG_FILE}" -o "${PNG_FILE}"
    echo "  ${SIZE}x${SIZE} -> app_${SIZE}.png"
done

# 主图标（512x512）
MAIN_PNG="${ICONS_DIR}/app.png"
rsvg-convert -w 512 -h 512 "${APP_SVG_FILE}" -o "${MAIN_PNG}"
echo "✓ Generated: ${MAIN_PNG}"
rm -f "${APP_SVG_FILE}"

echo ""
echo "==> All icons generated successfully!"
echo "  macOS: ${ICNS_FILE}"
echo "  Windows: ${ICO_FILE}"
echo "  PNG: ${ICONS_DIR}/app*.png"
