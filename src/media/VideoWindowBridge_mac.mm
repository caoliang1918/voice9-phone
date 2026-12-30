#import <AppKit/AppKit.h>
#import <MetalKit/MetalKit.h>
#import <QuartzCore/QuartzCore.h>
#import <AVFoundation/AVFoundation.h>

#include "VideoWindowBridge.h"

#include <dispatch/dispatch.h>

// macOS 实现：
//  - 远端视频 / 本地预览：PJSIP 的 Metal 渲染器都会自建一个 NSWindow，其 contentView 内是 MTKView。
//    这里递归找到 MTKView 后从原窗口摘下，嵌入我们挂在 Qt 根视图上的容器，
//    并把原窗口 orderOut（仅保留内嵌视图），避免弹出独立的 PJSIP 窗口。
//  - 本地预览不向 pjsua_vid_preview_start 传 OUTPUT_WINDOW：PJSIP 2.17 metal_init_view
//    会先把 param.window 覆写为 MTKView 自身再调用 set_cap，导致 addSubview:self 崩溃。
//  - 两个容器均为黑色背景、圆角裁切，隐藏/显示只切 container.hidden。

// 主动触发麦克风/摄像头权限弹窗（macOS 10.14+）。completion 回调无需处理结果：
// 真正的设备可用性在通话时由 PJSIP/CoreAudio 再行校验；此处仅为提前弹出系统授权框。
void VideoWindowBridge::requestMediaPermissions()
{
    if (@available(macOS 10.14, *)) {
        [AVCaptureDevice requestAccessForMediaType:AVMediaTypeAudio
                                 completionHandler:^(BOOL granted) { (void)granted; }];
        [AVCaptureDevice requestAccessForMediaType:AVMediaTypeVideo
                                 completionHandler:^(BOOL granted) { (void)granted; }];
    }
}

@interface V9VideoWindowState : NSObject {
@public
    __weak NSView* rootView;
    NSView* remoteContainer;
    NSView* localContainer;
    __weak NSView* remoteRenderView;
    __weak NSWindow* remoteSourceWindow;
    __weak NSView* localRenderView;
    __weak NSWindow* localSourceWindow;
    BOOL remoteVisible;
    BOOL localVisible;
    CGFloat remoteCornerRadius;
    CGFloat localCornerRadius;
    // 视频真实宽高比（宽/高），0 表示未知（退化为铺满容器）。
    // PJSIP Metal 渲染器把画面拉伸铺满整个 MTKView，需由这里按比例 aspect-fit，否则画面变形
    CGFloat remoteAspect;
    CGFloat localAspect;
    CGFloat remoteX;
    CGFloat remoteY;
    CGFloat remoteW;
    CGFloat remoteH;
    CGFloat localX;
    CGFloat localY;
    CGFloat localW;
    CGFloat localH;
}
@end

@implementation V9VideoWindowState
@end

namespace {

void v9RunOnMain(dispatch_block_t block)
{
    if ([NSThread isMainThread]) {
        block();
    } else {
        dispatch_sync(dispatch_get_main_queue(), block);
    }
}

NSView* findMetalView(NSView* view)
{
    if (!view) {
        return nil;
    }
    if ([view isKindOfClass:[MTKView class]]) {
        return view;
    }
    for (NSView* sub in view.subviews) {
        NSView* found = findMetalView(sub);
        if (found) {
            return found;
        }
    }
    return nil;
}

NSView* makeContainer()
{
    NSView* c = [[NSView alloc] initWithFrame:NSZeroRect];
    c.wantsLayer = YES;
    c.layer.backgroundColor = [[NSColor blackColor] CGColor];
    c.layer.masksToBounds = YES;
    c.hidden = YES;
    c.autoresizingMask = NSViewNotSizable;
    return c;
}

// 远端容器：始终保持在其他内容之下（本地预览容器在其上方）
NSView* ensureRemoteContainer(V9VideoWindowState* s)
{
    NSView* root = s->rootView;
    if (!root) {
        return nil;
    }
    if (!s->remoteContainer) {
        s->remoteContainer = makeContainer();
    }
    NSView* c = s->remoteContainer;
    if (c.superview != root) {
        [c removeFromSuperview];
        if (root.subviews.count > 0) {
            [root addSubview:c positioned:NSWindowBelow relativeTo:root.subviews.firstObject];
        } else {
            [root addSubview:c];
        }
    }
    return c;
}

// 本地预览容器：始终保持最上层
NSView* ensureLocalContainer(V9VideoWindowState* s)
{
    NSView* root = s->rootView;
    if (!root) {
        return nil;
    }
    if (!s->localContainer) {
        s->localContainer = makeContainer();
    }
    NSView* c = s->localContainer;
    if (c.superview != root) {
        [c removeFromSuperview];
        [root addSubview:c];
    } else if (s->remoteContainer && s->remoteContainer.superview == root) {
        NSArray<NSView*>* subs = root.subviews;
        NSUInteger localIdx = [subs indexOfObjectIdenticalTo:c];
        NSUInteger remoteIdx = [subs indexOfObjectIdenticalTo:s->remoteContainer];
        if (localIdx != NSNotFound && remoteIdx != NSNotFound && localIdx < remoteIdx) {
            [root addSubview:c positioned:NSWindowAbove relativeTo:s->remoteContainer];
        }
    }
    return c;
}

// 在容器内按 aspect 居中等比缩放（letterbox，余量由黑色容器背景填充）；
// mirror 为真时水平镜像（本地自拍预览）
void syncContainerSubviews(NSView* container, CGFloat aspect, BOOL mirror)
{
    if (!container) {
        return;
    }
    const NSRect b = container.bounds;
    NSRect fit = b;
    if (aspect > 0 && b.size.width > 0 && b.size.height > 0) {
        if (b.size.width / b.size.height > aspect) {
            fit.size.width = b.size.height * aspect;
        } else {
            fit.size.height = b.size.width / aspect;
        }
        fit.origin.x = b.origin.x + (b.size.width - fit.size.width) / 2;
        fit.origin.y = b.origin.y + (b.size.height - fit.size.height) / 2;
    }
    for (NSView* sub in container.subviews) {
        sub.autoresizingMask = NSViewNotSizable;
        sub.frame = fit;
        sub.wantsLayer = YES;
        CALayer* layer = sub.layer;
        if (layer) {
            // AppKit 管理的 layer 锚点可能是 (0,0) 或 (0.5,0.5)，镜像需绕中心翻转
            const CGFloat w = fit.size.width;
            const BOOL centered = layer.anchorPoint.x > 0.25;
            if (mirror) {
                layer.affineTransform = centered ? CGAffineTransformMakeScale(-1, 1)
                                                 : CGAffineTransformMake(-1, 0, 0, 1, w, 0);
            } else {
                layer.affineTransform = CGAffineTransformIdentity;
            }
        }
    }
}

void applyFrame(V9VideoWindowState* s, BOOL local)
{
    NSView* root = s->rootView;
    NSView* c = local ? s->localContainer : s->remoteContainer;
    if (!root || !c || c.superview != root) {
        return;
    }
    const CGFloat x = local ? s->localX : s->remoteX;
    const CGFloat y = local ? s->localY : s->remoteY;
    const CGFloat w = local ? s->localW : s->remoteW;
    const CGFloat h = local ? s->localH : s->remoteH;
    const BOOL visible = local ? s->localVisible : s->remoteVisible;
    if (w <= 0 || h <= 0) {
        c.hidden = YES;
        return;
    }
    const CGFloat rootH = root.bounds.size.height;
    const CGFloat originY = root.isFlipped ? y : (rootH - y - h);
    [c setFrame:NSMakeRect(x, originY, w, h)];
    c.hidden = !visible;
    if (visible) {
        syncContainerSubviews(c, local ? s->localAspect : s->remoteAspect, local);
    }
}

void applyCornerRadius(V9VideoWindowState* s, BOOL local)
{
    NSView* c = local ? s->localContainer : s->remoteContainer;
    if (!c) {
        return;
    }
    const CGFloat radius = local ? s->localCornerRadius : s->remoteCornerRadius;
    c.wantsLayer = YES;
    c.layer.cornerRadius = radius;
    c.layer.masksToBounds = YES;
}

} // namespace

class VideoWindowBridge::Impl
{
public:
    void* state = nullptr;
};

VideoWindowBridge::VideoWindowBridge(QObject* parent)
    : QObject(parent)
    , m_impl(std::make_unique<Impl>())
{
    V9VideoWindowState* s = [[V9VideoWindowState alloc] init];
    m_impl->state = (__bridge_retained void*)s;
}

VideoWindowBridge::~VideoWindowBridge()
{
    if (m_impl && m_impl->state) {
        V9VideoWindowState* s = (__bridge_transfer V9VideoWindowState*)m_impl->state;
        m_impl->state = nullptr;
        v9RunOnMain(^{
            [s->remoteContainer removeFromSuperview];
            [s->localContainer removeFromSuperview];
            if (s->remoteRenderView) {
                [s->remoteRenderView removeFromSuperview];
            }
            if (s->remoteSourceWindow) {
                [s->remoteSourceWindow orderOut:nil];
            }
            if (s->localRenderView) {
                [s->localRenderView removeFromSuperview];
            }
            if (s->localSourceWindow) {
                [s->localSourceWindow orderOut:nil];
            }
        });
    }
}

VideoWindowBridge& VideoWindowBridge::instance()
{
    static VideoWindowBridge inst;
    return inst;
}

void VideoWindowBridge::setRootView(quintptr viewHandle)
{
    V9VideoWindowState* s = (__bridge V9VideoWindowState*)m_impl->state;
    v9RunOnMain(^{
        NSView* newRoot = nil;
        if (viewHandle != 0) {
            NSObject* obj = (__bridge NSObject*)(void*)viewHandle;
            if ([obj isKindOfClass:[NSWindow class]]) {
                newRoot = ((NSWindow*)obj).contentView;
            } else if ([obj isKindOfClass:[NSView class]]) {
                newRoot = (NSView*)obj;
            }
        }
        if (newRoot == s->rootView) {
            return;
        }
        [s->remoteContainer removeFromSuperview];
        [s->localContainer removeFromSuperview];
        s->rootView = newRoot;
        if (newRoot) {
            if (s->remoteContainer) {
                ensureRemoteContainer(s);
                applyFrame(s, NO);
            }
            if (s->localContainer) {
                ensureLocalContainer(s);
                applyFrame(s, YES);
            }
        }
    });
}

quintptr VideoWindowBridge::localContainerView()
{
    V9VideoWindowState* s = (__bridge V9VideoWindowState*)m_impl->state;
    __block quintptr result = 0;
    v9RunOnMain(^{
        NSView* c = ensureLocalContainer(s);
        if (c) {
            applyCornerRadius(s, YES);
            applyFrame(s, YES);
            result = (quintptr)(__bridge void*)c;
        }
    });
    return result;
}

void VideoWindowBridge::clearLocalSurface()
{
    V9VideoWindowState* s = (__bridge V9VideoWindowState*)m_impl->state;
    v9RunOnMain(^{
        if (s->localRenderView && s->localRenderView.superview == s->localContainer) {
            [s->localRenderView removeFromSuperview];
        }
        s->localRenderView = nil;
        if (s->localSourceWindow) {
            [s->localSourceWindow orderOut:nil];
            s->localSourceWindow = nil;
        }
        NSView* c = s->localContainer;
        if (!c) {
            return;
        }
        for (NSView* sub in [c.subviews copy]) {
            [sub removeFromSuperview];
        }
        c.hidden = YES;
    });
}

bool VideoWindowBridge::attachRemoteWindow(quintptr hwnd)
{
    if (hwnd == 0) {
        return false;
    }
    V9VideoWindowState* s = (__bridge V9VideoWindowState*)m_impl->state;
    __block BOOL ok = NO;
    v9RunOnMain(^{
        NSObject* obj = (__bridge NSObject*)(void*)hwnd;
        NSView* searchRoot = nil;
        NSWindow* sourceWindow = nil;
        if ([obj isKindOfClass:[NSWindow class]]) {
            sourceWindow = (NSWindow*)obj;
            searchRoot = sourceWindow.contentView;
        } else if ([obj isKindOfClass:[NSView class]]) {
            searchRoot = (NSView*)obj;
        }
        if (!searchRoot) {
            return;
        }
        NSView* renderView = findMetalView(searchRoot);
        if (!renderView) {
            return;
        }
        NSView* container = ensureRemoteContainer(s);
        if (!container) {
            return;
        }
        if (s->remoteRenderView == renderView && renderView.superview == container) {
            applyCornerRadius(s, NO);
            applyFrame(s, NO);
            ok = YES;
            return;
        }
        // 清理旧的嵌入视图 / 旧来源窗口（hold/unhold 重建流后会换新窗口）
        if (s->remoteRenderView && s->remoteRenderView != renderView
            && s->remoteRenderView.superview == container) {
            [s->remoteRenderView removeFromSuperview];
        }
        if (s->remoteSourceWindow && s->remoteSourceWindow != sourceWindow) {
            [s->remoteSourceWindow orderOut:nil];
        }
        [renderView removeFromSuperview];
        renderView.hidden = NO;
        [container addSubview:renderView];
        s->remoteRenderView = renderView;
        s->remoteSourceWindow = sourceWindow;
        // 隐藏 PJSIP 自动创建的独立窗口，只保留内嵌画面
        if (sourceWindow && sourceWindow != container.window) {
            [sourceWindow orderOut:nil];
        }
        applyCornerRadius(s, NO);
        applyFrame(s, NO);
        ok = YES;
    });
    return ok == YES;
}

void VideoWindowBridge::detachRemoteWindow()
{
    V9VideoWindowState* s = (__bridge V9VideoWindowState*)m_impl->state;
    v9RunOnMain(^{
        if (s->remoteRenderView && s->remoteRenderView.superview == s->remoteContainer) {
            [s->remoteRenderView removeFromSuperview];
        }
        s->remoteRenderView = nil;
        if (s->remoteSourceWindow) {
            [s->remoteSourceWindow orderOut:nil];
            s->remoteSourceWindow = nil;
        }
        NSView* c = s->remoteContainer;
        if (!c) {
            return;
        }
        for (NSView* sub in [c.subviews copy]) {
            [sub removeFromSuperview];
        }
        c.hidden = YES;
    });
}

bool VideoWindowBridge::isRemoteAttached()
{
    V9VideoWindowState* s = (__bridge V9VideoWindowState*)m_impl->state;
    __block BOOL attached = NO;
    v9RunOnMain(^{
        attached = (s->remoteRenderView != nil
                    && s->remoteContainer != nil
                    && s->remoteRenderView.superview == s->remoteContainer);
    });
    return attached == YES;
}

bool VideoWindowBridge::attachLocalWindow(quintptr hwnd)
{
    if (hwnd == 0) {
        return false;
    }
    V9VideoWindowState* s = (__bridge V9VideoWindowState*)m_impl->state;
    __block BOOL ok = NO;
    v9RunOnMain(^{
        NSObject* obj = (__bridge NSObject*)(void*)hwnd;
        NSView* searchRoot = nil;
        NSWindow* sourceWindow = nil;
        if ([obj isKindOfClass:[NSWindow class]]) {
            sourceWindow = (NSWindow*)obj;
            searchRoot = sourceWindow.contentView;
        } else if ([obj isKindOfClass:[NSView class]]) {
            searchRoot = (NSView*)obj;
        }
        if (!searchRoot) {
            return;
        }
        NSView* renderView = findMetalView(searchRoot);
        if (!renderView) {
            return;
        }
        NSView* container = ensureLocalContainer(s);
        if (!container) {
            return;
        }
        if (s->localRenderView == renderView && renderView.superview == container) {
            applyCornerRadius(s, YES);
            applyFrame(s, YES);
            ok = YES;
            return;
        }
        // 清理旧的嵌入视图 / 旧来源窗口（切换摄像头或重建预览后会换新窗口）
        if (s->localRenderView && s->localRenderView != renderView
            && s->localRenderView.superview == container) {
            [s->localRenderView removeFromSuperview];
        }
        if (s->localSourceWindow && s->localSourceWindow != sourceWindow) {
            [s->localSourceWindow orderOut:nil];
        }
        [renderView removeFromSuperview];
        renderView.hidden = NO;
        [container addSubview:renderView];
        s->localRenderView = renderView;
        s->localSourceWindow = sourceWindow;
        // 隐藏 PJSIP 自建的独立预览窗口，只保留内嵌画面
        if (sourceWindow && sourceWindow != container.window) {
            [sourceWindow orderOut:nil];
        }
        applyCornerRadius(s, YES);
        applyFrame(s, YES);
        ok = YES;
    });
    return ok == YES;
}

void VideoWindowBridge::detachLocalWindow()
{
    V9VideoWindowState* s = (__bridge V9VideoWindowState*)m_impl->state;
    v9RunOnMain(^{
        if (s->localRenderView && s->localRenderView.superview == s->localContainer) {
            [s->localRenderView removeFromSuperview];
        }
        s->localRenderView = nil;
        if (s->localSourceWindow) {
            [s->localSourceWindow orderOut:nil];
            s->localSourceWindow = nil;
        }
        NSView* c = s->localContainer;
        if (!c) {
            return;
        }
        for (NSView* sub in [c.subviews copy]) {
            [sub removeFromSuperview];
        }
        c.hidden = YES;
    });
}

bool VideoWindowBridge::isLocalAttached()
{
    V9VideoWindowState* s = (__bridge V9VideoWindowState*)m_impl->state;
    __block BOOL attached = NO;
    v9RunOnMain(^{
        attached = (s->localRenderView != nil
                    && s->localContainer != nil
                    && s->localRenderView.superview == s->localContainer);
    });
    return attached == YES;
}

void VideoWindowBridge::setRemoteGeometry(int x, int y, int width, int height)
{
    V9VideoWindowState* s = (__bridge V9VideoWindowState*)m_impl->state;
    v9RunOnMain(^{
        s->remoteX = x;
        s->remoteY = y;
        s->remoteW = width;
        s->remoteH = height;
        if (s->rootView) {
            ensureRemoteContainer(s);
        }
        applyFrame(s, NO);
    });
}

void VideoWindowBridge::setRemoteVisible(bool visible)
{
    V9VideoWindowState* s = (__bridge V9VideoWindowState*)m_impl->state;
    v9RunOnMain(^{
        s->remoteVisible = visible ? YES : NO;
        if (s->rootView) {
            ensureRemoteContainer(s);
        }
        applyFrame(s, NO);
    });
}

void VideoWindowBridge::setRemoteCornerRadius(int radius)
{
    V9VideoWindowState* s = (__bridge V9VideoWindowState*)m_impl->state;
    v9RunOnMain(^{
        s->remoteCornerRadius = radius;
        applyCornerRadius(s, NO);
    });
}

void VideoWindowBridge::setLocalGeometry(int x, int y, int width, int height)
{
    V9VideoWindowState* s = (__bridge V9VideoWindowState*)m_impl->state;
    v9RunOnMain(^{
        s->localX = x;
        s->localY = y;
        s->localW = width;
        s->localH = height;
        if (s->rootView) {
            ensureLocalContainer(s);
        }
        applyFrame(s, YES);
    });
}

void VideoWindowBridge::setLocalVisible(bool visible)
{
    V9VideoWindowState* s = (__bridge V9VideoWindowState*)m_impl->state;
    v9RunOnMain(^{
        s->localVisible = visible ? YES : NO;
        if (s->rootView) {
            ensureLocalContainer(s);
        }
        applyFrame(s, YES);
    });
}

void VideoWindowBridge::setRemoteVideoSize(int width, int height)
{
    V9VideoWindowState* s = (__bridge V9VideoWindowState*)m_impl->state;
    v9RunOnMain(^{
        s->remoteAspect = (width > 0 && height > 0) ? (CGFloat)width / height : 0;
        applyFrame(s, NO);
    });
}

void VideoWindowBridge::setLocalVideoSize(int width, int height)
{
    V9VideoWindowState* s = (__bridge V9VideoWindowState*)m_impl->state;
    v9RunOnMain(^{
        s->localAspect = (width > 0 && height > 0) ? (CGFloat)width / height : 0;
        applyFrame(s, YES);
    });
}

void VideoWindowBridge::setLocalCornerRadius(int radius)
{
    V9VideoWindowState* s = (__bridge V9VideoWindowState*)m_impl->state;
    v9RunOnMain(^{
        s->localCornerRadius = radius;
        applyCornerRadius(s, YES);
    });
}
