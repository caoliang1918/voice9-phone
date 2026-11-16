#pragma once

#include <QObject>
#include <QQmlApplicationEngine>
#include <memory>

#include "sip/SipEndpoint.h"
#include "sip/SipAccount.h"
#include "sip/AccountManager.h"
#include "sip/CallManager.h"
#include "media/AudioDeviceManager.h"
#include "media/VideoDeviceManager.h"
#include "media/MediaController.h"
#include "config/AppConfig.h"
#include "license/LicenseManager.h"

class ApiServer;
class TrayManager;

/**
 * @brief 应用主类
 *
 * 管理应用的生命周期，协调各子系统的初始化和交互。
 * 作为 QML 和 C++ 后端之间的桥梁。
 */
class Application : public QObject
{
    Q_OBJECT

    Q_PROPERTY(SipAccount*   account          READ account          NOTIFY sipRegisteredChanged)
    Q_PROPERTY(AppConfig*    config           READ config           CONSTANT)
    Q_PROPERTY(LicenseManager* license        READ license          CONSTANT)
    Q_PROPERTY(bool          sipRegistered    READ sipRegistered    NOTIFY sipRegisteredChanged)
    Q_PROPERTY(int           sipRegState      READ sipRegState      NOTIFY sipRegisteredChanged)
    Q_PROPERTY(QString       sipRegStateText  READ sipRegStateText  NOTIFY sipRegisteredChanged)

public:
    explicit Application(QObject* parent = nullptr);
    ~Application() override;

    static Application& instance();

    /**
     * @brief 初始化应用（在 QML 引擎创建之前调用）
     */
    bool initialize();

    /**
     * @brief 注册 QML 类型和上下文属性
     */
    void registerQmlTypes(QQmlApplicationEngine& engine);

    /**
     * @brief 获取系统托盘管理器
     */
    TrayManager* trayManager() const;

    /**
     * @brief 重新注册当前配置的 SIP 账号（兼容旧接口：默认账号）
     */
    Q_INVOKABLE void registerSipAccount();

    /**
     * @brief 注销 SIP 账户（兼容旧接口：默认账号）
     */
    Q_INVOKABLE void unregisterSipAccount();

    SipAccount* account() const;
    AppConfig* config() { return &AppConfig::instance(); }
    LicenseManager* license() { return &LicenseManager::instance(); }
    bool sipRegistered() const;
    int sipRegState() const;
    QString sipRegStateText() const;

signals:
    void sipRegisteredChanged();
    void initializationFailed(const QString& error);

private:
    void setupConnections();

    std::unique_ptr<ApiServer>   m_apiServer;
    std::unique_ptr<TrayManager>  m_trayManager;
    bool m_initialized = false;
};
