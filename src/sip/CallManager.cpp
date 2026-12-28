#include "CallManager.h"
#include "SipAccount.h"
#include "AccountManager.h"
#include "SipEndpoint.h"
#include "config/AppConfig.h"
#include "utils/Logger.h"

#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QFile>
#include <QDir>
#include <QFileInfo>
#include <QSaveFile>
#include <QStandardPaths>

namespace {
constexpr int kMaxCallHistory = 500;

QString callHistoryPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
           + "/config/call_history.json";
}
}

CallManager::CallManager(QObject* parent)
    : QObject(parent)
{
    // 通话计时由 PJSIP 事件轮询驱动（与信令回调同源，稳定可靠）
    QObject::connect(&SipEndpoint::instance(), &SipEndpoint::eventsProcessed, [this]() {
        if (m_activeCall) {
            m_activeCall->tickDuration(10);
        }
    });

    // 收到 FreeSWITCH 的 NOTIFY Event: talk 通知时，自动接听振铃中的来电
    QObject::connect(&SipEndpoint::instance(), &SipEndpoint::notifyReceived,
                     [this](const QString& event) {
        if (event != "talk") {
            return;
        }
        if (m_activeCall &&
            m_activeCall->direction() == SipCall::CallDirection::Incoming &&
            m_activeCall->callState() == SipCall::CallState::Ringing) {
            LOG_INFO("NOTIFY talk received, auto-answering ringing call");
            m_activeCall->answerCall();
        } else {
            LOG_INFO("NOTIFY talk received, but no ringing call to answer");
        }
    });
}

CallManager::~CallManager()
{
    // 清理所有通话
    for (auto* call : m_callPool) {
        try {
            if (call->getId() != PJSUA_INVALID_ID) {
                pjsua2::CallOpParam prm;
                call->hangup(prm);
            }
        } catch (...) {}
        delete call;
    }
    m_callPool.clear();
}

CallManager& CallManager::instance()
{
    static CallManager inst;
    return inst;
}

void CallManager::setAccount(SipAccount* account)
{
    m_account = account;
}

SipAccount* CallManager::resolveAccount(const QString& accountId) const
{
    // 多账号：优先按指定账号查找，否则取默认外呼账号
    if (!accountId.isEmpty()) {
        return AccountManager::instance().findAccount(accountId);
    }
    SipAccount* def = AccountManager::instance().defaultAccount();
    return def ? def : m_account; // 账号列表为空时回退到旧单账号引用
}

// ─── 通话操作 ────────────────────────────────────────────────────────────────

void CallManager::makeCall(const QString& number, bool videoEnabled,
                            const QString& accountId)
{
    SipAccount* account = resolveAccount(accountId);
    if (!account) {
        LOG_ERROR("No SIP account configured");
        emit callFailed(QStringLiteral("No SIP account configured"));
        return;
    }

    if (m_activeCall) {
        LOG_WARNING("Already in a call, cannot make a new one");
        emit callFailed(QStringLiteral("Already in a call"));
        return;
    }

    LOG_INFO("Outgoing call via account: " + account->accountId());

    auto* call = new SipCall(*account);
    call->setDirection(SipCall::CallDirection::Outgoing);
    call->setRemoteNumber(number);
    m_callPool.append(call);

    // 连接信号
    QObject::connect(call, &SipCall::stateChanged, [this, call]() {
        emit callStateChanged();
    });
    QObject::connect(call, &SipCall::durationUpdated, [this]() {
        emit callDurationChanged();
    });
    QObject::connect(call, &SipCall::videoStateChanged, [this]() {
        emit callStateChanged();
    });
    QObject::connect(call, &SipCall::videoRequestChanged, [this]() {
        emit callStateChanged();
    });

    setActiveCall(call);

    if (!call->makeCall(number, videoEnabled)) {
        // 声卡故障和网络故障的处理方式完全不同，提示语要分开（对象销毁前先取出标记）
        const QString reason = call->lastErrorIsAudioDevice()
            ? QStringLiteral("Audio device unavailable, please check microphone/speaker")
            : QStringLiteral("Failed to initiate call, please check network");

        // 呼叫发起失败，清理未建立的通话对象，避免 UI 停留在通话界面
        setActiveCall(nullptr);
        m_callPool.removeOne(call);
        call->deleteLater();
        LOG_ERROR("Failed to initiate outgoing call to: " + number);
        emit callFailed(reason);
        emit callStateChanged();
        return;
    }

    LOG_INFO("Outgoing call initiated to: " + number);
}

void CallManager::answerCall()
{
    // QML 兼容：应答当前活跃通话
    if (!m_activeCall) {
        LOG_WARNING("No active call to answer");
        return;
    }
    LOG_INFO("CallManager::answerCall() invoked (QML compat), delegating to SipCall");
    m_activeCall->answerCall();
}

void CallManager::answerCallByUsername(const QString& username)
{
    SipCall* callToAnswer = nullptr;

    if (username.isEmpty()) {
        // 未指定 username：应答当前活跃通话（向后兼容）
        callToAnswer = m_activeCall;
    } else {
        // 指定 username：在通话池中查找属于该 username 的振铃中来话
        for (SipCall* call : m_callPool) {
            if (call->direction() == SipCall::CallDirection::Incoming
                && call->callState() == SipCall::CallState::Ringing
                && call->sipAccount()
                && call->sipAccount()->username() == username) {
                callToAnswer = call;
                break;
            }
        }
        if (!callToAnswer) {
            LOG_WARNING("No incoming ringing call found for username: " + username);
        }
    }

    if (!callToAnswer) {
        LOG_WARNING("No active call to answer");
        return;
    }

    LOG_INFO("CallManager::answerCallByUsername() invoked for username: "
             + (callToAnswer->sipAccount() ? callToAnswer->sipAccount()->username() : "default")
             + ", delegating to SipCall");
    callToAnswer->answerCall();
}

void CallManager::hangupCall()
{
    if (!m_activeCall) {
        LOG_WARNING("No active call to hangup");
        return;
    }

    m_activeCall->hangupCall();
}

void CallManager::transferCall(const QString& target)
{
    if (!m_activeCall ||
        m_activeCall->callState() != SipCall::CallState::Connected) {
        LOG_WARNING("No connected call to transfer");
        return;
    }

    if (m_transferConsultCall) {
        LOG_WARNING("Attended transfer already in progress");
        return;
    }

    // 协商式转接（attended transfer）第一阶段：
    // 保持原通话，向转接目标发起协商呼叫，接通后再 REFER + Replaces 桥接两端
    LOG_INFO("Attended transfer: holding current call, dialing " + target);

    m_transferOrigCall = m_activeCall;
    m_transferOrigCall->holdCall();
    m_transferReferSent = false;

    // REFER 受理状态回调：202 受理后挂原通话腿，目标应答替换 INVITE（200）后挂协商腿。
    // 不能在发完 REFER 就挂协商腿，否则原对端还没收到带 Replaces 的 INVITE，dialog 已被本端 BYE 拆除导致替换失败
    SipCall* orig = m_transferOrigCall;
    QObject::connect(orig, &SipCall::transferStatusReceived, this,
                     [this](int code) { handleTransferStatus(code); });

    // 协商呼叫必须走原通话同一账号（多账号场景下 REFER+Replaces 的 dialog 要匹配）
    auto* call = new SipCall(m_transferOrigCall->sipAccount()
                                 ? *m_transferOrigCall->sipAccount()
                                 : *resolveAccount(QString()));
    call->setDirection(SipCall::CallDirection::Outgoing);
    call->setRemoteNumber(target);
    call->setTransferConsult(true);
    m_callPool.append(call);
    m_transferConsultCall = call;

    // 连接信号
    QObject::connect(call, &SipCall::stateChanged, [this, call]() {
        emit callStateChanged();
        if (call == m_transferConsultCall) {
            onTransferConsultStateChanged(call);
        }
    });
    QObject::connect(call, &SipCall::durationUpdated, [this]() {
        emit callDurationChanged();
    });
    QObject::connect(call, &SipCall::videoStateChanged, [this]() {
        emit callStateChanged();
    });
    QObject::connect(call, &SipCall::videoRequestChanged, [this]() {
        emit callStateChanged();
    });

    setActiveCall(call);

    if (!call->makeCall(target, false)) {
        // 协商呼叫发起失败，清理未建立的通话对象并恢复原通话
        m_callPool.removeOne(call);
        m_transferConsultCall = nullptr;
        call->deleteLater();
        LOG_ERROR("Failed to start consult call for transfer to: " + target);
        abortAttendedTransfer(QStringLiteral("Failed to start transfer consult call"));
        return;
    }

    LOG_INFO("Transfer consult call initiated to: " + target);
}

void CallManager::deflectCall(const QString& target)
{
    if (!m_activeCall) {
        LOG_WARNING("No active call to deflect");
        return;
    }

    m_activeCall->deflectCall(target);
}

// 协商呼叫状态变化：接通即进入第二阶段（REFER + Replaces）
void CallManager::onTransferConsultStateChanged(SipCall* consult)
{
    if (!m_transferOrigCall || m_transferReferSent) {
        return;
    }

    if (consult->callState() == SipCall::CallState::Connected) {
        LOG_INFO("Consult call connected, sending attended transfer REFER");
        // REFER + Replaces：服务端将原通话对端与协商呼叫对端桥接。
        // stateChanged 信号对同一状态可能重复触发（setCallState 与 onCallState 各发一次），
        // 必须用 m_transferReferSent 防重，否则重复 REFER 会干扰服务端转接处理
        if (m_transferOrigCall->transferReplaces(*consult)) {
            m_transferReferSent = true;
        }
        // 本端两腿的挂断由 handleTransferStatus 按受理进度执行，
        // 这里不再同步挂断，避免拆掉 Replaces 替换所需的 dialog
    }
}

// 原通话上的 REFER 受理状态（202 受理 / NOTIFY 转接进度 / 失败）
void CallManager::handleTransferStatus(int code)
{
    if (!m_transferReferSent) {
        return;
    }

    if (code >= 200 && code < 300) {
        // 转接目标已应答带 Replaces 的 INVITE（200）时，两腿都可以挂断；
        // 仅 202 受理时先挂原通话腿，协商腿等桥接建立后再挂，
        // 若服务端不再上报后续状态，协商腿保持接通由用户手动挂断也安全
        if (code == 200) {
            LOG_INFO("Attended transfer bridged, hanging up both legs");
            if (m_transferConsultCall) {
                m_transferConsultCall->hangupCall();
                m_transferConsultCall = nullptr;
            }
            if (m_transferOrigCall) {
                m_transferOrigCall->hangupCall();
                m_transferOrigCall = nullptr;
            }
        } else if (m_transferOrigCall) {
            LOG_INFO("Attended transfer accepted (" + QString::number(code) +
                     "), hanging up original leg");
            m_transferOrigCall->hangupCall();
            m_transferOrigCall = nullptr;
        }
    } else if (code >= 300) {
        // 转接被拒绝/失败：挂掉协商呼叫，其断开回调会恢复原通话
        LOG_WARNING("Attended transfer rejected: " + QString::number(code));
        m_transferReferSent = false;
        if (m_transferConsultCall) {
            m_transferConsultCall->hangupCall();
        }
    }
}

// 中止协商转接：恢复保持中的原通话
void CallManager::abortAttendedTransfer(const QString& reason)
{
    SipCall* orig = m_transferOrigCall;
    m_transferOrigCall = nullptr;
    m_transferConsultCall = nullptr;
    m_transferReferSent = false;

    if (orig && orig->isOnHold()) {
        orig->resumeCall();
        setActiveCall(orig);
    }
    if (!reason.isEmpty()) {
        emit callFailed(reason);
    }
}

void CallManager::holdCall()
{
    if (!m_activeCall) {
        return;
    }

    m_activeCall->holdCall();
}

void CallManager::resumeCall()
{
    if (!m_activeCall) {
        return;
    }

    m_activeCall->resumeCall();
}

void CallManager::muteAudio(bool mute)
{
    if (!m_activeCall) {
        return;
    }

    m_activeCall->muteAudio(mute);
    emit callStateChanged();
}

void CallManager::muteSpeaker(bool mute)
{
    if (!m_activeCall) {
        return;
    }

    m_activeCall->muteSpeaker(mute);
    emit callStateChanged();
}

void CallManager::muteVideo(bool mute)
{
    if (!m_activeCall) {
        return;
    }

    m_activeCall->muteVideo(mute);
    emit callStateChanged();
}

void CallManager::switchCameraDevice(int devId)
{
    if (!m_activeCall) {
        return;
    }

    if (m_activeCall->switchVideoCaptureDevice(devId)) {
        emit callStateChanged();
    }
}

void CallManager::sendDtmf(const QString& digits)
{
    if (!m_activeCall) {
        return;
    }

    m_activeCall->sendDtmf(digits);
}

void CallManager::acceptVideoRequest()
{
    if (!m_activeCall) {
        LOG_WARNING("No active call for acceptVideoRequest");
        return;
    }
    LOG_INFO("User allowed video for remote media renegotiation: " + m_activeCall->remoteNumber());
    m_activeCall->answerPendingVideoRequest(true);
    emit callStateChanged();
}

void CallManager::declineVideoRequest()
{
    if (!m_activeCall) {
        LOG_WARNING("No active call for declineVideoRequest");
        return;
    }
    LOG_INFO("User declined video for remote media renegotiation: " + m_activeCall->remoteNumber());
    m_activeCall->answerPendingVideoRequest(false);
    emit callStateChanged();
}

QVariantMap CallManager::audioStats()
{
    if (!m_activeCall) {
        return QVariantMap();
    }

    return m_activeCall->audioStats();
}

// ─── 状态查询 ────────────────────────────────────────────────────────────────

bool CallManager::hasIncomingCallForUsername(const QString& username) const
{
    for (const SipCall* call : m_callPool) {
        if (call->direction() == SipCall::CallDirection::Incoming
            && call->callState() == SipCall::CallState::Ringing
            && call->sipAccount()
            && call->sipAccount()->username() == username) {
            return true;
        }
    }
    return false;
}

bool CallManager::isIncoming() const
{
    return m_activeCall && m_activeCall->direction() == SipCall::CallDirection::Incoming;
}

bool CallManager::isRinging() const
{
    return m_activeCall && m_activeCall->callState() == SipCall::CallState::Ringing;
}

QString CallManager::remoteNumber() const
{
    return m_activeCall ? m_activeCall->remoteNumber() : QString();
}

QString CallManager::remoteName() const
{
    return m_activeCall ? m_activeCall->remoteName() : QString();
}

QString CallManager::activeCallAccountId() const
{
    // 通话所属账号（来电可能落在非默认账号），无活跃通话返回空串
    return (m_activeCall && m_activeCall->sipAccount())
               ? m_activeCall->sipAccount()->accountId() : QString();
}

int CallManager::callDuration() const
{
    return m_activeCall ? m_activeCall->durationSeconds() : 0;
}

bool CallManager::isOnHold() const
{
    return m_activeCall && m_activeCall->isOnHold();
}

bool CallManager::isAudioMuted() const
{
    return m_activeCall && m_activeCall->isAudioMuted();
}

bool CallManager::isVideoMuted() const
{
    return m_activeCall && m_activeCall->isVideoMuted();
}

bool CallManager::isVideoCall() const
{
    return m_activeCall && m_activeCall->isVideoCall();
}

bool CallManager::isVideoActive() const
{
    return m_activeCall && m_activeCall->isVideoActive();
}

bool CallManager::hasRemoteVideo() const
{
    return m_activeCall && m_activeCall->hasRemoteVideo();
}

bool CallManager::hasLocalVideo() const
{
    return m_activeCall && m_activeCall->hasLocalVideo();
}

bool CallManager::videoRequestPending() const
{
    return m_activeCall && m_activeCall->hasPendingVideoRequest();
}

bool CallManager::autoAnswering() const
{
    return m_activeCall && m_activeCall->isAutoAnswering();
}

QString CallManager::callStateText() const
{
    if (!m_activeCall) {
        return "Idle";
    }

    switch (m_activeCall->callState()) {
    case SipCall::CallState::Calling:      return "Calling...";
    case SipCall::CallState::Ringing:      return "Incoming call...";
    case SipCall::CallState::Connecting:   return "Connecting...";
    case SipCall::CallState::Connected:    return "In call";
    case SipCall::CallState::OnHold:       return "On hold";
    case SipCall::CallState::Transferring: return "Transferring...";
    case SipCall::CallState::Disconnecting: return "Hanging up...";
    case SipCall::CallState::Disconnected: return "Disconnected";
    default: return "Idle";
    }
}

// ─── 通话记录 ────────────────────────────────────────────────────────────────

void CallManager::clearCallHistory()
{
    m_callHistory.clear();
    saveCallHistory();
    emit callHistoryChanged();
}

void CallManager::removeCallHistory(int index)
{
    if (index < 0 || index >= m_callHistory.size())
        return;
    m_callHistory.removeAt(index);
    saveCallHistory();
    emit callHistoryChanged();
}

void CallManager::loadCallHistory()
{
    QFile file(callHistoryPath());
    if (!file.open(QIODevice::ReadOnly))
        return;

    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    if (!doc.isArray())
        return;

    m_callHistory.clear();
    for (const auto& val : doc.array()) {
        const QJsonObject obj = val.toObject();
        CallHistoryEntry entry;
        entry.number = obj["number"].toString();
        entry.name = obj["name"].toString();
        entry.direction = obj["direction"].toString();
        entry.answered = obj["answered"].toBool();
        entry.accountId = obj["account"].toString();
        entry.timestamp = QDateTime::fromString(obj["time"].toString(), Qt::ISODate);
        entry.durationSeconds = obj["duration"].toInt();
        entry.recordingFile = obj["recording"].toString();
        if (entry.number.isEmpty() || !entry.timestamp.isValid())
            continue;
        m_callHistory.append(entry);
        if (m_callHistory.size() >= kMaxCallHistory)
            break;
    }

    LOG_INFO("Loaded " + QString::number(m_callHistory.size()) + " call history entries");
    emit callHistoryChanged();
}

void CallManager::saveCallHistory() const
{
    QJsonArray arr;
    for (const auto& entry : m_callHistory) {
        QJsonObject obj;
        obj["number"] = entry.number;
        obj["name"] = entry.name;
        obj["direction"] = entry.direction;
        obj["answered"] = entry.answered;
        obj["account"] = entry.accountId;
        obj["time"] = entry.timestamp.toString(Qt::ISODate);
        obj["duration"] = entry.durationSeconds;
        if (!entry.recordingFile.isEmpty())
            obj["recording"] = entry.recordingFile;
        arr.append(obj);
    }

    const QString path = callHistoryPath();
    QDir().mkpath(QFileInfo(path).absolutePath());

    // QSaveFile 先写临时文件再原子替换，避免写到一半崩溃损坏记录
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        LOG_WARNING("Failed to save call history: " + path);
        return;
    }
    file.write(QJsonDocument(arr).toJson(QJsonDocument::Compact));
    file.commit();
}

void CallManager::handleIncomingCall(int callId)
{
    handleIncomingCall(callId, QString());
}

void CallManager::handleIncomingCall(int callId, const QString& v9CallId)
{
    handleIncomingCall(callId, v9CallId, nullptr);
}

void CallManager::handleIncomingCall(int callId, const QString& v9CallId, SipAccount* account,
                                     const QString& answerMode)
{
    // 来电所属账号：SipAccount 回调传入；为空时回退到旧单账号引用
    if (!account) {
        account = m_account;
    }
    if (!account) {
        LOG_ERROR("No SIP account for incoming call");
        return;
    }

    if (m_activeCall) {
        LOG_WARNING("Already in a call, rejecting incoming call (busy)");
        // 忙线拒接：临时包装该 call id 后以 486 Busy 应答
        try {
            pjsua2::Call busyCall(*account, callId);
            pjsua2::CallOpParam prm;
            prm.statusCode = PJSIP_SC_BUSY_HERE;
            busyCall.hangup(prm);
        } catch (const pjsua2::Error& err) {
            LOG_ERROR("Failed to reject incoming call: " + QString::fromStdString(err.reason));
        }
        return;
    }

    // 创建新的 SipCall 对象（直接用 callId 包装，避免双重包装）
    auto* call = new SipCall(*account, callId);
    call->setDirection(SipCall::CallDirection::Incoming);

    // 解析来电号码
    QString fromNumber;
    try {
        pjsua2::CallInfo ci = call->getInfo();
        fromNumber = QString::fromStdString(ci.remoteUri);
    } catch (const pjsua2::Error& err) {
        LOG_ERROR("Failed to get incoming call info: " + QString::fromStdString(err.reason));
    }

    if (fromNumber.contains("<sip:")) {
        int start = fromNumber.indexOf("<sip:") + 5;
        int end = fromNumber.indexOf(">", start);
        if (end > start) {
            fromNumber = fromNumber.mid(start, end - start);
        }
    }
    if (fromNumber.startsWith("sip:")) {
        fromNumber = fromNumber.mid(4);
    }
    int atPos = fromNumber.indexOf("@");
    if (atPos > 0) {
        fromNumber = fromNumber.left(atPos);
    }

    call->setRemoteNumber(fromNumber);
    call->setRemoteName(fromNumber);
    call->setCallIdTag(v9CallId);

    // 连接信号（先于 detectVideoOffer，保证来电视频标识能同步到 UI）
    QObject::connect(call, &SipCall::stateChanged, [this]() {
        emit callStateChanged();
    });
    QObject::connect(call, &SipCall::durationUpdated, [this]() {
        emit callDurationChanged();
    });
    QObject::connect(call, &SipCall::videoStateChanged, [this]() {
        emit callStateChanged();
    });
    QObject::connect(call, &SipCall::videoRequestChanged, [this]() {
        emit callStateChanged();
    });

    // 检测来电 SDP 是否携带视频 offer
    call->detectVideoOffer();

    call->setRinging();

    // RFC 5373 Answer-Mode 头：值为 auto（FreeSWITCH 实际也可能发 true）时
    // 先回 180 Ringing 再立即应答，对方听到极短暂振铃后接通（对讲/广播场景）
    bool answerModeAuto = answerMode.compare("auto", Qt::CaseInsensitive) == 0
                          || answerMode.compare("true", Qt::CaseInsensitive) == 0;
    call->sendRinging();
    m_callPool.append(call);

    LOG_INFO("Incoming call from: " + fromNumber);

    setActiveCall(call);

    // 处理自动应答：对方显式请求（Answer-Mode: auto）时立即应答（无振铃、无延迟）；
    // 本地设置页开启自动应答时按配置延迟倒计时接听
    if (answerModeAuto) {
        LOG_INFO("Auto-answer (Answer-Mode: auto), answering immediately");
        call->answerCall();
    } else if (AppConfig::instance().autoAnswerEnabled()) {
        LOG_INFO("Auto-answer enabled for incoming call");
        // SipCall 内部会处理自动应答倒计时
        call->startAutoAnswer();
    }

    emit incomingCallReceived(fromNumber, fromNumber);
    emit activeCallChanged();
}

void CallManager::onCallEnded(int callId, const QString& number, int duration)
{
    // 查找断开的通话对象，获取断开原因
    SipCall* endedCall = findCall(callId);

    // 协商呼叫结束处理：分两种情况：
    // ① REFER 已发出（m_transferReferSent）：服务端（FreeSWITCH）接管桥接时会主动 BYE 掉
    //    转接者的协商腿（实测在 REFER 后约 100ms 内），属转接完成的正常收尾——
    //    此时主动挂掉保留中的原通话腿，干净退出，不能恢复原通话（否则转接被破坏）；
    // ② REFER 未发出（未接通/用户取消/失败）：恢复保持中的原通话。
    // 同时清除指针，避免对象延迟删除后残留悬空引用（转接状态回调中只做指针比较不解引用）
    bool wasConsultCall = (endedCall == m_transferConsultCall);
    if (wasConsultCall) {
        m_transferConsultCall = nullptr;
        if (m_transferReferSent) {
            LOG_INFO("Consult call taken over by server, transfer completed");
            m_transferReferSent = false;
            if (m_transferOrigCall) {
                m_transferOrigCall->hangupCall();
                m_transferOrigCall = nullptr;
            }
        } else {
            LOG_INFO("Transfer consult call ended before bridging, restoring original call");
            abortAttendedTransfer(QStringLiteral("Transfer cancelled, original call restored"));
        }
    }
    if (endedCall == m_transferOrigCall) {
        m_transferOrigCall = nullptr;
    }

    // 外呼未接通即断开 → 通知 UI 显示失败原因（协商呼叫失败已由上方统一报转接取消）
    // 本机主动取消的不算失败（603 不能当成“号码不存在”提示给用户）
    if (!wasConsultCall && endedCall && !endedCall->isLocalHangup() &&
        endedCall->direction() == SipCall::CallDirection::Outgoing &&
        duration == 0) {
        int code = endedCall->disconnectCode();
        QString reason = endedCall->disconnectReason();
        QString msg;
        if (code == 0) {
            msg = QStringLiteral("Call failed, no response from remote");
        } else if (code == 404 || code == 603) {
            msg = QStringLiteral("Number %1 does not exist").arg(number);
        } else if (code == 403 || code == 401) {
            msg = QStringLiteral("Call rejected (insufficient permissions)");
        } else if (code == 486) {
            msg = QStringLiteral("Remote is busy");
        } else if (code == 488 || code == 480) {
            msg = QStringLiteral("Remote is offline or unreachable");
        } else if (code == 503) {
            // 503 可能附带具体原因（如 Connection refused），优先显示服务器原因
            if (!reason.isEmpty() && reason != "Service Unavailable") {
                msg = QStringLiteral("Server rejected call: %1").arg(reason);
            } else {
                msg = QStringLiteral("Service temporarily unavailable");
            }
        } else {
            msg = QStringLiteral("Call failed (%1 %2)").arg(code).arg(reason);
        }
        LOG_WARNING("Outgoing call to " + number + " failed: " + msg);
        emit callFailed(msg);
    }

    // 记录通话：方向/对方名称/账号取自真正结束的那通通话（而非当前活跃通话，
    // 多通话或转接时两者可能不同）
    if (endedCall) {
        CallHistoryEntry entry;
        entry.number = number;
        // 来电的 remoteName 目前就是号码，与号码相同时不存（界面再按联系人匹配姓名）
        const QString remoteName = endedCall->remoteName();
        entry.name = remoteName != number ? remoteName : QString();
        entry.direction = endedCall->direction() == SipCall::CallDirection::Outgoing
                              ? QStringLiteral("outgoing") : QStringLiteral("incoming");
        entry.answered = duration > 0;
        entry.accountId = endedCall->sipAccount() ? endedCall->sipAccount()->accountId() : QString();
        // 开始时间：接通的按"挂断时间 - 通话时长"推算，未接通的即为当前时间
        entry.timestamp = QDateTime::currentDateTime().addSecs(-duration);
        entry.durationSeconds = duration;
        entry.recordingFile = endedCall->recordingFile();
        addCallHistory(entry);
    }
    emit callEnded(number, duration);

    // 清理活跃通话：仅当前活跃通话结束时才切换；若池中还有其他存活通话
    //（如协商转接时原通话先挂、协商呼叫还在），切换过去保持 UI 连续
    if (m_activeCall == nullptr || m_activeCall == endedCall) {
        SipCall* next = nullptr;
        for (auto* c : m_callPool) {
            if (c != endedCall &&
                c->callState() != SipCall::CallState::Disconnected) {
                next = c;
                break;
            }
        }
        setActiveCall(next);
    }

    // 从池中移除并清理
    // 注意：本函数在 PJSIP 同步回调栈中被调用（hangup/回调 → onCallState → 这里），
    // 直接 delete 会销毁栈上方的 SipCall 对象，必须延迟删除
    for (int i = m_callPool.size() - 1; i >= 0; --i) {
        if (m_callPool[i]->getId() == callId ||
            m_callPool[i]->callState() == SipCall::CallState::Disconnected) {
            m_callPool[i]->deleteLater();
            m_callPool.removeAt(i);
        }
    }

    emit activeCallChanged();
}

// ─── 私有方法 ────────────────────────────────────────────────────────────────

void CallManager::setActiveCall(SipCall* call)
{
    m_activeCall = call;
    emit activeCallChanged();
    // 活跃通话切换后，依赖它的属性读取值已变化，
    // 需显式通知，否则 QML 端会因值未变而不重新读取（显示上一通的残留时长/状态）
    emit callDurationChanged();
    emit callStateChanged();
}

void CallManager::addCallHistory(const CallHistoryEntry& entry)
{
    m_callHistory.prepend(entry);

    // 限制历史记录数量
    while (m_callHistory.size() > kMaxCallHistory) {
        m_callHistory.removeLast();
    }

    saveCallHistory();
    emit callHistoryChanged();
}

SipCall* CallManager::findCall(int callId) const
{
    for (auto* call : m_callPool) {
        if (call->getId() == callId) {
            return call;
        }
    }
    return nullptr;
}
