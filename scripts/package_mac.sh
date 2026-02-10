#!/usr/bin/env bash
# ==============================================================================
# macOS 打包脚本
#
# 构建 Release 版本并生成 .dmg 安装包
#
# 用法: bash scripts/package_mac.sh
# 依赖: cmake, Qt 6 (macdeployqt), hdiutil
# ==============================================================================

set -euo pipefail

APP_NAME="wekey-skf"
BUILD_DIR="build-release"
DIST_DIR="dist"
DMG_NAME="${APP_NAME}.dmg"

echo "==> macOS Packaging: ${APP_NAME}"

# ==============================================================================
# 1. Release 构建
# ==============================================================================
echo "--- Step 1: Release Build ---"
cmake -B "${BUILD_DIR}" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_EXPORT_COMPILE_COMMANDS=OFF

NPROC=$(sysctl -n hw.ncpu 2>/dev/null || echo 4)
cmake --build "${BUILD_DIR}" -j"${NPROC}"

# ==============================================================================
# 2. 准备分发目录
# ==============================================================================
echo "--- Step 2: Prepare Distribution ---"
rm -rf "${DIST_DIR}"
mkdir -p "${DIST_DIR}"

BINARY="${BUILD_DIR}/src/app/${APP_NAME}"
if [ ! -f "${BINARY}" ]; then
    echo "ERROR: Binary not found at ${BINARY}"
    exit 1
fi

cp "${BINARY}" "${DIST_DIR}/"

# ==============================================================================
# 3. macdeployqt (打包 Qt 依赖)
# ==============================================================================
echo "--- Step 3: Deploy Qt Dependencies ---"
if command -v macdeployqt &>/dev/null; then
    # 如果是 .app bundle
    if [ -d "${BUILD_DIR}/src/app/${APP_NAME}.app" ]; then
        cp -R "${BUILD_DIR}/src/app/${APP_NAME}.app" "${DIST_DIR}/"
        macdeployqt "${DIST_DIR}/${APP_NAME}.app"
    else
        echo "WARN: No .app bundle found, skipping macdeployqt"
    fi
else
    echo "WARN: macdeployqt not found, skipping Qt dependency bundling"
fi

# ==============================================================================
# 4. 复制 vendor 库 (SKF 驱动)
# ==============================================================================
echo "--- Step 4: Copy Vendor Libraries ---"
if [ -d "vendor" ]; then
    cp -R vendor "${DIST_DIR}/vendor"
fi

# ==============================================================================
# 5. 创建 DMG
# ==============================================================================
echo "--- Step 5: Create DMG ---"
rm -f "${DMG_NAME}"
hdiutil create -volname "${APP_NAME}" \
    -srcfolder "${DIST_DIR}" \
    -ov -format UDZO \
    "${DMG_NAME}"

echo ""
echo "==> Package created: ${DMG_NAME}"
ls -lh "${DMG_NAME}"
