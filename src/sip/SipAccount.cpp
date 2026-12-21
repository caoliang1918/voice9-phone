#include "SipAccount.h"
#include "SipCall.h"
#include "SipEndpoint.h"
#include "CallManager.h"
#include "config/AppConfig.h"
#include "media/VideoDeviceManager.h"
#include "utils/Logger.h"

#include <QTimer>

SipAccount::SipAccount(QObject* parent)
    : QObject(parent)
    , pjsua2::Account()
    , m_parent(parent)
{
}

SipAccount::~SipAccount()
{
    unregister();
}

bool SipAccount::configure(const QString& server,
                           const QString& username, const QString& password,
                           const QString& transport,
                           const QString& displayName,
                           int regPeriod,
                           bool enabled)
{
    // 有活跃通话时禁止重新配置账号，避免 shutdown() 销毁 PJSIP 账号导致 onIncomingCall 回调丢失
    if (CallManager::instance().hasActiveCall()) {
        LOG_WARNING("SipAccount::configure() skipped: active call in progress");
        return false;
    }

    LOG_INFO("SipAccount::configure() called for: " + username + "@" + server);
    m_server = server;
    m_username = username;
    m_displayName = displayName.trimmed();
    m_transport = transport;
    m_regPeriod = regPeriod > 0 ? regPeriod : 300;
    m_password = password;
    m_enabled = enabled;
    emit accountInfoChanged();

    // 解析 server 中的主机和端口（格式: host 或 host:port）
    QString host = server;
    int port = 5060;
    int colonIdx = server.lastIndexOf(':');
    if (colonIdx > 0) {
        host = server.left(colonIdx);
        port = server.mid(colonIdx + 1).toInt();
    }

    try {
        // 若已有账号（重新注册场景），先注销并销毁，避免 pjsua_acc_add 断言失败
        if (this->isValid()) {
            LOG_INFO("SipAccount::configure() - shutting down existing account: " + m_sipUri);
            try {
                this->setRegistration(false);
            } catch (...) {}
            // shutdown() 会销毁 PJSIP 账号，pending INVITE 事务可能在此窗口期丢失 onIncomingCall 回调
            this->shutdown();
            LOG_INFO("SipAccount::configure() - shutdown complete, will create new account");
        }

        pjsua2::AccountConfig accConfig;

        // 构建 SIP URI（仅用于日志/状态栏显示）
        m_sipUri = QString("sip:%1@%2:%3").arg(username, host).arg(port);
        
        // 账号 ID URI 使用完整格式（带域名），确保注册正常
        if (!displayName.trimmed().isEmpty()) {
            accConfig.idUri = QString("\"%1\" <%2>")
                                  .arg(displayName.trimmed(), m_sipUri)
                                  .toStdString();
        } else {
            accConfig.idUri = m_sipUri.toStdString();
        }
        emit sipUriChanged();
        emit accountInfoChanged();

        // 构建注册服务器 URI，同时确定要绑定的传输层
        QString transportSuffix;
        pjsua2::TransportId bindTransportId = -1;
        if (transport == "TCP") {
            transportSuffix = ";transport=tcp";
            bindTransportId = SipEndpoint::instance().tcpTransportId();
        } else if (transport == "TLS") {
            transportSuffix = ";transport=tls";
            bindTransportId = SipEndpoint::instance().tlsTransportId();
            if (bindTransportId < 0) {
                LOG_WARNING("TLS transport not available, registration may fail. "
                            "Ensure OpenSSL is installed and PJSIP was compiled with TLS support.");
            }
        } else {
            bindTransportId = SipEndpoint::instance().udpTransportId();
        }
        QString registrarUri = QString("sip:%1:%2%3").arg(host).arg(port).arg(transportSuffix);
        accConfig.regConfig.registrarUri = registrarUri.toStdString();

        // 将账号绑定到指定传输层：BYE 等 dialog 内请求必须与对话建立时走同一传输。
        // 不绑定时，若服务器 Record-Route 未带 transport 参数，PJSIP 会默认选 UDP，
        // 导致 TCP 对话的 BYE 被 SBC 以 400 Bad From Header 拒绝
        if (bindTransportId >= 0) {
            accConfig.sipConfig.transportId = bindTransportId;
        }

        // 认证凭据
        pjsua2::AuthCredInfo cred("digest", "*", username.toStdString(), 0, password.toStdString());
        accConfig.sipConfig.authCreds.push_back(cred);

        // NAT 穿透策略：关闭 PJSIP 客户端自做的 NAT 穿透，Via/Contact 保持本地私网地址，
        // 由服务端（Kamailio nathelper）通过 received/rport 检测 NAT 并统一处理。
        // 若不禁用，PJSIP 会从注册响应学到公网映射后自行把 Via/Contact 改写成公网地址，
        // 导致服务端 NAT 检测（私网 Contact、Via!=源地址、Via端口!=源端口）全部失效，
        // 客户端被当作非 NAT 终端，信令转发路径异常（sngrep 中出现大量多余转发列）
        accConfig.natConfig.contactRewriteUse = PJ_FALSE;  // 不把 Contact 改写为学到的公网地址
        accConfig.natConfig.viaRewriteUse = PJ_FALSE;      // 不把 Via 改写为学到的公网地址
        accConfig.natConfig.sipOutboundUse = PJ_FALSE;     // 不加 RFC5626 outbound（;ob/reg-id）标记

        // 注册周期 (秒)：即 REGISTER 的 Expires/刷新间隔，由账号表单配置，默认 300
        accConfig.regConfig.timeoutSec = m_regPeriod;

        // 注册重试间隔
        accConfig.regConfig.retryIntervalSec = 30;

        // 创建时是否自动发起 REGISTER：用户在设置里关掉开关后，重启时不应自动注册
        accConfig.regConfig.registerOnAdd = m_enabled ? PJ_TRUE : PJ_FALSE;

        // RTP 端口配置（通过 AccountMediaConfig.transportConfig）
        if (AppConfig::instance().audioRtpPort() > 0) {
            accConfig.mediaConfig.transportConfig.port = AppConfig::instance().audioRtpPort();
            accConfig.mediaConfig.transportConfig.portRange = 100; // 端口范围 [port, port+100]
            LOG_INFO("Audio RTP port range configured: " + QString::number(AppConfig::instance().audioRtpPort())
                     + "-" + QString::number(AppConfig::instance().audioRtpPort() + 100));
        }

        // 媒体加密配置（SRTP/ZRTP/DTLS）
        const QString& encryption = AppConfig::instance().mediaEncryption();
        const bool mandatory = AppConfig::instance().encryptionMandatory();
        
        if (encryption == "SRTP") {
            // SRTP: 使用 SDES 密钥协商
            accConfig.mediaConfig.srtpUse = PJMEDIA_SRTP_MANDATORY;
            accConfig.mediaConfig.srtpSecureSignaling = mandatory ? PJ_TRUE : PJ_FALSE;
            LOG_INFO(QString("Media encryption configured: SRTP (mandatory=%1)").arg(mandatory ? "yes" : "no"));
        } else if (encryption == "ZRTP") {
            // ZRTP: 端到端加密（需要编译时启用 ZRTP 支持）
            accConfig.mediaConfig.srtpUse = PJMEDIA_SRTP_OPTIONAL;
            accConfig.mediaConfig.srtpSecureSignaling = PJ_FALSE;
            LOG_INFO(QString("Media encryption configured: ZRTP (mandatory=%1)").arg(mandatory ? "yes" : "no"));
        } else if (encryption == "DTLS") {
            // DTLS-SRTP: 通过 DTLS 握手建立安全通道
            accConfig.mediaConfig.srtpUse = PJMEDIA_SRTP_OPTIONAL;
            accConfig.mediaConfig.srtpSecureSignaling = PJ_FALSE;
            LOG_INFO(QString("Media encryption configured: DTLS-SRTP (mandatory=%1)").arg(mandatory ? "yes" : "no"));
        } else {
            // None: 不加密
            accConfig.mediaConfig.srtpUse = PJMEDIA_SRTP_DISABLED;
            accConfig.mediaConfig.srtpSecureSignaling = PJ_FALSE;
            LOG_INFO("Media encryption configured: None");
        }

        // 视频配置：窗口嵌入由 SipCall + VideoWindowBridge 接管，账号侧关闭自动弹窗/自动发送
        accConfig.videoConfig.autoShowIncoming = PJ_FALSE;
        accConfig.videoConfig.autoTransmitOutgoing = PJ_FALSE;
        accConfig.videoConfig.windowFlags = 0;
        accConfig.videoConfig.defaultCaptureDevice = static_cast<pjmedia_vid_dev_index>(
            VideoDeviceManager::instance().currentCaptureDeviceId());
        accConfig.videoConfig.defaultRenderDevice = PJMEDIA_VID_DEFAULT_RENDER_DEV;
        accConfig.videoConfig.rateControlMethod = PJMEDIA_VID_STREAM_RC_SIMPLE_BLOCKING;
        if (AppConfig::instance().uploadBandwidth() > 0) {
            accConfig.videoConfig.rateControlBandwidth =
                static_cast<unsigned>(AppConfig::instance().uploadBandwidth()) * 1000;
        }
        LOG_INFO(QString("Video config: capture dev=%1, upload bandwidth=%2")
                 .arg(accConfig.videoConfig.defaultCaptureDevice)
                 .arg(accConfig.videoConfig.rateControlBandwidth));

        // 应用配置
        this->create(accConfig);

        // 启用时才将状态推进到 Registering（PJSIP 会异步发送 REGISTER）；
        // 禁用时保持 Unregistered，UI 开关直接回显为关
        m_cancelRequested = !m_enabled;
        if (m_enabled) {
            setRegState(RegState::Registering);
            LOG_INFO("SIP account configured and created: " + m_sipUri + " -> " + registrarUri);
        } else {
            setRegState(RegState::Unregistered);
            LOG_INFO("SIP account configured and created (registration disabled): "
                     + m_sipUri + " -> " + registrarUri);
        }

        return true;

    } catch (const pjsua2::Error& err) {
        LOG_ERROR("Failed to configure SIP account: " + QString::fromStdString(err.reason));
        setRegState(RegState::RegistrationFailed);
        return false;
    }
}

bool SipAccount::unregister()
{
    if (!isValid()) {
        return false;
    }
    // 标记主动取消：抑制在途注册事务的迟到回调，避免状态被跳回 Registering/Registered
    m_cancelRequested = true;
    bool submitted = false;
    try {
        this->setRegistration(false);
        submitted = true;
    } catch (const pjsua2::Error& err) {
        // 注册进行中时底层可能拒绝/报错，仍按已取消处理，保证 UI 可响应
        LOG_WARNING("setRegistration(false) failed: " + QString::fromStdString(err.reason));
    }
    setRegState(RegState::Unregistered);
    LOG_INFO("SIP account unregistered: " + m_sipUri);
    return submitted;
}

void SipAccount::shutdownNow()
{
    if (!isValid()) {
        return;
    }
    // shutdown() 会删除 PJSUA-LIB 中的账号，之后的注册回调不会再到达
    try {
        this->shutdown();
    } catch (const pjsua2::Error& err) {
        LOG_WARNING("Account shutdown failed: " + QString::fromStdString(err.reason));
    }
}

void SipAccount::unregisterForDeletion()
{
    // 未建立过注册（或账号已失效）：服务端没有本端绑定，无需等待可直接释放。
    // RegistrationFailed 也要等：可能是注册刷新失败，服务端绑定仍在
    const bool mayHaveServerBinding = m_regState != RegState::Unregistered;
    if (!isValid() || !mayHaveServerBinding) {
        shutdownNow();
        emit readyForDeletion();
        return;
    }

    m_deleting = true;
    // 发出 Expires=0 的 REGISTER，最终响应异步回到 onRegState()
    if (!unregister()) {
        // 底层没有注册会话可取消（或提交失败），不会有任何回调，直接释放
        m_deleting = false;
        shutdownNow();
        emit readyForDeletion();
        return;
    }
    LOG_INFO("SIP account deletion scheduled, waiting unregister confirmation: " + m_sipUri);

    // 超时兜底：服务端不响应或注销失败时也要释放账号，不能一直占着 PJSIP 账号
    QTimer::singleShot(kUnregWaitMs, this, [this]() {
        if (!m_deleting) {
            return;
        }
        m_deleting = false;
        LOG_WARNING("Unregister confirmation timeout, destroying account anyway: " + m_sipUri);
        shutdownNow();
        emit readyForDeletion();
    });
}

void SipAccount::finishDeletionAsync()
{
    // 注销确认是在 pjsua 的注册回调栈内到达的，此时 regc 本身仍在被使用，
    // 不能在这里 shutdown()（会销毁 regc），推迟到下一轮事件循环再关闭并交回持有者
    QTimer::singleShot(0, this, [this]() {
        shutdownNow();
        emit readyForDeletion();
    });
}

void SipAccount::setEnabled(bool enabled)
{
    if (m_enabled == enabled) {
        return;
    }
    m_enabled = enabled;
    emit accountInfoChanged();
}

void SipAccount::reregister()
{
    try {
        if (isValid()) {
            m_cancelRequested = false;   // 重新发起注册：恢复接收回调
            setRegState(RegState::Registering);
            this->setRegistration(true);
            LOG_INFO("SIP account re-registering: " + m_sipUri);
        } else {
            LOG_WARNING("SipAccount::reregister() skipped: account not valid");
        }
    } catch (const pjsua2::Error& err) {
        LOG_ERROR("Failed to reregister SIP account: " + QString::fromStdString(err.reason));
        setRegState(RegState::RegistrationFailed);
    }
}

QString SipAccount::regStateText() const
{
    switch (m_regState) {
    case RegState::Unregistered:     return "Unregistered";
    case RegState::Registering:      return "Registering...";
    case RegState::Registered:       return "Registered";
    case RegState::RegistrationFailed: return "Registration Failed";
    }
    return "Unknown";
}

void SipAccount::onRegState(pjsua2::OnRegStateParam& prm)
{
    if (m_cancelRequested) {
        // 用户已主动取消注册：忽略在途事务的迟到回调，保持 Unregistered
        LOG_INFO("Ignore late onRegState after cancel: " + m_sipUri
                 + " code=" + QString::number(prm.code));
        // 删除账号时等到服务端确认注销（2xx 且 expiration 为 0）才销毁对象，
        // 此时在途事务已完成，不会再被 pjsua_acc_del 强制取消
        if (m_deleting && prm.code >= 200 && prm.code < 300 && prm.expiration == 0) {
            m_deleting = false;
            LOG_INFO("Server confirmed unregistration, account ready for deletion: " + m_sipUri);
            finishDeletionAsync();
        }
        return;
    }
    if (prm.code >= 200 && prm.code < 300) {
        // 注销时服务器同样回 2xx，但 expiration == 0，需据此区分注册/注销
        if (prm.expiration == 0) {
            setRegState(RegState::Unregistered);
            LOG_INFO("SIP account unregistered: " + m_sipUri);
        } else {
            setRegState(RegState::Registered);
            LOG_INFO("SIP registration successful: " + m_sipUri);
        }
    } else if (prm.code >= 400) {
        setRegState(RegState::RegistrationFailed);
        LOG_ERROR("SIP registration failed: " + QString::fromStdString(prm.reason));
    } else {
        setRegState(RegState::Registering);
        LOG_INFO("SIP registration in progress... status=" + QString::number(prm.code));
    }

    emit regStateChanged();
}

void SipAccount::onIncomingCall(pjsua2::OnIncomingCallParam& prm)
{
    LOG_INFO("SipAccount::onIncomingCall() fired! callId=" + QString::number(prm.callId) +
             " for account: " + m_sipUri);

    // 解析 Kamailio 透传的自定义头 V9-CALL-ID（用于录音文件命名）
    QString v9CallId = SipEndpoint::headerValueFromRxData(prm.rdata.pjRxData, "V9-CALL-ID");
    if (!v9CallId.isEmpty()) {
        LOG_INFO("V9-CALL-ID: " + v9CallId);
    }

    // 解析 RFC 5373 Answer-Mode 头：值为 auto 时自动应答
    QString answerMode = SipEndpoint::headerValueFromRxData(prm.rdata.pjRxData, "Answer-Mode");
    if (!answerMode.isEmpty()) {
        LOG_INFO("Answer-Mode: " + answerMode);
    }

    // 来电所属账号可能不是默认外呼账号，必须把 this 传下去，
    // 否则 CallManager 会用默认账号包装 callId（账号不匹配导致应答/挂断异常）
    CallManager::instance().handleIncomingCall(prm.callId, v9CallId, this, answerMode);

    emit incomingCall(prm.callId, QString(), QString());
}

void SipAccount::onInstantMessage(pjsua2::OnInstantMessageParam& prm)
{
    QString from = QString::fromStdString(prm.fromUri);
    QString body = QString::fromStdString(prm.msgBody);
    LOG_INFO("Instant message from " + from + ": " + body);
}

void SipAccount::setRegState(RegState state)
{
    if (m_regState != state) {
        m_regState = state;
        emit regStateChanged();
    }
}
