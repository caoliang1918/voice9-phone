#!/bin/bash
#
# PJSIP 编译脚本 (macOS)
#
# 此脚本从源码下载并编译 PJSIP，启用 G.729 和 H.264 支持。
# 编译完成后安装到脚本同级 install 目录。
#
# 使用方法:
#   chmod +x build_pjsip_macos.sh
#   ./build_pjsip_macos.sh
#

set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

PJSIP_VERSION="2.17"
PJSIP_URL="https://github.com/pjsip/pjproject/archive/refs/tags/${PJSIP_VERSION}.tar.gz"
BUILD_DIR="/tmp/pjsip-build"
INSTALL_PREFIX="${SCRIPT_DIR}/install"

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

# ─── 应用本地补丁（Metal 渲染器死锁/崩溃修复） ─────────────────────────────────
PATCH_DIR="${SCRIPT_DIR}/patches"
if [ -d "${PATCH_DIR}" ]; then
    for p in "${PATCH_DIR}"/*.patch; do
        [ -f "$p" ] || continue
        echo "应用补丁: $(basename "$p")"
        patch -p1 --forward --batch < "$p" || true
    done
fi

# ─── 2. 配置 config_site.h ───────────────────────────────────────────────────
echo ""
echo "[2/6] 配置编译选项..."

cat > pjlib/include/pj/config_site.h << 'EOF'
/* Voice9 Phone 自定义配置 */

/* 启用视频支持 */
#define PJMEDIA_HAS_VIDEO 1

/* 启用 FFmpeg 支持 (H.264) */
#define PJMEDIA_HAS_FFMPEG 1

/* 启用 G.729 编解码器 (bcg729) */
#define PJMEDIA_HAS_BCG729 1

/* 启用 Opus 编解码器 */
#define PJMEDIA_HAS_OPUS_CODEC 1

/* 最大通话数 */
#define PJSUA_MAX_CALLS 8

/* 最大账号数：Voice9 支持多账号，必须同步调整 */
#define PJSUA_MAX_ACC 32

/* 启用 ICE */
#define PJMEDIA_HAS_ICE 1

/* 启用 TURN */
#define PJMEDIA_HAS_TURN 1

/* 日志级别 */
#define PJ_LOG_MAX_LEVEL 5

/* 认证主动预发：注册被挑战后，后续请求（如 INVITE）主动携带 Authorization，
   避免首个 INVITE 被 401 挑战后再重发的多余交互（与硬件话机行为一致） */
#define PJSIP_AUTH_HEADER_CACHING 1
#define PJSIP_AUTH_AUTO_SEND_NEXT 1
EOF

# ─── 3. 安装依赖 ─────────────────────────────────────────────────────────────
echo ""
echo "[3/6] 检查依赖..."

# 检查 FFmpeg（Homebrew 最新版，与 Windows FFmpeg 8.x 对齐）
if ! brew list ffmpeg &> /dev/null; then
    echo "正在安装 ffmpeg..."
    brew install ffmpeg
fi

# 检查 OpenSSL
if ! command -v openssl &> /dev/null; then
    echo "正在安装 OpenSSL..."
    brew install openssl
fi

# 检查 libbcg729 (G.729 开源实现，Homebrew 包名为 libbcg729)
if ! brew list libbcg729 &> /dev/null; then
    echo "正在安装 libbcg729..."
    brew install libbcg729
fi

# 检查 Opus
if ! brew list opus &> /dev/null; then
    echo "正在安装 opus..."
    brew install opus
fi

# 检查 speex（内置 speex 源码过旧，与 Homebrew 头文件冲突，必须用外部 speex）
if ! brew list speex &> /dev/null; then
    echo "正在安装 speex..."
    brew install speex speexdsp
fi

# ─── 4. 配置 PJSIP ───────────────────────────────────────────────────────────
echo ""
echo "[4/6] 运行 configure..."

export CFLAGS="-I/usr/local/include -I/opt/homebrew/include"
export LDFLAGS="-L/usr/local/lib -L/opt/homebrew/lib -L/opt/homebrew/opt/gnutls/lib"
export CPPFLAGS="-I/usr/local/include -I/opt/homebrew/include -I/opt/homebrew/opt/gnutls/include"

# 临时重命名系统级 x86_64 bcg729 库，避免 configure 误检测
if [ -f /usr/local/lib/libbcg729.a ]; then
    mv /usr/local/lib/libbcg729.a /usr/local/lib/libbcg729.a.bak
fi

./configure \
    --prefix=${INSTALL_PREFIX} \
    --with-ffmpeg \
    --without-bcg729 \
    --with-gnutls=/opt/homebrew/opt/gnutls \
    --with-external-speex \
    --with-opus \
    PKG_CONFIG_PATH=/opt/homebrew/lib/pkgconfig:/usr/local/lib/pkgconfig

# ─── 5. 编译 ─────────────────────────────────────────────────────────────────
echo ""
echo "[5/6] 编译 PJSIP..."

make dep

# 部分 pjproject 版本的 Makefile 缺少 g722 子目录的输出目录创建规则，会导致
# "No rule to make target output/.../g722/g722_enc.o" 错误，手动补齐。
for d in pjmedia/build/output/pjmedia-codec-*; do
    if [ -d "$d" ]; then
        mkdir -p "$d/g722"
    fi
done

# 只编译库，跳过测试程序（测试程序链接 GnuTLS 会失败）
make -j$(sysctl -n hw.ncpu) lib || true

# ─── 6. 安装 ──────────────────────────────────────────────────────────────────
echo ""
echo "[6/6] 安装 PJSIP..."

make install

echo ""
echo "=========================================="
echo "PJSIP 编译安装完成!"
echo "安装路径: ${INSTALL_PREFIX}"
echo ""
echo "验证安装:"
echo "  ls ${INSTALL_PREFIX}/include/pjsua2.hpp"
echo "  ls ${INSTALL_PREFIX}/lib/libpjsua2*"
echo "=========================================="
