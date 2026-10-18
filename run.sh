#!/bin/bash

# Voice9 Phone 启动脚本
# 用法: ./run.sh [build|restart|clean]

set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

# 检测本机架构：arm64 用 /opt/homebrew 的 Qt 并显式指定 arm64 目标架构；
# x86_64 用 /usr/local 的 Qt。PJSIP 静态库不按架构区分，
# 统一使用 third_party/pjsip/install（见 build_app 中的 PKG_CONFIG_PATH）
HOST_ARCH="$(uname -m)"
if [ "$HOST_ARCH" = "arm64" ]; then
    QT_CMAKE_PREFIX="/opt/homebrew/opt/qt"
    # 显式指定目标架构：若 cmake 为 x86_64 版（Rosetta 运行），
    # 其宿主架构检测会误判为 x86_64，导致链接 arm64 库失败
    ARCH_FLAG="-DCMAKE_OSX_ARCHITECTURES=arm64"
else
    QT_CMAKE_PREFIX="/usr/local/opt/qt"
    ARCH_FLAG=""
fi
BUILD_DIR="$SCRIPT_DIR/build-$HOST_ARCH"
APP_PATH="$BUILD_DIR/Voice9Phone.app/Contents/MacOS/Voice9Phone"

# 颜色输出
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m' # No Color

log_info() {
    echo -e "${GREEN}[INFO]${NC} $1"
}

log_warn() {
    echo -e "${YELLOW}[WARN]${NC} $1"
}

log_error() {
    echo -e "${RED}[ERROR]${NC} $1"
}

# 检查应用是否正在运行
is_running() {
    pgrep -f "Voice9Phone" > /dev/null 2>&1
}

# 停止正在运行的应用
stop_app() {
    if is_running; then
        log_info "Stopping existing Voice9Phone instance..."
        pkill -9 -f Voice9Phone 2>/dev/null || true
        sleep 1
    fi
}

# 构建应用（增量编译；需要全量重建时先 ./run.sh clean）
build_app() {
    log_info "Building Voice9Phone..."

    cd "$SCRIPT_DIR"

    mkdir -p "$BUILD_DIR"
    cd "$BUILD_DIR"

    BUILD_LOG="$BUILD_DIR/build.log"

    # CMake 配置：使用 pkg-config 查找 PJSIP 及 homebrew 依赖（sndfile/opus 等）
    # 首次配置后走 CMake 缓存，增量编译不会重新配置；
    # Qt 为 keg-only 安装，需通过 CMAKE_PREFIX_PATH 显式指定前缀
    #
    # pkg-config 路径策略：
    # - 使用 PKG_CONFIG_LIBDIR 替换默认搜索路径，避免双 homebrew 环境下
    #   arm64 构建误链接 /usr/local 下的 x86_64 库
    # - 按架构优先选择本机 homebrew 路径（arm64→/opt/homebrew，x86_64→/usr/local）
    # - 仅当首选路径不存在时才回退到另一个（兼容单 homebrew 环境的另一台 Mac）
    _pkg_dirs=""
    if [ "$HOST_ARCH" = "arm64" ]; then
        _primary_brew="/opt/homebrew/lib/pkgconfig"
        _fallback_brew="/usr/local/lib/pkgconfig"
    else
        _primary_brew="/usr/local/lib/pkgconfig"
        _fallback_brew="/opt/homebrew/lib/pkgconfig"
    fi
    if [ -d "$_primary_brew" ]; then
        _pkg_dirs="$_primary_brew"
    elif [ -d "$_fallback_brew" ]; then
        _pkg_dirs="$_fallback_brew"
    fi
    # PJSIP：优先使用项目内编译的第三方库，否则回退到系统默认
    PJSIP_PKG_PATH="$SCRIPT_DIR/third_party/pjsip/install/lib/pkgconfig"
    if [ -d "$PJSIP_PKG_PATH" ]; then
        _pkg_dirs="$_pkg_dirs:$PJSIP_PKG_PATH"
        CMAKE_PJSIP_ROOT="-DPJSIP_ROOT=$SCRIPT_DIR/third_party/pjsip/install"
    else
        CMAKE_PJSIP_ROOT=""
    fi
    export PKG_CONFIG_LIBDIR="$_pkg_dirs"
    unset PKG_CONFIG_PATH
    # 优先使用与本机架构匹配的原生 pkg-config，避免 x86_64 版在 Rosetta 下
    # 默认搜索 /usr/local/lib/pkgconfig 导致 arm64 构建链接到 x86_64 库
    # （原生版不存在时留空，由 cmake 从 PATH 自行查找，兼容另一台 Mac）
    CMAKE_PKG_CONFIG=""
    if [ "$HOST_ARCH" = "arm64" ] && [ -x "/opt/homebrew/bin/pkg-config" ]; then
        CMAKE_PKG_CONFIG="-DPKG_CONFIG_EXECUTABLE=/opt/homebrew/bin/pkg-config"
    elif [ "$HOST_ARCH" = "x86_64" ] && [ -x "/usr/local/bin/pkg-config" ]; then
        CMAKE_PKG_CONFIG="-DPKG_CONFIG_EXECUTABLE=/usr/local/bin/pkg-config"
    fi
    if ! cmake .. \
        -DCMAKE_PREFIX_PATH="$QT_CMAKE_PREFIX" \
        $CMAKE_PJSIP_ROOT \
        $CMAKE_PKG_CONFIG \
        $ARCH_FLAG \
        > "$BUILD_LOG" 2>&1; then
        log_error "CMake configure failed. Last 30 lines of $BUILD_LOG:"
        tail -30 "$BUILD_LOG"
        exit 1
    fi

    # 编译（输出写入日志，失败时显示尾部便于定位问题）
    if ! cmake --build . -j$(sysctl -n hw.ncpu) >> "$BUILD_LOG" 2>&1; then
        log_error "Build failed. Last 30 lines of $BUILD_LOG:"
        tail -30 "$BUILD_LOG"
        exit 1
    fi

    log_info "Build completed successfully"
}

# 启动应用
start_app() {
    if [ ! -f "$APP_PATH" ]; then
        log_error "Application not found. Please run './run.sh build' first."
        exit 1
    fi
    
    log_info "Starting Voice9Phone..."
    cd "$BUILD_DIR"
    ./Voice9Phone.app/Contents/MacOS/Voice9Phone &
    
    # 等待应用启动
    sleep 2
    
    if is_running; then
        PID=$(pgrep -f "Voice9Phone" | head -1)
        log_info "Voice9Phone started successfully (PID: $PID)"
    else
        log_error "Failed to start Voice9Phone"
        exit 1
    fi
}

# 显示帮助信息
show_help() {
    echo "Usage: $0 [command]"
    echo ""
    echo "Commands:"
    echo "  build     Build the application (incremental) then start"
    echo "  restart   Restart the application (stop + start, no rebuild)"
    echo "  clean     Clean build directory"
    echo "  status    Show application status"
    echo "  help      Show this help message"
    echo ""
    echo "If no command is specified, the script will:"
    echo "  1. Stop any running instance"
    echo "  2. Start the application (without rebuilding)"
}

# 显示状态
show_status() {
    if is_running; then
        PID=$(pgrep -f "Voice9Phone" | head -1)
        MEM=$(ps -o rss= -p $PID 2>/dev/null | awk '{printf "%.1f", $1/1024}')
        log_info "Voice9Phone is running (PID: $PID, Memory: ${MEM}MB)"
    else
        log_info "Voice9Phone is not running"
    fi
}

# 主逻辑
case "${1:-}" in
    build)
        stop_app
        build_app
        start_app
        ;;
    restart)
        stop_app
        start_app
        ;;
    clean)
        stop_app
        log_info "Cleaning build directory..."
        rm -rf "$BUILD_DIR"
        log_info "Cleaned"
        ;;
    status)
        show_status
        ;;
    help|--help|-h)
        show_help
        ;;
    *)
        # 默认行为：停止旧实例并启动（不重新构建）
        stop_app
        start_app
        ;;
esac
