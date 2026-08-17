#!/bin/bash
#
# PJSIP 编译脚本 (macOS)
#
# 此脚本从源码下载并编译 PJSIP，启用 G.729 和 H.264 支持。
# 编译完成后安装到 /usr/local 目录。
#
# 使用方法:
#   chmod +x build_pjsip_macos.sh
#   ./build_pjsip_macos.sh
#

set -e

PJSIP_VERSION="2.14.1"
PJSIP_URL="https://github.com/pjsip/pjproject/archive/refs/tags/${PJSIP_VERSION}.tar.gz"
BUILD_DIR="/tmp/pjsip-build"
INSTALL_PREFIX="/usr/local"

echo "=========================================="
echo "PJSIP ${PJSIP_VERSION} 编译脚本 (macOS)"
echo "=========================================="

# ─── 1. 下载源码 ──────────────────────────────────────────────────────────────
echo ""
echo "[1/6] 下载 PJSIP ${PJSIP_VERSION}..."
mkdir -p ${BUILD_DIR}
cd ${BUILD_DIR}

if [ ! -f "${PJSIP_VERSION}.tar.gz" ]; then
    curl -L -o "${PJSIP_VERSION}.tar.gz" "${PJSIP_URL}"
fi

tar xzf "${PJSIP_VERSION}.tar.gz"
cd "pjproject-${PJSIP_VERSION}"

# ─── 2. 配置 config_site.h ───────────────────────────────────────────────────
echo ""
echo "[2/6] 配置编译选项..."

cat > pjlib/include/pj/config_site.h << 'EOF'
/* Voice9 Phone 自定义配置 */

/* 启用视频支持 */
#define PJMEDIA_HAS_VIDEO 1

/* 启用 FFmpeg 支持 (H.264) */
#define PJMEDIA_HAS_FFMPEG 1

/* 启用 G.729 编解码器 */
#define PJMEDIA_HAS_G729_CODEC 1

/* 最大通话数 */
#define PJSUA_MAX_CALLS 8

/* 启用 ICE */
#define PJMEDIA_HAS_ICE 1

/* 启用 TURN */
#define PJMEDIA_HAS_TURN 1

/* 日志级别 */
#define PJ_LOG_MAX_LEVEL 5
EOF

# ─── 3. 安装依赖 ─────────────────────────────────────────────────────────────
echo ""
echo "[3/6] 检查依赖..."

# 检查 FFmpeg
if ! command -v ffmpeg &> /dev/null; then
    echo "正在安装 FFmpeg..."
    brew install ffmpeg
fi

# 检查 OpenSSL
if ! command -v openssl &> /dev/null; then
    echo "正在安装 OpenSSL..."
    brew install openssl
fi

# 检查 bcg729 (G.729 开源实现)
if ! brew list bcg729 &> /dev/null; then
    echo "正在安装 bcg729..."
    brew install bcg729
fi

# ─── 4. 配置 PJSIP ───────────────────────────────────────────────────────────
echo ""
echo "[4/6] 运行 configure..."

export CFLAGS="-I/usr/local/include -I/opt/homebrew/include"
export LDFLAGS="-L/usr/local/lib -L/opt/homebrew/lib"
export CPPFLAGS="-I/usr/local/include -I/opt/homebrew/include"

./configure \
    --prefix=${INSTALL_PREFIX} \
    --with-ffmpeg \
    --with-bcg729 \
    --with-ssl \
    --enable-shared

# ─── 5. 编译 ──────────────────────────────────────────────────────────────────
echo ""
echo "[5/6] 编译 PJSIP..."

make dep
make -j$(sysctl -n hw.ncpu)

# ─── 6. 安装 ──────────────────────────────────────────────────────────────────
echo ""
echo "[6/6] 安装 PJSIP..."

sudo make install

echo ""
echo "=========================================="
echo "PJSIP 编译安装完成!"
echo "安装路径: ${INSTALL_PREFIX}"
echo ""
echo "验证安装:"
echo "  ls ${INSTALL_PREFIX}/include/pjsua2.hpp"
echo "  ls ${INSTALL_PREFIX}/lib/libpjsua2*"
echo "=========================================="
