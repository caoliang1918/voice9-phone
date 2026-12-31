#!/bin/bash

# Voice9 Phone macOS 安装包打包脚本
# 用法: ./package_macos.sh [版本号]
# 产物: dist/Voice9Phone-<版本>-<架构>.dmg
#
# 流程: Release 构建 -> macdeployqt 收集 Qt/第三方动态库
#       -> 兜底补齐漏网 dylib -> ad-hoc 重签名 -> 生成 DMG

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$SCRIPT_DIR"

# ── 颜色输出（与 run.sh 一致）────────────────────────────────────────────
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m'

log_info()  { echo -e "${GREEN}[INFO]${NC} $1"; }
log_warn()  { echo -e "${YELLOW}[WARN]${NC} $1"; }
log_error() { echo -e "${RED}[ERROR]${NC} $1"; }

# ── 架构与路径（与 run.sh 相同的检测逻辑）────────────────────────────────
HOST_ARCH="$(uname -m)"
if [ "$HOST_ARCH" = "arm64" ]; then
    PJSIP_INSTALL="install"
    QT_CMAKE_PREFIX="/opt/homebrew/opt/qt"
    ARCH_FLAG="-DCMAKE_OSX_ARCHITECTURES=arm64"
else
    PJSIP_INSTALL="install"
    QT_CMAKE_PREFIX="/usr/local/opt/qt"
    ARCH_FLAG=""
fi

BUILD_DIR="$SCRIPT_DIR/build-$HOST_ARCH-release"
APP_BUNDLE="$BUILD_DIR/Voice9Phone.app"
APP_BIN="$APP_BUNDLE/Contents/MacOS/Voice9Phone"
FRAMEWORKS="$APP_BUNDLE/Contents/Frameworks"
DIST_DIR="$SCRIPT_DIR/dist"

# 最低支持 macOS 版本（与 CMakeLists.txt / Info.plist.in 保持一致）。
# 注意：打包机 Homebrew 依赖（Qt、ffmpeg 等）的 minos 取决于安装时的系统，
# 在新系统（如 macOS 27）上打包会带入 minos 26.0+/27.x 的 dylib，
# 旧系统上启动即报“不能与此版本的 macOS 配合使用”或 dyld 失败，必须在新旧系统上重新打包。
MIN_MACOS_VERSION="15.0"

# 版本号：命令行参数优先，否则从 CMakeLists.txt 提取
VERSION="${1:-}"
if [ -z "$VERSION" ]; then
    VERSION="$(grep -oE 'project\(Voice9Phone VERSION [0-9.]+' CMakeLists.txt | grep -oE '[0-9.]+$' || true)"
    VERSION="${VERSION:-1.0.0}"
fi
DMG_NAME="Voice9Phone-$VERSION-$HOST_ARCH.dmg"

# 定位 macdeployqt（Qt keg-only，通常不在 PATH）
MACDEPLOYQT="$(command -v macdeployqt || true)"
if [ -z "$MACDEPLOYQT" ]; then
    for p in "$QT_CMAKE_PREFIX/bin/macdeployqt" \
             /opt/homebrew/opt/qt/bin/macdeployqt \
             /usr/local/opt/qt/bin/macdeployqt; do
        if [ -x "$p" ]; then
            MACDEPLOYQT="$p"
            break
        fi
    done
fi
if [ -z "$MACDEPLOYQT" ]; then
    log_error "macdeployqt not found. Install Qt or specify its bin path."
    exit 1
fi

# ── 1. Release 构建（独立目录，不干扰开发用的 build-<arch>）──────────────
log_info "Building Release version..."
mkdir -p "$BUILD_DIR"
cd "$BUILD_DIR"
if ! cmake .. \
    -DCMAKE_BUILD_TYPE=Release \
    -DPJSIP_ROOT="$SCRIPT_DIR/third_party/pjsip/$PJSIP_INSTALL" \
    -DCMAKE_PREFIX_PATH="$QT_CMAKE_PREFIX" \
    -DCMAKE_OSX_DEPLOYMENT_TARGET="$MIN_MACOS_VERSION" \
    $ARCH_FLAG \
    > build.log 2>&1; then
    log_error "CMake configure failed:"
    tail -30 build.log
    exit 1
fi
if ! cmake --build . -j"$(sysctl -n hw.ncpu)" >> build.log 2>&1; then
    log_error "Build failed:"
    tail -30 build.log
    exit 1
fi
cd "$SCRIPT_DIR"
log_info "Build completed"

# ── 2. macdeployqt：收集 Qt 框架、QML 模块与第三方动态库 ──────────────
log_info "Deploying Qt frameworks and dylibs..."
# -qmldir：扫描 QML 源目录的 import 并收集 QtQuick.Controls 等 QML 模块，
# 否则打包后应用启动时报 "module QtQuick.Controls plugin not found"
"$MACDEPLOYQT" "$APP_BUNDLE" -always-overwrite -qmldir="$SCRIPT_DIR/src/ui/qml"

# ── 3. 兜底补齐 macdeployqt 漏掉的第三方动态库（递归处理依赖链）──────────
log_info "Checking for missing third-party dylibs..."

# sdl2-compat 的 libSDL2 在运行时 dlopen libSDL3（非链接依赖，otool/macdeployqt
# 均无法发现），缺失时 dyld 初始化阶段直接 abort（Failed loading SDL3 library.）
if [ -f "$FRAMEWORKS/libSDL2-2.0.0.dylib" ] && [ ! -f "$FRAMEWORKS/libSDL3.0.dylib" ]; then
    for src in /opt/homebrew/lib/libSDL3.0.dylib /usr/local/lib/libSDL3.0.dylib; do
        if [ -f "$src" ]; then
            cp -L "$src" "$FRAMEWORKS/libSDL3.0.dylib"
            ln -sf libSDL3.0.dylib "$FRAMEWORKS/libSDL3.dylib"
            install_name_tool -id "@executable_path/../Frameworks/libSDL3.0.dylib" \
                "$FRAMEWORKS/libSDL3.0.dylib" 2>/dev/null || true
            log_info "  copied: libSDL3.0.dylib (sdl2-compat runtime dependency)"
            break
        fi
    done
fi

for _round in 1 2 3 4 5; do
    FOUND=0
    # 主二进制中残留的第三方引用
    for lib in $(otool -L "$APP_BIN" 2>/dev/null \
                    | grep -E '^\s+/(opt/homebrew|usr/local)/' | awk '{print $1}' | sort -u); do
        FOUND=1
        base="$(basename "$lib")"
        dest="$FRAMEWORKS/$base"
        if [ ! -f "$dest" ]; then
            cp -L "$lib" "$dest"
            log_info "  copied: $base"
        fi
        install_name_tool -change "$lib" "@executable_path/../Frameworks/$base" "$APP_BIN"
    done
    # 已拷贝 dylib 自身的依赖链
    for dylib in "$FRAMEWORKS"/*.dylib; do
        [ -f "$dylib" ] || continue
        for lib in $(otool -L "$dylib" 2>/dev/null \
                        | grep -E '^\s+/(opt/homebrew|usr/local)/' | awk '{print $1}' | sort -u); do
            FOUND=1
            base="$(basename "$lib")"
            dest="$FRAMEWORKS/$base"
            if [ ! -f "$dest" ]; then
                cp -L "$lib" "$dest"
                log_info "  copied: $base"
            fi
            install_name_tool -change "$lib" "@executable_path/../Frameworks/$base" "$dylib"
        done
    done
    # @rpath 引用：macdeployqt 移库后原 LC_RPATH（如 @loader_path/../lib）失效，
    # 统一改写为 @executable_path/../Frameworks/<name>，缺失的先从 homebrew 目录补拷
    for dylib in "$APP_BIN" "$FRAMEWORKS"/*.dylib; do
        [ -f "$dylib" ] || continue
        for ref in $(otool -L "$dylib" 2>/dev/null | grep -oE '@rpath/[^ ]+' | sort -u); do
            FOUND=1
            name="$(basename "$ref")"
            dest="$FRAMEWORKS/$name"
            if [ ! -f "$dest" ]; then
                src=""
                for d in /opt/homebrew/lib /usr/local/lib /opt/homebrew/opt/*/lib; do
                    if [ -f "$d/$name" ]; then
                        src="$d/$name"
                        break
                    fi
                done
                if [ -n "$src" ]; then
                    cp -L "$src" "$dest"
                    log_info "  copied: $name"
                else
                    log_warn "  cannot resolve $ref (referenced by $(basename "$dylib"))"
                    continue
                fi
            fi
            install_name_tool -change "$ref" "@executable_path/../Frameworks/$name" "$dylib" 2>/dev/null || true
        done
    done
    [ "$FOUND" -eq 0 ] && break
done

# 最终校验：不应再有 /opt/homebrew、/usr/local 或 @rpath 引用残留
REMAIN="$(otool -L "$APP_BIN" 2>/dev/null | grep -E '^\s+/(opt/homebrew|usr/local)/' || true)"
RPHASE="$(for f in "$APP_BIN" "$FRAMEWORKS"/*.dylib; do [ -f "$f" ] && otool -L "$f" 2>/dev/null | grep -E '@rpath/' ; done | sort -u || true)"
if [ -n "$REMAIN" ] || [ -n "$RPHASE" ]; then
    log_warn "Residual third-party references:"
    [ -n "$REMAIN" ] && echo "$REMAIN"
    [ -n "$RPHASE" ] && echo "$RPHASE"
else
    log_info "All dylib references are bundle-relative"
fi

# ── 3.5 最低系统版本校验：所有嵌入二进制的 minos 不得高于目标最低 macOS 版本 ──
# 主程序 minos 由链接时的 deployment target 决定（已显式固定）；
# 但 Qt 框架、Homebrew 第三方 dylib、插件的 minos 取决于打包机环境，
# 通过校验拦截“在过高版本 macOS 上打包”产生的不兼容包
log_info "Checking minos of bundled binaries (target macOS $MIN_MACOS_VERSION)..."
_is_newer_than() { # $1 > $2 时返回 0
    awk -v a="$1" -v b="$2" 'BEGIN {
        n = split(a, x, "."); m = split(b, y, ".");
        for (i = 1; i <= 3; i++) {
            xi = (i <= n) ? x[i] + 0 : 0; yi = (i <= m) ? y[i] + 0 : 0;
            if (xi > yi) exit 0; if (xi < yi) exit 1;
        }
        exit 1;
    }'
}
BAD_COUNT=0
while IFS= read -r bin; do
    file "$bin" 2>/dev/null | grep -q "Mach-O" || continue
    minos="$(vtool -show-build "$bin" 2>/dev/null | awk '/minos/{print $2; exit}')"
    [ -n "$minos" ] || continue
    if _is_newer_than "$minos" "$MIN_MACOS_VERSION"; then
        log_error "  minos $minos > $MIN_MACOS_VERSION: ${bin#$APP_BUNDLE/}"
        BAD_COUNT=$((BAD_COUNT + 1))
    fi
done < <(find "$APP_BUNDLE" -type f \( -name "*.dylib" -o -perm -111 \) 2>/dev/null)
if [ "$BAD_COUNT" -gt 0 ]; then
    log_error "$BAD_COUNT binaries require macOS newer than $MIN_MACOS_VERSION; aborting DMG creation."
    log_error "This usually means packaging on a macOS newer than $MIN_MACOS_VERSION with Homebrew deps built for the newer OS."
    log_error "Rebuild/package on a macOS $MIN_MACOS_VERSION (or lower) machine."
    exit 1
fi
log_info "All bundled binaries support macOS $MIN_MACOS_VERSION+"

# ── 4. ad-hoc 重签名（macdeployqt 与兜底拷贝改动了 bundle 内容）──────────
log_info "Signing bundle..."
codesign --force --deep --sign - \
    --entitlements "$SCRIPT_DIR/Voice9Phone.entitlements" \
    "$APP_BUNDLE"
codesign --verify --deep --strict "$APP_BUNDLE" \
    && log_info "Signature verified" \
    || log_warn "Signature verification failed"

# ── 5. 生成带安装引导的 DMG（背景图 + 拖拽布局）──────────────────────────
log_info "Creating DMG..."
mkdir -p "$DIST_DIR"

BG_PNG="$DIST_DIR/.dmg-background.png"
BG_SWIFT="$DIST_DIR/.dmg-background.swift"
TMP_RW="$DIST_DIR/.$DMG_NAME.rw"
VOL_NAME="Voice9 Phone"
MOUNT_POINT="/Volumes/$VOL_NAME"
STAGE_DIR="$DIST_DIR/.stage-$DMG_NAME"

# 5.1 生成背景引导图（Swift + AppKit 本地绘制，无需第三方工具）
cat > "$BG_SWIFT" <<'SWIFT'
import AppKit

let W: CGFloat = 600, H: CGFloat = 400
let img = NSImage(size: NSSize(width: W, height: H))
img.lockFocus()

// 深色渐变背景
let gradient = NSGradient(colors: [
    NSColor(calibratedRed: 0.18, green: 0.22, blue: 0.31, alpha: 1),
    NSColor(calibratedRed: 0.08, green: 0.10, blue: 0.16, alpha: 1),
])!
gradient.draw(in: NSRect(x: 0, y: 0, width: W, height: H), angle: -90)

// 标题
let title = NSAttributedString(string: "Voice9 Phone", attributes: [
    .font: NSFont.systemFont(ofSize: 46, weight: .bold),
    .foregroundColor: NSColor.white,
])
title.draw(at: NSPoint(x: (W - title.size().width) / 2, y: H - 120))

// 图标之间的箭头（图标中心 y=200：左边 app、右边 Applications）
let arrowY: CGFloat = 200
let shaft = NSBezierPath()
shaft.move(to: NSPoint(x: 228, y: arrowY))
shaft.line(to: NSPoint(x: 360, y: arrowY))
shaft.lineWidth = 5
shaft.lineCapStyle = .round
NSColor(white: 0.92, alpha: 0.95).setStroke()
shaft.stroke()
let head = NSBezierPath()
head.move(to: NSPoint(x: 372, y: arrowY))
head.line(to: NSPoint(x: 352, y: arrowY - 11))
head.line(to: NSPoint(x: 352, y: arrowY + 11))
head.close()
NSColor(white: 0.92, alpha: 0.95).setFill()
head.fill()

img.unlockFocus()
let rep = NSBitmapImageRep(data: img.tiffRepresentation!)!
let png = rep.representation(using: .png, properties: [:])!
try! png.write(to: URL(fileURLWithPath: CommandLine.arguments[1]))
SWIFT

if command -v swift > /dev/null 2>&1 && swift "$BG_SWIFT" "$BG_PNG" > /dev/null 2>&1 && [ -s "$BG_PNG" ]; then
    log_info "Install guide background generated"
else
    log_warn "Background generation failed, DMG will be plain"
    BG_PNG=""
fi
rm -f "$BG_SWIFT"

# 5.2 组装读写 DMG → Finder 设置拖拽布局 → 转只读压缩 DMG
trap 'hdiutil detach "$MOUNT_POINT" > /dev/null 2>&1 || true; rm -f "$BG_PNG" "$TMP_RW.dmg"; rm -rf "$STAGE_DIR"' EXIT

rm -rf "$STAGE_DIR" "$TMP_RW.dmg"
mkdir -p "$STAGE_DIR"
cp -R "$APP_BUNDLE" "$STAGE_DIR/"
ln -s /Applications "$STAGE_DIR/Applications"

hdiutil create -volname "$VOL_NAME" -srcfolder "$STAGE_DIR" \
    -format UDRW -ov "$TMP_RW.dmg" > /dev/null
rm -rf "$STAGE_DIR"

hdiutil detach "$MOUNT_POINT" > /dev/null 2>&1 || true
hdiutil attach -nobrowse -readwrite "$TMP_RW.dmg" > /dev/null

if [ -n "$BG_PNG" ]; then
    mkdir -p "$MOUNT_POINT/.background"
    cp "$BG_PNG" "$MOUNT_POINT/.background/background.png"
    open "$MOUNT_POINT"
    sleep 2
    # Finder 布局需要"自动化"权限（首次会弹窗授权），失败则降级为普通 DMG
    LAYOUT_ERR=""
    for _try in 1 2 3; do
        if LAYOUT_ERR=$(osascript 2>&1 > /dev/null <<OSA
tell application "Finder"
    set theWin to (first window whose name is "$VOL_NAME")
    set current view of theWin to icon view
    set toolbar visible of theWin to false
    set statusbar visible of theWin to false
    set icon size of icon view options of theWin to 96
    set arrangement of icon view options of theWin to not arranged
    set background picture of icon view options of theWin to POSIX file "$MOUNT_POINT/.background/background.png"
    set position of item "Voice9Phone.app" of theWin to {150, 200}
    set position of item "Applications" of theWin to {450, 200}
    set bounds of theWin to {200, 120, 800, 520}
end tell
OSA
        ); then
            break
        fi
        sleep 2
    done
    if [ -z "$LAYOUT_ERR" ]; then
        sleep 1
        if [ -f "$MOUNT_POINT/.DS_Store" ]; then
            log_info "Drag-drop layout applied"
        else
            log_warn ".DS_Store not saved, layout may be lost"
        fi
    else
        log_warn "Finder layout setup failed: $LAYOUT_ERR (Automation permission needed?), DMG will be plain"
    fi
fi

sync
hdiutil detach "$MOUNT_POINT" > /dev/null
rm -f "$BG_PNG"

rm -f "$DIST_DIR/$DMG_NAME"
hdiutil convert "$TMP_RW.dmg" -format UDZO -o "$DIST_DIR/$DMG_NAME" -ov > /dev/null
rm -f "$TMP_RW.dmg"

trap - EXIT
log_info "Package created: $DIST_DIR/$DMG_NAME"
