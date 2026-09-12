#include "TrayManager.h"

#include <QApplication>
#include <QQuickWindow>

TrayManager::TrayManager(QObject* parent)
    : QObject(parent)
{
    setupTrayIcon();
}

TrayManager::~TrayManager()
{
    delete m_trayMenu;
    delete m_trayIcon;
}

void TrayManager::setMainWindow(QQuickWindow* window)
{
    m_window = window;
}

void TrayManager::setupTrayIcon()
{
    // 托盘菜单
    m_trayMenu = new QMenu();

    QAction* showAction = m_trayMenu->addAction(QStringLiteral("Show Window"));
    connect(showAction, &QAction::triggered, this, &TrayManager::showWindow);

    m_trayMenu->addSeparator();

    QAction* quitAction = m_trayMenu->addAction(QStringLiteral("Quit"));
    connect(quitAction, &QAction::triggered, this, &TrayManager::quit);

    // 托盘图标（使用应用图标）— macOS 下不显示在菜单栏
    m_trayIcon = new QSystemTrayIcon(this);
    m_trayIcon->setIcon(QApplication::windowIcon());
    m_trayIcon->setToolTip(QStringLiteral("Voice9 Phone"));
    m_trayIcon->setContextMenu(m_trayMenu);
#ifdef Q_OS_WIN
    m_trayIcon->show();  // Windows 上显示托盘图标，关闭窗口后用户可通过托盘恢复
#endif

    connect(m_trayIcon, &QSystemTrayIcon::activated,
            this, &TrayManager::onTrayActivated);
}

void TrayManager::showWindow()
{
    if (m_window) {
        m_window->show();
        m_window->raise();
        m_window->requestActivate();
    }
    emit showRequested();
}

void TrayManager::hideWindow()
{
    if (m_window) {
        m_window->hide();
#ifdef Q_OS_WIN
        m_trayIcon->showMessage(
            QStringLiteral("Voice9 Phone"),
            QStringLiteral("\u7a97\u53e3\u5df2\u6700\u5c0f\u5316\u5230\u7cfb\u7edf\u6258\u76d8\uff0c\u53cc\u51fb\u56fe\u6807\u53ef\u6062\u590d\u7a97\u53e3"),
            QSystemTrayIcon::Information, 2000);
#endif
    }
}

void TrayManager::quit()
{
    emit quitRequested();
    QCoreApplication::quit();
}

void TrayManager::onTrayActivated(QSystemTrayIcon::ActivationReason reason)
{
    // macOS 下点击托盘图标直接显示窗口
    if (reason == QSystemTrayIcon::Trigger) {
        showWindow();
    }
}
