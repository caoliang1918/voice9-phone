#include "Application.h"
#include "net/ApiServer.h"
#include "utils/Logger.h"
#include "utils/StorageManager.h"
#include "ui/models/CallHistoryModel.h"
#include "ui/models/ContactsModel.h"

#include <QQmlContext>

namespace {
// 本地 HTTP API 服务监听端口（注册/状态查询接口）
constexpr quint16 kApiServerPort = 8080;
}

Application::Application(QObject* parent)
    : QObject(parent)
{
}

Application::~Application()
{
    if (m_account) {
        m_account->unregister();
    }
    SipEndpoint::instance().shutdown();
}

Application& Application::instance()
{
    static Application inst;
    return inst;
}

bool Application::initialize()
{
    if (m_initialized) {
        return true;
    }

    LOG_INFO("Initializing SIP Phone application...");

    // 1. 初始化日志
    Logger::instance().init();

    // 启动时清理超过保留期的录音（30 天）
    StorageManager::cleanupRecordings(30);

    // 2. 加载配置
    AppConfig::instance().load();

    // 3. 初始化 PJSIP
    if (!SipEndpoint::instance().initialize()) {
        LOG_ERROR("Failed to initialize PJSIP endpoint");
        emit initializationFailed("SIP stack initialization failed");
        return false;
    }

    // 4. 配置编解码器
    SipEndpoint::instance().configureCodecs(
        AppConfig::instance().enableG729(),
        AppConfig::instance().enableH264()
    );

    // 5. 创建 SIP 账户
    m_account = std::make_unique<SipAccount>(this);

    // 6. 设置 CallManager 的账户引用
    CallManager::instance().setAccount(m_account.get());

    // 7. 初始化媒体设备
    AudioDeviceManager::instance().initialize();
    VideoDeviceManager::instance().initialize();

    // 8. 建立信号连接
    setupConnections();

    // 9. 启动本地 HTTP API 服务（外部接口触发 SIP 注册/查询状态）
    m_apiServer = std::make_unique<ApiServer>(this, this);
    if (!m_apiServer->listen(kApiServerPort)) {
        LOG_WARNING("API server not started, port " + QString::number(kApiServerPort) +
                    " may be occupied");
    }

    m_initialized = true;
    LOG_INFO("Application initialized successfully");

    // 10. 如果配置了 SIP 账户信息，自动注册
    if (!AppConfig::instance().sipServer().isEmpty() &&
        !AppConfig::instance().sipUsername().isEmpty()) {
        registerSipAccount();
    }

    return true;
}

void Application::registerQmlTypes(QQmlApplicationEngine& engine)
{
    // 注册上下文属性
    engine.rootContext()->setContextProperty("app", &Application::instance());
    engine.rootContext()->setContextProperty("callManager", &CallManager::instance());
    engine.rootContext()->setContextProperty("appConfig", &AppConfig::instance());
    engine.rootContext()->setContextProperty("audioDeviceManager", &AudioDeviceManager::instance());
    engine.rootContext()->setContextProperty("videoDeviceManager", &VideoDeviceManager::instance());
    engine.rootContext()->setContextProperty("mediaController", &MediaController::instance());

    // 注册模型
    auto* historyModel = new CallHistoryModel(this);
    engine.rootContext()->setContextProperty("callHistoryModel", historyModel);

    auto* contactsModel = new ContactsModel(this);
    engine.rootContext()->setContextProperty("contactsModel", contactsModel);

    // 连接 CallManager 信号到模型更新
    QObject::connect(&CallManager::instance(), &CallManager::callHistoryChanged, [historyModel]() {
        historyModel->refresh();
    });
}

void Application::registerSipAccount()
{
    if (!m_account) {
        LOG_ERROR("No SIP account object");
        return;
    }

    AppConfig& cfg = AppConfig::instance();

    if (cfg.sipServer().isEmpty() || cfg.sipUsername().isEmpty()) {
        LOG_WARNING("SIP account not fully configured");
        return;
    }

    bool ok = m_account->configure(
        cfg.sipServer(),
        cfg.sipUsername(),
        cfg.sipPassword(),
        cfg.transport(),
        cfg.sipDisplayName()
    );

    if (!ok) {
        LOG_ERROR("Failed to register SIP account");
    }
}

void Application::unregisterSipAccount()
{
    if (m_account) {
        m_account->unregister();
    }
}

bool Application::sipRegistered() const
{
    return m_account && m_account->regState() == SipAccount::RegState::Registered;
}

int Application::sipRegState() const
{
    if (!m_account) {
        return static_cast<int>(SipAccount::RegState::Unregistered);
    }
    return static_cast<int>(m_account->regState());
}

QString Application::sipRegStateText() const
{
    return m_account ? m_account->regStateText() : QStringLiteral("Unregistered");
}

void Application::setupConnections()
{
    // SIP 注册状态变化
    QObject::connect(m_account.get(), &SipAccount::regStateChanged, [this]() {
        emit sipRegisteredChanged();
    });

    // 来电
    QObject::connect(&CallManager::instance(), &CallManager::incomingCallReceived,
                     [](const QString& number, const QString& name) {
        LOG_INFO("Incoming call from: " + number + " (" + name + ")");
    });

    // 通话结束
    QObject::connect(&CallManager::instance(), &CallManager::callEnded,
                     [](const QString& number, int duration) {
        LOG_INFO("Call ended with " + number + ", duration: " + QString::number(duration) + "s");
    });

    // 配置变化时重新配置编解码器
    QObject::connect(&AppConfig::instance(), &AppConfig::enableG729Changed, [this]() {
        SipEndpoint::instance().configureCodecs(
            AppConfig::instance().enableG729(),
            AppConfig::instance().enableH264()
        );
    });
}
