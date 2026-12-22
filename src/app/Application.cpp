#include "Application.h"
#include "net/ApiServer.h"
#include "ui/TrayManager.h"
#include "utils/Logger.h"
#include "utils/StorageManager.h"
#include "ui/models/CallHistoryModel.h"
#include "media/VideoWindowBridge.h"

#include <QSortFilterProxyModel>
#include "ui/models/ContactsModel.h"

#include <QQmlContext>

namespace {
// 本地 HTTP API 服务监听端口（注册/状态查询接口）
constexpr quint16 kApiServerPort = 5070;
}

Application::Application(QObject* parent)
    : QObject(parent)
{
}

Application::~Application()
{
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

    // 启动时清理超过保留天数的录音（0 = 不限制，由 cleanupRecordings 内部处理）
    StorageManager::cleanupRecordings(AppConfig::instance().recordingKeepDays());

    // 将 Qt 资源中的铃声文件复制到存储目录（不覆盖已有文件）
    StorageManager::copyBundledSounds();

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

    // 5. 初始化媒体设备
    AudioDeviceManager::instance().initialize();
    VideoDeviceManager::instance().initialize();

    // 6. 启动本地 HTTP API 服务（外部接口触发 SIP 注册/查询状态）
    m_apiServer = std::make_unique<ApiServer>(this, this);
    if (!m_apiServer->listen(kApiServerPort)) {
        LOG_WARNING("API server not started, port " + QString::number(kApiServerPort) +
                    " may be occupied");
    }

    // 7. 初始化系统托盘管理器
    m_trayManager = std::make_unique<TrayManager>(this);

    // 8. 建立信号连接（必须在所有组件初始化之后）
    setupConnections();

    m_initialized = true;
    LOG_INFO("Application initialized successfully");

    // 8. 从配置加载全部账号并逐个注册（旧单账号配置会自动迁移为账号列表）
    AccountManager::instance().loadFromConfig();

    return true;
}

void Application::registerQmlTypes(QQmlApplicationEngine& engine)
{
    // 注册上下文属性
    engine.rootContext()->setContextProperty("app", &Application::instance());
    engine.rootContext()->setContextProperty("callManager", &CallManager::instance());
    engine.rootContext()->setContextProperty("appConfig", &AppConfig::instance());
    engine.rootContext()->setContextProperty("accountManager", &AccountManager::instance());
    engine.rootContext()->setContextProperty("audioDeviceManager", &AudioDeviceManager::instance());
    engine.rootContext()->setContextProperty("videoDeviceManager", &VideoDeviceManager::instance());
    engine.rootContext()->setContextProperty("mediaController", &MediaController::instance());
    engine.rootContext()->setContextProperty("videoBridge", &VideoWindowBridge::instance());
    engine.rootContext()->setContextProperty("trayManager", m_trayManager.get());

    // 注册模型
    auto* historyModel = new CallHistoryModel(this);
    engine.rootContext()->setContextProperty("callHistoryModel", historyModel);

    auto* contactsModel = new ContactsModel(this);
    engine.rootContext()->setContextProperty("contactsModel", contactsModel);

    // 联系人页使用的排序 + 搜索代理（按首字母分组排序，名称/号码模糊匹配）；
    // 拨号页/通话记录的姓名匹配仍直接使用未过滤的 contactsModel
    auto* contactsProxy = new QSortFilterProxyModel(this);
    contactsProxy->setSourceModel(contactsModel);
    contactsProxy->setSortRole(ContactsModel::SortKeyRole);
    contactsProxy->setSortLocaleAware(false);  // 按字符编码排序，保证 "#" 组在最后
    contactsProxy->setSortCaseSensitivity(Qt::CaseInsensitive);
    contactsProxy->setFilterRole(ContactsModel::SearchRole);
    contactsProxy->setFilterCaseSensitivity(Qt::CaseInsensitive);
    contactsProxy->setDynamicSortFilter(true);
    contactsProxy->sort(0);
    engine.rootContext()->setContextProperty("contactsProxy", contactsProxy);

    // 连接 CallManager 信号到模型更新
    QObject::connect(&CallManager::instance(), &CallManager::callHistoryChanged, [historyModel]() {
        historyModel->refresh();
    });
    CallManager::instance().loadCallHistory();
}

SipAccount* Application::account() const
{
    // 多账号模式下，状态栏等处展示默认账号（列表为空返回 nullptr）
    return AccountManager::instance().defaultAccount();
}

void Application::registerSipAccount()
{
    // 兼容旧接口：重新注册默认账号
    SipAccount* acc = AccountManager::instance().defaultAccount();
    if (acc) {
        acc->configure(acc->server(), acc->username(), acc->password(),
                       acc->transport(), acc->displayName());
    } else {
        LOG_WARNING("No SIP account to register");
    }
}

void Application::unregisterSipAccount()
{
    // 兼容旧接口：注销默认账号
    if (SipAccount* acc = AccountManager::instance().defaultAccount()) {
        acc->unregister();
    }
}

bool Application::sipRegistered() const
{
    return AccountManager::instance().anyRegistered();
}

int Application::sipRegState() const
{
    SipAccount* acc = account();
    return acc ? static_cast<int>(acc->regState())
               : static_cast<int>(SipAccount::RegState::Unregistered);
}

QString Application::sipRegStateText() const
{
    SipAccount* acc = account();
    return acc ? acc->regStateText() : QStringLiteral("Unregistered");
}

void Application::setupConnections()
{
    // 托盘退出 → 清理 SIP 后退出
    QObject::connect(m_trayManager.get(), &TrayManager::quitRequested, [this]() {
        LOG_INFO("Quit requested from tray, shutting down...");
    });

    // 任一账号注册状态变化 → 汇总属性刷新（account 属性指向默认账号，一并通知）
    QObject::connect(&AccountManager::instance(), &AccountManager::accountRegStateChanged,
                     [this]() {
        emit sipRegisteredChanged();
    });

    // 默认外呼账号切换 → account 属性指向新默认账号，
    // 用同一个信号通知（account 的 NOTIFY 是 sipRegisteredChanged）
    QObject::connect(&AccountManager::instance(), &AccountManager::defaultAccountIdChanged,
                     [this]() {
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
    auto reconfigureCodecs = [this]() {
        SipEndpoint::instance().configureCodecs(
            AppConfig::instance().enableG729(),
            AppConfig::instance().enableH264()
        );
    };
    QObject::connect(&AppConfig::instance(), &AppConfig::enableG729Changed, reconfigureCodecs);
    QObject::connect(&AppConfig::instance(), &AppConfig::enableH264Changed, reconfigureCodecs);
    QObject::connect(&AppConfig::instance(), &AppConfig::uploadBandwidthChanged, reconfigureCodecs);
}

TrayManager* Application::trayManager() const
{
    return m_trayManager.get();
}
