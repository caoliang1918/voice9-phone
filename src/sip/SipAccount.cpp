#include "SipAccount.h"
#include "SipCall.h"
#include "SipEndpoint.h"
#include "CallManager.h"
#include "utils/Logger.h"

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
                           const QString& displayName)
{
    m_server = server;
    m_username = username;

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
            try {
                this->setRegistration(false);
            } catch (...) {}
            this->shutdown();
        }

        pjsua2::AccountConfig accConfig;

        // 构建 SIP URI: sip:username@host:port（保留端口，便于日志/状态栏显示）
        m_sipUri = QString("sip:%1@%2:%3").arg(username, host).arg(port);
        // 配置了显示名称时，账号标识为 "名称" <sip:...>（参考 Linphone），
        // 对方来电显示/通话记录会展示该名称；为空时直接用裸 URI，兼容性最好
        if (!displayName.trimmed().isEmpty()) {
            accConfig.idUri = QString("\"%1\" <%2>")
                                  .arg(displayName.trimmed(), m_sipUri)
                                  .toStdString();
        } else {
            accConfig.idUri = m_sipUri.toStdString();
        }
        emit sipUriChanged();

        // 构建注册服务器 URI，同时确定要绑定的传输层
        QString transportSuffix;
        pjsua2::TransportId bindTransportId = -1;
        if (transport == "TCP") {
            transportSuffix = ";transport=tcp";
            bindTransportId = SipEndpoint::instance().tcpTransportId();
        } else if (transport == "TLS") {
            transportSuffix = ";transport=tls";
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

        // 注册超时 (秒)
        accConfig.regConfig.timeoutSec = 300;

        // 注册重试间隔
        accConfig.regConfig.retryIntervalSec = 30;

        // 应用配置
        this->create(accConfig);

        setRegState(RegState::Registering);
        LOG_INFO("SIP account configured: " + m_sipUri + " -> " + registrarUri);

        return true;

    } catch (const pjsua2::Error& err) {
        LOG_ERROR("Failed to configure SIP account: " + QString::fromStdString(err.reason));
        setRegState(RegState::RegistrationFailed);
        return false;
    }
}

void SipAccount::unregister()
{
    try {
        if (isValid()) {
            this->setRegistration(false);
            setRegState(RegState::Unregistered);
            LOG_INFO("SIP account unregistered: " + m_sipUri);
        }
    } catch (const pjsua2::Error& err) {
        LOG_ERROR("Failed to unregister SIP account: " + QString::fromStdString(err.reason));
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
    LOG_INFO("Incoming call received, callId: " + QString::number(prm.callId));

    // 解析 Kamailio 透传的自定义头 V9-CALL-ID（用于录音文件命名）
    QString v9CallId = SipEndpoint::headerValueFromRxData(prm.rdata.pjRxData, "V9-CALL-ID");
    if (!v9CallId.isEmpty()) {
        LOG_INFO("V9-CALL-ID: " + v9CallId);
    }

    CallManager::instance().handleIncomingCall(prm.callId, v9CallId);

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
