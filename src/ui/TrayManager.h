#pragma once

#include <QObject>
#include <QPointer>
#include <QSystemTrayIcon>
#include <QMenu>

class QQuickWindow;

/**
 * @brief 系统托盘管理器
 *
 * 管理 macOS 菜单栏托盘图标，关闭窗口后程序继续在后台运行，
 * 用户可通过托盘图标重新打开窗口或退出程序。
 */
class TrayManager : public QObject
{
    Q_OBJECT

public:
    explicit TrayManager(QObject* parent = nullptr);
    ~TrayManager() override;

    /// 绑定主窗口（在 QML 加载完成后调用一次）
    void setMainWindow(QQuickWindow* window);

    /// 显示主窗口（前台激活）
    Q_INVOKABLE void showWindow();

    /// 隐藏主窗口（窗口仍在内存中，不退出）
    Q_INVOKABLE void hideWindow();

    /// 退出应用程序
    Q_INVOKABLE void quit();

signals:
    void showRequested();
    void quitRequested();

private:
    void setupTrayIcon();
    void onTrayActivated(QSystemTrayIcon::ActivationReason reason);

    QQuickWindow*    m_window   = nullptr;
    QSystemTrayIcon* m_trayIcon = nullptr;
    QMenu*           m_trayMenu = nullptr;
};
