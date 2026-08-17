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

bool SipAccount::configure(const QString& server, int port,
                           const QString& username, const QString& password,
                           const QString& domain, const QString& transport)
{
    m_server = server;
    m_username = username;

    try {
        pjsua2::AccountConfig accConfig;

        // 构建 SIP URI: sip:username@domain（域名未配置时使用服务器地址）
        QString authDomain = domain.isEmpty() ? server : domain;
        m_sipUri = QString("sip:%1@%2").arg(username, authDomain);
        accConfig.idUri = m_sipUri.toStdString();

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
        QString registrarUri = QString("sip:%1:%2%3").arg(server).arg(port).arg(transportSuffix);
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
    case RegState::Unregistered:     return "未注册";
    case RegState::Registering:      return "注册中...";
    case RegState::Registered:       return "已注册";
    case RegState::RegistrationFailed: return "注册失败";
    }
    return "未知";
}

void SipAccount::onRegState(pjsua2::OnRegStateParam& prm)
{
    pjsua2::AccountInfo ai = this->getInfo();

    if (prm.code >= 200 && prm.code < 300) {
        setRegState(RegState::Registered);
        LOG_INFO("SIP registration successful: " + m_sipUri);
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

    // 由 CallManager 统一创建 SipCall 包装并解析来电信息，
    // 避免同一 call id 被多个 Call 对象重复包装
    CallManager::instance().handleIncomingCall(prm.callId);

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
