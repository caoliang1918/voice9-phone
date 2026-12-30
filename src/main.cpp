#include <QApplication>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QIcon>

#include "app/Application.h"
#include "media/VideoWindowBridge.h"
#include "ui/TrayManager.h"
#include "utils/Logger.h"

// 版本号单一数据源：由 CMake 的 project(VERSION) 经 VOICE9_VERSION 宏传入；
// 未经 CMake 构建时（如 IDE 静态分析）回退到默认值
#ifndef VOICE9_VERSION
#define VOICE9_VERSION "1.1.0"
#endif

int main(int argc, char *argv[])
{
    // 设置高 DPI 支持
    QApplication::setHighDpiScaleFactorRoundingPolicy(
        Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);

    QApplication app(argc, argv);
    app.setApplicationName("Voice9 Phone");
    app.setApplicationVersion(VOICE9_VERSION);
    app.setOrganizationName("Voice9Phone");
    app.setOrganizationDomain("voice9.phone");

    // 设置应用图标（窗口标题栏、任务栏、系统托盘统一使用）
    // 注意：macOS 上应用/Dock/关于面板图标由 bundle 的 AppIcon.icns (CFBundleIconFile) 提供，
    // 窗口标题栏本身不显示自定义图标。而 Qt 的 setWindowIcon 会经 QCocoa 层调用
    // QImage::toCGImage() 把 PNG 转成 CGImage，在部分新版 macOS(如 27.3.x) 上会因
    // CGColorSpace 校验触发 __CF_IS_OBJC SIGTRAP 崩溃，故 macOS 下跳过此调用。
#if !defined(Q_OS_MACOS)
    app.setWindowIcon(QIcon(":/icons/AppIcon.png"));
#endif

    // 安装后首次启动即主动申请麦克风/摄像头权限，避免推迟到实际通话时才弹窗（仅 macOS 生效）
    VideoWindowBridge::requestMediaPermissions();

    // 设置 Material 风格
    QQuickStyle::setStyle("Material");

    // 关闭窗口不退出，由系统托盘管理生命周期
    app.setQuitOnLastWindowClosed(false);

    // 初始化应用（日志、配置、PJSIP 协议栈、SIP 注册）
    Application& application = Application::instance();
    if (!application.initialize()) {
        LOG_ERROR("Application initialization failed");
    }

    // 创建 QML 引擎
    QQmlApplicationEngine engine;

    // 注册 QML 类型
    application.registerQmlTypes(engine);

    // 加载主 QML 文件（通过模块加载以保证模块内类型可解析）
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreated,
                     &app, [](QObject *obj, const QUrl &) {
        if (!obj)
            QCoreApplication::exit(-1);
    }, Qt::QueuedConnection);

    engine.loadFromModule("Voice9Phone", "App");

    // 将主窗口交给托盘管理器（关闭拦截在 QML 侧处理）
    QObject* rootObject = engine.rootObjects().first();
    if (QQuickWindow* mainWindow = qobject_cast<QQuickWindow*>(rootObject)) {
        application.trayManager()->setMainWindow(mainWindow);

        // 视频通话画面嵌入宿主：把 QQuickWindow 的 NSView 交给 VideoWindowBridge
        VideoWindowBridge::instance().setRootView(
            static_cast<quintptr>(mainWindow->winId()));

        // macOS: 点击 Dock 图标时应用变为 Active，重新显示隐藏的窗口
        QObject::connect(&app, &QGuiApplication::applicationStateChanged,
                         [mainWindow](Qt::ApplicationState state) {
            if (state == Qt::ApplicationActive && !mainWindow->isVisible()) {
                mainWindow->show();
                mainWindow->raise();
                mainWindow->requestActivate();
            }
        });
    }

    return app.exec();
}
