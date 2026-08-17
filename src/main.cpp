#include <QApplication>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QIcon>

#include "app/Application.h"
#include "utils/Logger.h"

int main(int argc, char *argv[])
{
    // 设置高 DPI 支持
    QApplication::setHighDpiScaleFactorRoundingPolicy(
        Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);

    QApplication app(argc, argv);
    app.setApplicationName("Voice9 Phone");
    app.setApplicationVersion("1.0.0");
    app.setOrganizationName("Voice9Phone");
    app.setOrganizationDomain("voice9.phone");

    // 设置 Material 风格
    QQuickStyle::setStyle("Material");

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

    return app.exec();
}
