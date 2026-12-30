#include "VideoWindowBridge.h"

// 非 macOS 平台（如 Windows）的占位实现：视频窗口仍由 PJSIP 自行建窗显示，
// 仅不提供嵌入 Qt 窗口的能力。

namespace {
class StubImpl
{
};
}

class VideoWindowBridge::Impl
{
public:
    StubImpl state;
};

VideoWindowBridge::VideoWindowBridge(QObject* parent)
    : QObject(parent)
    , m_impl(std::make_unique<Impl>())
{
}

VideoWindowBridge::~VideoWindowBridge() = default;

VideoWindowBridge& VideoWindowBridge::instance()
{
    static VideoWindowBridge inst;
    return inst;
}

void VideoWindowBridge::requestMediaPermissions() {}
void VideoWindowBridge::setRootView(quintptr) {}
quintptr VideoWindowBridge::localContainerView() { return 0; }
void VideoWindowBridge::clearLocalSurface() {}
bool VideoWindowBridge::attachRemoteWindow(quintptr) { return false; }
void VideoWindowBridge::detachRemoteWindow() {}
bool VideoWindowBridge::isRemoteAttached() { return false; }
bool VideoWindowBridge::attachLocalWindow(quintptr) { return false; }
void VideoWindowBridge::detachLocalWindow() {}
bool VideoWindowBridge::isLocalAttached() { return false; }
void VideoWindowBridge::setRemoteGeometry(int, int, int, int) {}
void VideoWindowBridge::setRemoteVisible(bool) {}
void VideoWindowBridge::setRemoteCornerRadius(int) {}
void VideoWindowBridge::setLocalGeometry(int, int, int, int) {}
void VideoWindowBridge::setLocalVisible(bool) {}
void VideoWindowBridge::setLocalCornerRadius(int) {}
void VideoWindowBridge::setRemoteVideoSize(int, int) {}
void VideoWindowBridge::setLocalVideoSize(int, int) {}
