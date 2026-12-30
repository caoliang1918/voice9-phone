#pragma once

#include <QObject>
#include <memory>

/**
 * @brief 原生视频窗口桥：把 PJSIP（Metal 渲染器 / AVFoundation 摄像头）画面嵌入 Qt Quick 窗口
 *
 * PJSIP 的视频输出是原生视图：远端视频与本地预览均由 Metal 渲染器创建独立 NSWindow + MTKView。
 * 本类负责：
 *  - 在主窗口根视图上维护“远端视频”与“本地预览”两个容器层（本地始终在远端之上）；
 *  - 把 PJSIP 自动创建的窗口中的 MTKView 提取出来，分别嵌入远端容器 / 本地容器；
 *  - 几何 / 可见性 / 圆角由 QML 侧换算好坐标后下发。
 *
 * 注意：本地预览不使用 pjsua_vid_preview_start 的 OUTPUT_WINDOW 参数，因为 PJSIP 2.17
 * Metal 渲染器 metal_init_view 中会把 window 字段覆写为 MTKView 自身导致
 * “Cannot add view as subview of itself” 崩溃；改为预览自建窗口后由本类提取嵌入。
 *
 * 所有方法可在任意线程调用（内部同步到主线程执行）；非 macOS 平台为空实现。
 */
class VideoWindowBridge : public QObject
{
    Q_OBJECT

public:
    explicit VideoWindowBridge(QObject* parent = nullptr);
    ~VideoWindowBridge() override;

    static VideoWindowBridge& instance();

    /**
     * @brief 主动触发 macOS 麦克风/摄像头权限申请弹窗
     *
     * macOS 默认在应用首次实际访问采集设备（如开始通话）时才弹权限框；本方法在启动
     * 阶段提前调用 AVFoundation 的 requestAccessForMediaType，使权限弹窗在安装后首次
     * 打开时即出现。仅 macOS 生效，其它平台为空实现。
     */
    static void requestMediaPermissions();

    /**
     * @brief 设置宿主窗口句柄（macOS: QQuickWindow::winId() 返回的 NSView*，兼容 NSWindow*）
     */
    Q_INVOKABLE void setRootView(quintptr viewHandle);

    /**
     * @brief 获取本地预览容器的原生句柄（懒创建）；返回 0 表示平台不支持
     */
    Q_INVOKABLE quintptr localContainerView();

    /**
     * @brief 清空本地预览容器内的所有子视图
     */
    Q_INVOKABLE void clearLocalSurface();

    /**
     * @brief 将 PJSIP 远端视频窗口（NSWindow* 或 NSView*）内的渲染视图嵌入远端容器
     * @return 是否成功找到并嵌入渲染视图
     */
    Q_INVOKABLE bool attachRemoteWindow(quintptr hwnd);

    /**
     * @brief 解除远端渲染视图的嵌入（隐藏容器并移除子视图）
     */
    Q_INVOKABLE void detachRemoteWindow();

    /**
     * @brief 远端渲染视图当前是否仍附着在远端容器上
     */
    Q_INVOKABLE bool isRemoteAttached();

    /**
     * @brief 将 PJSIP 本地预览窗口（NSWindow* 或 NSView*）内的渲染视图嵌入本地预览容器
     * @return 是否成功找到并嵌入渲染视图
     */
    Q_INVOKABLE bool attachLocalWindow(quintptr hwnd);

    /**
     * @brief 解除本地预览视图的嵌入（隐藏容器并移除子视图）
     */
    Q_INVOKABLE void detachLocalWindow();

    /**
     * @brief 本地预览视图当前是否仍附着在本地容器上
     */
    Q_INVOKABLE bool isLocalAttached();

    Q_INVOKABLE void setRemoteGeometry(int x, int y, int width, int height);
    Q_INVOKABLE void setRemoteVisible(bool visible);
    Q_INVOKABLE void setRemoteCornerRadius(int radius);

    Q_INVOKABLE void setLocalGeometry(int x, int y, int width, int height);
    Q_INVOKABLE void setLocalVisible(bool visible);
    Q_INVOKABLE void setLocalCornerRadius(int radius);

    /**
     * @brief 设置视频真实分辨率，用于 aspect-fit（PJSIP Metal 渲染器会把画面拉伸铺满视图，
     *        需由本桥按比例居中缩放）。传入 <=0 表示未知，退化为铺满容器
     */
    Q_INVOKABLE void setRemoteVideoSize(int width, int height);
    Q_INVOKABLE void setLocalVideoSize(int width, int height);

private:
    class Impl;
    std::unique_ptr<Impl> m_impl;
};
