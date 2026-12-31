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

# ─── 应用本地补丁（Metal 渲染器修复 / H264 fmtp 兜底 / OpenSSL 4 兼容） ────────
# 注意：BSD patch 的 --dry-run --reverse 对本补丁会误报“已应用”，
# 必须用目标文件里补丁新增的特征符号来判断是否真的打上；
# 未打补丁会导致挂断视频通话时主线程 while(is_rendering) 死循环卡死
PATCH_DIR="${SCRIPT_DIR}/patches"
if [ -d "${PATCH_DIR}" ]; then
    for p in "${PATCH_DIR}"/*.patch; do
        [ -f "$p" ] || continue
        patch_name="$(basename "$p")"
        echo "应用补丁: ${patch_name}"
        # 按补丁名匹配对应的探针文件与特征字符串（补丁新增，未打补丁时不存在）
        probe_file=""
        probe_symbol=""
        # 注意：不能用 dispatch_sync_on_main_queue 探测——该静态函数在 PJSIP 2.17
        # 上游 metal_dev.m 里本来就存在，会误判为“已应用”而跳过补丁。
        # queueFrame 是补丁真正新增的方法，上游源码中不存在。
        case "$patch_name" in
            0001-metal-renderer-fix.patch)
                probe_file="pjmedia/src/pjmedia-videodev/metal_dev.m"
                probe_symbol="queueFrame"
                ;;
            0002-h264-fmtp-fallback.patch)
                probe_file="pjmedia/src/pjmedia/vid_codec_util.c"
                probe_symbol="has_pktz_mode"
                ;;
            0003-openssl4-asn1-string.patch)
                probe_file="pjlib/src/pj/ssl_sock_ossl.c"
                probe_symbol="ASN1_STRING_get0_data"
                ;;
        esac
        if [ -n "$probe_file" ] && [ -n "$probe_symbol" ] \
            && grep -q "$probe_symbol" "$probe_file" 2>/dev/null; then
            echo "  已应用（探测到 $probe_symbol），跳过"
        elif ! patch -p1 --forward --batch < "$p"; then
            # 不能吞掉：补丁失败会编出带 Metal 死锁的 PJSIP，运行时才暴露
            echo "错误: 补丁 ${patch_name} 应用失败（PJSIP 版本变更或源码已被改动？）"
            exit 1
        fi
    done

    # 二次验证：Metal 死循环必须已被移除，否则说明补丁没落到编译源里
    if grep -q "while (stream->is_rendering)" pjmedia/src/pjmedia-videodev/metal_dev.m 2>/dev/null; then
        echo "错误: metal_dev.m 仍含 'while (stream->is_rendering)' 死循环，补丁未生效"
        exit 1
    fi

    # 二次验证：H264 缺省 profile-level-id 兜底（42E01F）必须已落盘
    if ! grep -q "42E01F" pjmedia/src/pjmedia/vid_codec_util.c 2>/dev/null; then
        echo "错误: vid_codec_util.c 未含 H264 42E01F 兜底，补丁未生效"
        exit 1
    fi

    # 二次验证：OpenSSL 4 中 ASN1_STRING 已不透明，必须改用访问器，否则编译失败
    if ! grep -q "ASN1_STRING_get0_data" pjlib/src/pj/ssl_sock_ossl.c 2>/dev/null; then
        echo "错误: ssl_sock_ossl.c 未改用 ASN1_STRING 访问器，补丁 0003 未生效"
        exit 1
    fi
fi

# ─── 2. 配置 config_site.h ───────────────────────────────────────────────────
echo ""
echo "[2/6] 配置编译选项..."

cat > pjlib/include/pj/config_site.h << 'EOF'
/* Voice9 Phone 自定义配置 */

/* 启用视频支持 */
#define PJMEDIA_HAS_VIDEO 1

/* 启用 FFmpeg 支持 */
#define PJMEDIA_HAS_FFMPEG 1

/* 启用 macOS 原生 VideoToolbox H.264 编解码器。
   PJSIP 2.17 的 FFmpeg 视频后端无法用 FFmpeg 9 头文件编译
   （AVCodec.pix_fmts / supported_framerates 在 FFmpeg 9 中已移除），
   改用系统自带的 VideoToolbox 硬件编解码 */
#define PJMEDIA_HAS_VID_TOOLBOX_CODEC 1

/* 关闭 FFmpeg 视频编解码器，避免编译不兼容的 ffmpeg_vid_codecs.c */
#define PJMEDIA_HAS_FFMPEG_VID_CODEC 0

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

# FFmpeg 头文件必须排在 /usr/local/include 之前：x86 Homebrew 可能残留旧版
# libavcodec 头文件（如 FFmpeg 7，仍含 AVCodec.pix_fmts），若排在前面会与链接的
# FFmpeg 9 库 ABI 错位，导致 ffmpeg 视频编解码器注册失败
# （videoCodecEnum2 为空、INVITE SDP 视频端口为 0）
FFMPEG_PREFIX="$(brew --prefix ffmpeg)"
# 显式指定最低系统版本（与 CMakeLists.txt 的 CMAKE_OSX_DEPLOYMENT_TARGET 一致），
# 否则默认取构建机系统版本，在新系统上编出的静态库会要求过高的 macOS 版本
MIN_MACOS_VERSION="15.0"
export CFLAGS="-mmacosx-version-min=${MIN_MACOS_VERSION} -I${FFMPEG_PREFIX}/include -I/usr/local/include -I/opt/homebrew/include"
export LDFLAGS="-mmacosx-version-min=${MIN_MACOS_VERSION} -L/usr/local/lib -L/opt/homebrew/lib -L/opt/homebrew/opt/gnutls/lib"
export CPPFLAGS="-mmacosx-version-min=${MIN_MACOS_VERSION} -I${FFMPEG_PREFIX}/include -I/usr/local/include -I/opt/homebrew/include -I/opt/homebrew/opt/gnutls/include"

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
# 注意：不能用 `|| true` 吞掉错误，否则编译失败时会静默沿用 install 里的旧库
if ! make -j$(sysctl -n hw.ncpu) lib > /tmp/pjsip_build.log 2>&1; then
    echo "PJSIP 编译失败，错误摘要（完整日志见 /tmp/pjsip_build.log）："
    grep -n "error:" /tmp/pjsip_build.log | head -20 || tail -30 /tmp/pjsip_build.log
    exit 1
fi

# 校验 VideoToolbox H.264 编解码器符号已编入库中
if ! nm pjmedia/lib/libpjmedia-codec-*.a 2>/dev/null | grep -q "T _pjmedia_codec_vid_toolbox_init"; then
    echo "错误: libpjmedia-codec 中未找到 VideoToolbox 编解码器符号"
    exit 1
fi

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
