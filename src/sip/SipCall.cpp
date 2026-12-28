#include "SipCall.h"
#include "SipAccount.h"
#include "SipEndpoint.h"
#include "CallManager.h"
#include "config/AppConfig.h"
#include "media/AudioDeviceManager.h"
#include "media/VideoDeviceManager.h"
#include "media/VideoWindowBridge.h"
#include "utils/Logger.h"
#include "utils/StorageManager.h"

#include <pjsua-lib/pjsua.h>
#include <pjmedia-audiodev/errno.h>
#ifdef VOICE9_HAS_SNDFILE
#include <sndfile.h>
#endif

#include <algorithm>
#include <chrono>
#include <vector>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTime>

// 根据号码构建完整 SIP URI。
// 必须用发起通话的账号的 server/transport（多账号时各账号服务器可能不同），
// 旧单账号配置字段仅作账号缺失时的兼容回退；
// 必须携带端口和传输协议，否则 PJSIP 默认用 5060/UDP，与注册服务器不一致
static QString buildSipUri(const QString& target, const SipAccount* acc)
{
    if (target.startsWith("sip:") || target.startsWith("sips:")) {
        return target;
    }
    QString server = acc ? acc->server() : AppConfig::instance().sipServer();
    QString transport = acc ? acc->transport() : AppConfig::instance().transport();

    // 构建目标 URI，保留端口和 transport 参数
    QString uri = QString("sip:%1@%2").arg(target, server);
    if (transport.compare("TCP", Qt::CaseInsensitive) == 0) {
        uri += ";transport=tcp";
    } else if (transport.compare("TLS", Qt::CaseInsensitive) == 0) {
        uri += ";transport=tls";
    }
    return uri;
}

// 是否为声卡（音频设备）相关错误。
// pjsua 在发出 INVITE / 回 200 OK 之前要先打开声卡，设备索引失效时整通呼叫会直接失败，
// 这类错误可以通过重新探测声卡后重试挽救，与网络无关
static bool isAudioDeviceError(pj_status_t status)
{
    return status >= PJMEDIA_AUDIODEV_ERRNO_START && status <= PJMEDIA_AUDIODEV_ERRNO_END;
}

// 远端 SDP 是否包含端口非 0 的 m=video 行（端口 0 表示对端关闭该视频流）
static bool remoteSdpHasActiveVideo(const std::string& sdp)
{
    const size_t pos = sdp.find("\nm=video ");
    const size_t lineStart = (pos != std::string::npos)
        ? pos + 1
        : (sdp.compare(0, 8, "m=video ") == 0 ? 0 : std::string::npos);
    if (lineStart == std::string::npos) {
        return false;
    }
    const size_t portStart = lineStart + 8;
    const size_t portEnd = sdp.find_first_of(" \r\n", portStart);
    return portEnd != std::string::npos && portEnd > portStart
           && sdp.compare(portStart, portEnd - portStart, "0") != 0;
}

// 远端视频协商请求的确认超时（秒）：需小于 SIP 事务 32s 超时，
// 超时按拒绝视频处理（仅音频应答），保证音频通话不中断
static constexpr int kVideoRequestTimeoutSec = 20;

SipCall::SipCall(pjsua2::Account& acc, int callId)
    : QObject()
    , pjsua2::Call(acc, callId)
    , m_sipAccount(static_cast<SipAccount*>(&acc))
{
}

SipCall::~SipCall()
{
    cleanupVideo();
    stopDurationTimer();
    cancelAutoAnswer();
    stopRecording();
}

// ─── 通话操作 ────────────────────────────────────────────────────────────────

bool SipCall::makeCall(const QString& destination, bool videoEnabled)
{
    m_direction = CallDirection::Outgoing;
    m_remoteNumber = destination;
    m_lastErrorIsAudioDevice = false;

    if (m_videoCall != videoEnabled) {
        m_videoCall = videoEnabled;
        emit videoStateChanged();
    }
    if (videoEnabled && !AppConfig::instance().enableH264()) {
        LOG_WARNING("Video call requested but H264 codec is disabled in settings");
    }

    // 音频通话时临时禁用视频编解码器，确保 SDP 不包含 H264
    if (!videoEnabled) {
        saveVideoCodecPriorities();
        disableVideoCodecs();
    }

    // 构建目标 SIP URI（用本通话所属账号的服务器）
    const QString targetUri = buildSipUri(destination, m_sipAccount);

    bool succeeded = false;
    // 最多两次：第二次是重新探测声卡后的重试。pjsua 发 INVITE 前要先打开声卡，
    // 设备热插拔/休眠唤醒后缓存的设备索引失效会让呼叫根本发不出去
    for (int attempt = 0; attempt < 2; ++attempt) {
        try {
            pjsua2::CallOpParam prm(true);

            // 设置媒体流数量：视频通话携带 1 路视频流，纯音频不带视频流
            pjsua2::CallSetting callSetting;
            callSetting.audioCount = 1;
            callSetting.videoCount = videoEnabled ? 1 : 0;
            callSetting.textCount = 0;
            if (videoEnabled) {
                // 主动请求关键帧（SIP INFO + RTCP PLI），加快对端首帧与画面恢复
                callSetting.reqKeyframeMethod = PJSUA_VID_REQ_KEYFRAME_SIP_INFO
                                              | PJSUA_VID_REQ_KEYFRAME_RTCP_PLI;
            }
            prm.opt = callSetting;

            pjsua2::Call::makeCall(targetUri.toStdString(), prm);
            setCallState(CallState::Calling);

            LOG_INFO(QString("Making %1 call to: %2")
                     .arg(videoEnabled ? "video" : "audio-only")
                     .arg(targetUri));
            succeeded = true;
            break;

        } catch (const pjsua2::Error& err) {
            LOG_ERROR("Failed to make call: " + QString::fromStdString(err.reason)
                      + " (status=" + QString::number(err.status) + ")");
            m_lastErrorIsAudioDevice = isAudioDeviceError(err.status);

            // 呼叫尚未建立（没有 INVITE 发出），重新选定可用声卡后可以安全重试
            if (attempt == 0 && m_lastErrorIsAudioDevice
                && AudioDeviceManager::instance().recoverSoundDevices(true)) {
                LOG_WARNING("Sound device unavailable, retrying call after device recovery");
                continue;
            }

            setCallState(CallState::Disconnected);
            cleanupVideo();
            break;
        }
    }

    // 恢复视频编解码器优先级（不影响已发出的 INVITE）
    if (!videoEnabled) {
        restoreVideoCodecPriorities();
    }

    return succeeded;
}

void SipCall::answerCall()
{
    cancelAutoAnswer();

    // 与 makeCall 同理：回 200 OK 前 pjsua 要打开声卡，设备失效时应答会失败，
    // 重新探测声卡后再试一次
    for (int attempt = 0; attempt < 2; ++attempt) {
        try {
            LOG_INFO("Answering call - sending 200 OK for: " + m_remoteNumber);
            pjsua2::CallOpParam prm;
            prm.statusCode = PJSIP_SC_OK; // 200 OK

            auto t0 = std::chrono::steady_clock::now();
            this->answer(prm);
            auto t1 = std::chrono::steady_clock::now();
            auto elapsed = std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count();
            LOG_INFO(QString("200 OK sent successfully for: %1 (answer() took %2 us)")
                     .arg(m_remoteNumber).arg(elapsed));
            setCallState(CallState::Connecting);
            return;

        } catch (const pjsua2::Error& err) {
            LOG_ERROR("Failed to answer call: " + QString::fromStdString(err.reason)
                      + " (status=" + QString::number(err.status) + ")");
            if (attempt == 0 && isAudioDeviceError(err.status)
                && AudioDeviceManager::instance().recoverSoundDevices(true)) {
                LOG_WARNING("Sound device unavailable, retrying answer after device recovery");
                continue;
            }
            return;
        }
    }
}

void SipCall::sendRinging()
{
    try {
        pjsua2::CallOpParam prm;
        prm.statusCode = PJSIP_SC_RINGING; // 180 Ringing

        this->answer(prm);
        LOG_INFO("Sent 180 Ringing for call from: " + m_remoteNumber);

    } catch (const pjsua2::Error& err) {
        LOG_ERROR("Failed to send 180 Ringing: " + QString::fromStdString(err.reason));
    }
}

void SipCall::hangupCall()
{
    try {
        cancelAutoAnswer();
        stopDurationTimer();

        // 呼叫从未建立成功时（底层 call id 无效），直接置为已断开，
        // 避免 pjsua_call_hangup 内部断言导致崩溃
        if (!this->isActive()) {
            LOG_INFO("Call not active, skip hangup: " + m_remoteNumber);
            cleanupVideo();
            setCallState(CallState::Disconnected);
            return;
        }

        pjsua2::CallOpParam prm;
        prm.statusCode = PJSIP_SC_DECLINE;

        m_localHangup = true;
        this->hangup(prm);
        setCallState(CallState::Disconnecting);

        LOG_INFO("Hanging up call with: " + m_remoteNumber);

    } catch (const pjsua2::Error& err) {
        LOG_ERROR("Failed to hangup call: " + QString::fromStdString(err.reason));
        cleanupVideo();
        setCallState(CallState::Disconnected);
    }
}

bool SipCall::transferReplaces(SipCall& destCall)
{
    try {
        pjsua2::CallOpParam prm;

        // REFER + Replaces：服务端把本通话对端与协商呼叫对端桥接，
        // 替代直接 xfer(目标URI) 的盲转，实现"先呼叫确认、接通后再转"的协商式转接
        this->xferReplaces(destCall, prm);
        setCallState(CallState::Transferring);

        LOG_INFO("Attended transfer (REFER + Replaces) sent");
        return true;

    } catch (const pjsua2::Error& err) {
        LOG_ERROR("Failed to attended transfer: " + QString::fromStdString(err.reason));
        return false;
    }
}

void SipCall::deflectCall(const QString& target)
{
    try {
        pjsua2::CallOpParam prm;

        // 构建忙转目标 URI（用本通话所属账号的服务器）
        QString targetUri = buildSipUri(target, m_sipAccount);

        // 先发 REFER 把通话重定向到目标，随后本端立即挂断
        this->xfer(targetUri.toStdString(), prm);

        LOG_INFO("Deflecting call to: " + targetUri + ", hanging up immediately");

        hangupCall();

    } catch (const pjsua2::Error& err) {
        LOG_ERROR("Failed to deflect call: " + QString::fromStdString(err.reason));
    }
}

QVariantMap SipCall::audioStats()
{
    QVariantMap stats;
    try {
        // 音频流固定取第 0 路媒体
        pjsua2::StreamInfo si = getStreamInfo(0);
        pjsua2::StreamStat ss = getStreamStat(0);

        // 编解码器（如 "opus / 48 kHz"）
        stats["codec"] = QString::fromStdString(si.codecName) + " / " +
                         QString::number(si.codecClockRate / 1000.0, 'g', 3) + " kHz";

        // IP 系列：SocketAddress 为 "host:port"，IPv6 带方括号
        QString remoteAddr = QString::fromStdString(si.remoteRtpAddress);
        stats["ipVersion"] = remoteAddr.contains('[') ? "IPv6" : "IPv4";

        // 上下行瞬时带宽：两次采样间的字节增量换算 kbits/s
        const pjsua2::RtcpStat& rtcp = ss.rtcp;
        qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
        int txKbps = 0, rxKbps = 0;
        if (m_lastStatMs > 0 && nowMs > m_lastStatMs) {
            qint64 dtMs = nowMs - m_lastStatMs;
            // 字节计数为无符号，先比较再相减，避免媒体重协商时回绕出巨大值
            if (rtcp.txStat.bytes >= m_lastTxBytes) {
                txKbps = int((rtcp.txStat.bytes - m_lastTxBytes) * 8 / dtMs);
            }
            if (rtcp.rxStat.bytes >= m_lastRxBytes) {
                rxKbps = int((rtcp.rxStat.bytes - m_lastRxBytes) * 8 / dtMs);
            }
        }
        m_lastTxBytes = rtcp.txStat.bytes;
        m_lastRxBytes = rtcp.rxStat.bytes;
        m_lastStatMs = nowMs;
        stats["txBitrate"] = txKbps;
        stats["rxBitrate"] = rxKbps;

        // 丢包率：发送端取 txStat.loss（对端 RTCP RR 上报），接收端取 rxStat.loss
        unsigned txTotal = rtcp.txStat.pkt + rtcp.txStat.loss;
        unsigned rxTotal = rtcp.rxStat.pkt + rtcp.rxStat.loss;
        stats["txLoss"] = txTotal ? int(rtcp.txStat.loss * 100.0 / txTotal) : 0;
        stats["rxLoss"] = rxTotal ? int(rtcp.rxStat.loss * 100.0 / rxTotal) : 0;

        // 抖动缓冲器：接收方向包间隔抖动均值（ms）
        double jitterMs = ss.rtcp.rxIpdvUsec.n > 0 ? ss.rtcp.rxIpdvUsec.mean / 1000.0
                                                   : rtcp.rxStat.jitterUsec.mean / 1000.0;
        stats["jitter"] = QString::number(jitterMs, 'f', 1);

        // 未启用 ICE（本项目传输层走 TCP/TLS，媒体直连）
        stats["iceState"] = QStringLiteral("未激活");

    } catch (const pjsua2::Error& err) {
        LOG_WARNING("Failed to get audio stats: " + QString::fromStdString(err.reason));
    }
    return stats;
}

void SipCall::holdCall()
{
    try {
        // 使用 C API pjsua_call_set_hold() 而非 pjsua2::Call::setHold()，
        // 确保 PJSIP 内部的 local_hold 状态被正确设置，
        // 后续 pjsua_call_reinvite(PJSUA_CALL_UNHOLD) 才能正确解除保持。
        pj_status_t status = pjsua_call_set_hold(this->getId(), NULL);
        if (status != PJ_SUCCESS) {
            LOG_ERROR("pjsua_call_set_hold failed, status=" +
                      QString::number(status));
            return;
        }
        setCallState(CallState::OnHold);
        LOG_INFO("Call put on hold (local_hold set)");

    } catch (const pjsua2::Error& err) {
        LOG_ERROR("Failed to hold call: " + QString::fromStdString(err.reason));
    }
}

void SipCall::resumeCall()
{
    try {
        // pjsua2::Call::reinvite() 不传 PJSUA_CALL_UNHOLD 标志，
        // 发送的 SDP 仍为 recvonly（hold 时的方向），对方无法感知恢复。
        // 必须用 C API 显式传 PJSUA_CALL_UNHOLD，才会发送 sendrecv SDP，
        // 完成 unhold 信令协商。
        pj_status_t status = pjsua_call_reinvite(this->getId(),
                                                  PJSUA_CALL_UNHOLD, NULL);
        if (status != PJ_SUCCESS) {
            LOG_ERROR("pjsua_call_reinvite(UNHOLD) failed, status=" +
                      QString::number(status));
            return;
        }
        setCallState(CallState::Connected);
        LOG_INFO("Call resumed from hold (sendrecv restored)");

    } catch (const pjsua2::Error& err) {
        LOG_ERROR("Failed to resume call: " + QString::fromStdString(err.reason));
    }
}

void SipCall::muteAudio(bool mute)
{
    // 禁麦：断开“麦克风声卡端口 → 通话端口”的桥内传输，对端收不到本端声音；
    // “通话端口 → 扬声器”不受影响，本端正常听对端。
    // 不用 adjustTx/RxLevel：其方向语义在通话端口上多次实测结果互相矛盾，
    // start/stopTransmit 的源→汇语义无歧义（pjsua2 标准静音方式）。
    try {
        pjsua2::CallInfo ci = this->getInfo();
        pjsua2::AudDevManager& adm = pjsua2::Endpoint::instance().audDevManager();
        pjsua2::AudioMedia capMed = adm.getCaptureDevMedia();

        for (const auto& media : ci.media) {
            if (media.type == PJMEDIA_TYPE_AUDIO && media.index >= 0) {
                pjsua2::AudioMedia audMed = this->getAudioMedia(media.index);
                if (mute) {
                    capMed.stopTransmit(audMed);
                } else {
                    capMed.startTransmit(audMed);
                }
            }
        }

        m_audioMuted = mute;
        LOG_INFO(mute ? "Audio muted" : "Audio unmuted");

    } catch (const pjsua2::Error& err) {
        LOG_ERROR("Failed to mute audio: " + QString::fromStdString(err.reason));
    }
}

void SipCall::muteSpeaker(bool mute)
{
    // 静音对端声音：断开“通话端口 → 扬声器声卡端口”的桥内传输，本端听不到对端；
    // “麦克风 → 通话端口”不受影响，对方仍能听到本端。
    try {
        pjsua2::CallInfo ci = this->getInfo();
        pjsua2::AudDevManager& adm = pjsua2::Endpoint::instance().audDevManager();
        pjsua2::AudioMedia playMed = adm.getPlaybackDevMedia();

        for (const auto& media : ci.media) {
            if (media.type == PJMEDIA_TYPE_AUDIO && media.index >= 0) {
                pjsua2::AudioMedia audMed = this->getAudioMedia(media.index);
                if (mute) {
                    audMed.stopTransmit(playMed);
                } else {
                    audMed.startTransmit(playMed);
                }
            }
        }

        LOG_INFO(mute ? "Speaker muted (remote audio blocked)"
                      : "Speaker unmuted (remote audio restored)");

    } catch (const pjsua2::Error& err) {
        LOG_ERROR("Failed to mute speaker: " + QString::fromStdString(err.reason));
    }
}

void SipCall::muteVideo(bool mute)
{
    m_videoMuted = mute;

    if (!m_videoActive || m_videoMediaIndex < 0 || !SipEndpoint::instance().isInitialized()) {
        LOG_INFO(mute ? "Video muted (video media not active)"
                      : "Video unmuted (video media not active)");
        return;
    }

    try {
        pjsua2::CallVidSetStreamParam param;
        param.medIdx = m_videoMediaIndex;
        if (mute) {
            // 静音：暂停视频流发送方向（TX），本地预览保持显示
            this->vidSetStream(PJSUA_CALL_VID_STRM_STOP_TRANSMIT, param);
            m_videoTransmitting = false;
            LOG_INFO("Video muted (transmit stopped)");
        } else {
            // 取消静音：确保本地预览窗口存在（采集端复用它，避免自建隐藏窗口）
            if (!m_localPreviewStarted) {
                startLocalPreview(VideoDeviceManager::instance().currentCaptureDeviceId());
            }
            param.dir = PJMEDIA_DIR_ENCODING_DECODING;
            this->vidSetStream(PJSUA_CALL_VID_STRM_START_TRANSMIT, param);
            m_videoTransmitting = true;
            LOG_INFO("Video unmuted (transmit started)");
        }
    } catch (const pjsua2::Error& err) {
        LOG_ERROR("Failed to change video transmit state: " + QString::fromStdString(err.reason));
    }
}

void SipCall::sendDtmf(const QString& digits)
{
    try {
        // 优先使用 pjsua2 封装的 sendDtmf()，内部自动处理 call ID 映射
        pjsua2::CallSendDtmfParam prm;
        prm.method = PJSUA_DTMF_METHOD_RFC2833;
        prm.digits = digits.toStdString();
        pjsua2::Call::sendDtmf(prm);
        LOG_INFO("DTMF sent via RFC2833: " + digits);

    } catch (const pjsua2::Error& err) {
        // RFC2833 失败时 fallback 到 SIP INFO
        LOG_WARNING("RFC2833 DTMF failed: " + QString::fromStdString(err.reason)
                    + ", fallback to SIP_INFO");
        try {
            pjsua2::CallSendDtmfParam prm;
            prm.method = PJSUA_DTMF_METHOD_SIP_INFO;
            prm.digits = digits.toStdString();
            pjsua2::Call::sendDtmf(prm);
            LOG_INFO("DTMF sent via SIP_INFO: " + digits);
        } catch (const pjsua2::Error& err2) {
            LOG_ERROR("Failed to send DTMF via SIP_INFO: "
                      + QString::fromStdString(err2.reason));
        }
    }
}

// ─── PJSIP 回调 ──────────────────────────────────────────────────────────────

void SipCall::onCallState(pjsua2::OnCallStateParam& prm)
{
    pjsua2::CallInfo ci = this->getInfo();

    LOG_DEBUG("Call state changed: " + QString::number(ci.state));

    switch (ci.state) {
    case PJSIP_INV_STATE_CALLING:
        setCallState(m_direction == CallDirection::Incoming ? CallState::Ringing
                                                            : CallState::Calling);
        if (m_direction == CallDirection::Incoming && !m_videoCall) {
            detectVideoOffer();
        }
        break;

    case PJSIP_INV_STATE_EARLY:
        break;

    case PJSIP_INV_STATE_CONNECTING:
        setCallState(CallState::Connecting);
        scheduleVideoRefresh();
        break;

    case PJSIP_INV_STATE_CONFIRMED:
        // hold/unhold 的 re-INVITE 完成后也会触发 CONFIRMED，
        // 不要覆盖 OnHold 状态；只有从非 OnHold 状态进入时才设为 Connected
        if (m_callState != CallState::OnHold) {
            setCallState(CallState::Connected);
        }
        // 已在计时的通话（如视频升级 re-INVITE 完成）不重置通话时长
        if (!m_countDuration) {
            startDurationTimer();
        }
        cancelAutoAnswer();
        // hold/unhold 的 re-INVITE 完成后也在此重新同步视频状态
        scheduleVideoRefresh();
        break;

    case PJSIP_INV_STATE_DISCONNECTED:
        stopDurationTimer();
        cancelAutoAnswer();
        stopRecording();
        cleanupVideo();
        // 清理未完成的视频协商请求（挂起的 re-INVITE 随通话结束失效）
        m_videoUpgradePending = false;
        if (m_videoRenegPending) {
            m_videoRenegPending = false;
            m_videoRenegAnswerSdp.clear();
            emit videoRequestChanged();
        }
        // 记录断开原因（SIP 状态码 + 原因文本）
        m_disconnectCode = ci.lastStatusCode;
        m_disconnectReason = QString::fromStdString(ci.lastReason);
        if (m_localHangup) {
            // hangup() 以 603 Decline 发出，pjsua 会把它记成断开原因；本机主动挂断
            // 并不是对端拒接，改写原因避免排查和 UI 误导（状态码保持不变）
            m_disconnectReason = QStringLiteral("Local hangup");
        }
        LOG_INFO("Call disconnected: code=" + QString::number(m_disconnectCode) +
                 " reason=" + m_disconnectReason);
        setCallState(CallState::Disconnected);
        CallManager::instance().onCallEnded(this->getId(), m_remoteNumber, m_durationSeconds);
        break;

    default:
        break;
    }

    emit stateChanged();
}

void SipCall::onCallMediaState(pjsua2::OnCallMediaStateParam& prm)
{
    pjsua2::CallInfo ci = this->getInfo();

    for (const auto& media : ci.media) {
        if (media.status == PJSUA_CALL_MEDIA_ACTIVE) {
            if (media.type == PJMEDIA_TYPE_AUDIO) {
                LOG_INFO("Audio media is active, index=" + QString::number(media.index));

                try {
                    pjsua2::AudioMedia audMed = this->getAudioMedia(media.index);
                    pjsua2::AudDevManager& adm = pjsua2::Endpoint::instance().audDevManager();

                    int captureDev = adm.getCaptureDev();
                    int playbackDev = adm.getPlaybackDev();
                    LOG_INFO("Audio routing: capture=" + QString::number(captureDev) +
                             " playback=" + QString::number(playbackDev));

                    // 清理旧的音频连接，避免本地环回
                    pjsua2::AudioMedia& captureMedia = adm.getCaptureDevMedia();
                    pjsua2::AudioMedia& playbackMedia = adm.getPlaybackDevMedia();

                    try { captureMedia.stopTransmit(audMed); } catch (...) {}
                    try { audMed.stopTransmit(playbackMedia); } catch (...) {}
                    try { captureMedia.stopTransmit(playbackMedia); } catch (...) {}
                    try { playbackMedia.stopTransmit(audMed); } catch (...) {}
                    try { audMed.stopTransmit(captureMedia); } catch (...) {}

                    // 建立正确的连接：麦克风 → 通话音频 → 扬声器
                    captureMedia.startTransmit(audMed);
                    audMed.startTransmit(playbackMedia);

                    // 仅在通话接通后录音（通话音频含双向混音）。
                    // 外呼振铃阶段的 early media（回铃音）也会触发本回调，
                    // 此时不录音，否则未接通的呼叫也会产生录音文件。
                    // 来电只在本机接听后媒体才会激活，且回调早于 CONNECTING 状态回调
                    // （接听时 ci.state 仍为 INCOMING），因此来电无需判断状态
                    const bool answered = m_direction == CallDirection::Incoming
                                       || ci.state == PJSIP_INV_STATE_CONNECTING
                                       || ci.state == PJSIP_INV_STATE_CONFIRMED;
                    if (answered && !m_remoteRecorder && AppConfig::instance().recordingEnabled()) {
                        startRecording(audMed, captureMedia);
                    }

                } catch (const pjsua2::Error& err) {
                    LOG_ERROR("Failed to setup audio routing: " + QString::fromStdString(err.reason));
                }
            }
            else if (media.type == PJMEDIA_TYPE_VIDEO) {
                LOG_INFO("Video media is active, index=" + QString::number(media.index));
            }
        }
    }

    // 视频媒体变更（激活/挂起/重建）：统一刷新远端画面嵌入与本地预览。
    // 本回调运行在 pjsua 媒体线程且持有 PJSUA 锁，不能直接调用视频窗口 API
    //（其内部会同步等待主线程，而主线程事件泵正等 PJSUA 锁），改为交由主线程 tick 执行
    scheduleVideoRefresh();

    emit mediaStateChanged();
}

void SipCall::onCallRxOffer(pjsua2::OnCallRxOfferParam& prm)
{
    // 非 re-INVITE 的远端 offer（如 UPDATE）无法异步挂起，只能在同步回调里处理：
    // 音频通话收到带视频的 offer 时保持仅音频（视频端口置 0），不静默开启视频。
    // re-INVITE 的视频升级走 onCallRxReinvite 的用户确认流程
    if (m_videoCall || prm.opt.videoCount == 0
        || !remoteSdpHasActiveVideo(prm.offer.wholeSdp)) {
        return;
    }
    prm.opt.videoCount = 0;
    prm.opt.reqKeyframeMethod = 0;
    LOG_INFO("Remote offer requests video, keeping audio-only: " + m_remoteNumber);
}

void SipCall::onCallRxReinvite(pjsua2::OnCallRxReinviteParam& prm)
{
    // 远端 re-INVITE 携带新 SDP（如 FreeSWITCH uuid_media_reneg =PCMA,H264
    // 把进行中的音频通话升级为视频通话）。按 Linphone 做法：视频涉及隐私，
    // 不能静默接受，先挂起 re-INVITE（isAsync）弹窗让用户确认，
    // 拒绝/超时则仅音频应答（视频端口置 0），允许则先音频应答再主动发视频升级 re-INVITE
    if (m_videoCall || m_videoRenegPending
        || !remoteSdpHasActiveVideo(prm.offer.wholeSdp)) {
        // 已是视频通话 / 已有待确认请求 / 远端未请求视频：走默认协商
        // （音频通话依赖 call->opt.vid_cnt=0 自动拒绝视频流）
        return;
    }

    // 无论是否弹窗确认，本次应答都按仅音频处理（pjsua 按 vid_cnt=0 生成
    // 视频端口置 0 的 answer，不会打开摄像头/发送视频）
    prm.opt.videoCount = 0;
    prm.opt.reqKeyframeMethod = 0;

    if (!AppConfig::instance().enableH264()
        || !CallManager::instance().isActiveCall(this)) {
        // H264 关闭，或非当前活跃通话（如转接协商腿）：直接仅音频应答
        LOG_INFO("Remote re-INVITE requests video, declined audio-only: " + m_remoteNumber);
        return;
    }

    // 挂起 re-INVITE：pjsua 自动回 100 Trying 并生成仅音频 answer SDP
    //（在 onCallSdpCreated 中捕获），待用户确认后由 answerPendingVideoRequest 应答
    prm.isAsync = true;
    m_videoRenegPending = true;
    m_videoRenegAnswerSdp.clear();
    m_videoRenegAccumMs = 0;
    m_videoRenegCountdown = kVideoRequestTimeoutSec;
    LOG_INFO("Remote re-INVITE requests video, waiting for user confirmation: " + m_remoteNumber);
    emit videoRequestChanged();
}

void SipCall::onCallSdpCreated(pjsua2::OnCallSdpCreatedParam& prm)
{
    // 挂起 re-INVITE 期间 pjsua 会按仅音频设置生成 answer SDP；
    // 手动应答（Call::answer 带 sdp）时必须回传这份 SDP（remSdp 非空表示本地是应答方）
    if (m_videoRenegPending && !prm.remSdp.wholeSdp.empty()) {
        m_videoRenegAnswerSdp = prm.sdp.wholeSdp;
        LOG_INFO("Captured audio-only answer SDP for pending re-INVITE, bytes="
                 + QString::number(static_cast<int>(m_videoRenegAnswerSdp.size())));
    }
}

void SipCall::onCallTransferRequest(pjsua2::OnCallTransferRequestParam& prm)
{
    LOG_INFO("Call transfer request received");

    // 自动接受转接请求
    prm.statusCode = PJSIP_SC_OK;
}

void SipCall::onCallTransferStatus(pjsua2::OnCallTransferStatusParam& prm)
{
    LOG_INFO("Call transfer status: " + QString::number(prm.statusCode) +
             " (" + QString::fromStdString(prm.reason) + ")");

    // 转接已确认受理且进行中时，本端通话仍保持连接状态（忙转场景）
    if (m_callState == CallState::Transferring &&
        prm.statusCode >= 200 && prm.statusCode < 300) {
        setCallState(CallState::Connected);
    }

    emit transferStatusReceived(prm.statusCode);
}

// ─── 私有方法 ────────────────────────────────────────────────────────────────

void SipCall::setCallState(CallState state)
{
    if (m_callState != state) {
        m_callState = state;
        emit stateChanged();
    }
}

void SipCall::startDurationTimer()
{
    m_durationSeconds = 0;
    m_durationAccumMs = 0;
    m_countDuration = true;
    LOG_INFO("Duration counting started");
}

void SipCall::stopDurationTimer()
{
    m_countDuration = false;
}

void SipCall::tickDuration(int elapsedMs)
{
    // 自动应答倒计时：与通话计时同源，由 PJSIP 事件轮询驱动
    //（mainThreadOnly 模式下独立 QTimer 会静默失效，不可依赖）
    if (m_autoAnswerPending) {
        m_autoAnswerAccumMs += elapsedMs;
        if (m_autoAnswerAccumMs >= 1000) {
            m_autoAnswerAccumMs %= 1000;
            m_autoAnswerCountdown--;
            if (m_autoAnswerCountdown <= 0) {
                m_autoAnswerPending = false;
                LOG_INFO("Auto-answer countdown reached, answering call");
                answerCall();
            }
        }
    }

    // 视频画面嵌入/发送重试：媒体刚就绪时远端窗口可能尚未创建完成，
    // 由轮询链每 100ms 重试一次（mainThreadOnly 模式下独立 QTimer 不可靠）
    // 远端真实分辨率要等首帧解码后才确定（且可能随对端码流变化），低频轮询并更新 aspect-fit
    if (m_remoteVideoAttached) {
        m_remoteSizePollMs += elapsedMs;
        if (m_remoteSizePollMs >= 500) {
            m_remoteSizePollMs = 0;
            updateRemoteVideoSize();
        }
    }

    // 远端视频协商请求（隐私确认）：每秒递减弹窗倒计时，超时按拒绝视频处理
    //（仅音频应答挂起的 re-INVITE，保证音频通话不因未响应而断开）
    if (m_videoRenegPending) {
        m_videoRenegAccumMs += elapsedMs;
        if (m_videoRenegAccumMs >= 1000) {
            const int elapsedSec = m_videoRenegAccumMs / 1000;
            m_videoRenegAccumMs %= 1000;
            m_videoRenegCountdown -= elapsedSec;
            if (m_videoRenegCountdown <= 0) {
                LOG_INFO("Video request confirmation timed out, declining video: " + m_remoteNumber);
                answerPendingVideoRequest(false);
            }
        }
    }

    // 用户允许视频后发起视频升级 re-INVITE：上一轮 re-INVITE 的 ACK 到达后
    // invite_tsx 才清空（pjsip_inv_reinvite 要求），失败时每 500ms 重试
    if (m_videoUpgradePending) {
        m_videoUpgradeAccumMs += elapsedMs;
        if (m_videoUpgradeAccumMs >= 500) {
            m_videoUpgradeAccumMs %= 500;
            sendVideoUpgradeReinvite();
        }
    }

    if (m_videoRetryPending) {
        m_videoRetryAccumMs += elapsedMs;
        if (m_videoRetryAccumMs >= 100) {
            m_videoRetryAccumMs %= 100;
            ++m_videoRetryCount;
            if (m_videoRetryCount > 20) {
                m_videoRetryPending = false;
                LOG_WARNING("Video media refresh retry exhausted for call " + m_remoteNumber);
            } else {
                refreshVideoMedia();
            }
        }
    }

    if (!m_countDuration) {
        return;
    }
    m_durationAccumMs += elapsedMs;
    if (m_durationAccumMs >= 1000) {
        m_durationSeconds += m_durationAccumMs / 1000;
        m_durationAccumMs %= 1000;
        if (m_durationSeconds <= 2) {
            LOG_DEBUG("Duration tick: " + QString::number(m_durationSeconds) + "s");
        }
        emit durationUpdated();
    }
}

void SipCall::handleAutoAnswer(bool force)
{
    // force：对方 Answer-Mode: auto 请求时无视本地开关；否则须设置页开启
    if (!force && !AppConfig::instance().autoAnswerEnabled()) {
        return;
    }

    int delaySec = AppConfig::instance().autoAnswerDelay();
    m_autoAnswerCountdown = delaySec;
    m_autoAnswerAccumMs = 0;
    m_autoAnswerPending = true;

    LOG_INFO("Auto-answer enabled, will answer in " + QString::number(delaySec) + " seconds");
}

void SipCall::cancelAutoAnswer()
{
    if (m_autoAnswerPending) {
        m_autoAnswerPending = false;
        LOG_INFO("Auto-answer cancelled");
    }
}

// ─── 视频通话 ──────────────────────────────────────────────────────────────

void SipCall::answerPendingVideoRequest(bool allow)
{
    if (!m_videoRenegPending) {
        return;
    }
    m_videoRenegPending = false;
    m_videoRenegAccumMs = 0;
    m_videoRenegCountdown = 0;
    const std::string answerSdp = m_videoRenegAnswerSdp;
    m_videoRenegAnswerSdp.clear();

    bool answered = false;
    if (!answerSdp.empty()) {
        // 回传挂起时 pjsua 生成的仅音频 answer SDP（视频端口置 0）
        try {
            pjsua2::CallOpParam prm;
            prm.statusCode = PJSIP_SC_OK;
            prm.sdp.wholeSdp = answerSdp;
            this->answer(prm);
            LOG_INFO(QString("Pending re-INVITE answered audio-only (%1 video request): %2")
                     .arg(allow ? "allowing" : "declining", m_remoteNumber));
            answered = true;
        } catch (const pjsua2::Error& err) {
            LOG_ERROR("Failed to answer pending re-INVITE: "
                      + QString::fromStdString(err.reason));
        }
    } else {
        // 异常兜底：未捕获到 answer SDP（如远端 re-INVITE 未带 SDP），
        // 以 488 拒绝本次 re-INVITE，已建立的音频通话不受影响
        LOG_WARNING("No audio-only answer SDP captured, rejecting re-INVITE: " + m_remoteNumber);
        try {
            pjsua2::CallOpParam prm;
            prm.statusCode = PJSIP_SC_NOT_ACCEPTABLE_HERE;
            this->answer(prm);
            answered = true;
        } catch (const pjsua2::Error& err) {
            LOG_ERROR("Failed to reject pending re-INVITE: "
                      + QString::fromStdString(err.reason));
        }
    }

    if (allow && answered) {
        // 视频升级在音频应答完成后发起：需等 ACK 清空 invite_tsx，
        // 由 tickDuration 重试调用 sendVideoUpgradeReinvite
        m_videoUpgradePending = true;
        m_videoUpgradeAccumMs = 0;
        m_videoUpgradeRetryCount = 0;
    }
    emit videoRequestChanged();
}

void SipCall::sendVideoUpgradeReinvite()
{
    try {
        pjsua2::CallOpParam prm;
        pjsua2::CallSetting callSetting;
        callSetting.audioCount = 1;
        callSetting.videoCount = 1;
        callSetting.textCount = 0;
        // 与视频外呼一致：主动请求关键帧（SIP INFO + RTCP PLI），加快对端首帧恢复
        callSetting.reqKeyframeMethod = PJSUA_VID_REQ_KEYFRAME_SIP_INFO
                                      | PJSUA_VID_REQ_KEYFRAME_RTCP_PLI;
        prm.opt = callSetting;
        this->reinvite(prm);
        m_videoUpgradePending = false;
        m_videoUpgradeRetryCount = 0;
        LOG_INFO("Video upgrade re-INVITE sent to: " + m_remoteNumber);
    } catch (const pjsua2::Error& err) {
        ++m_videoUpgradeRetryCount;
        if (m_videoUpgradeRetryCount > 10) {
            m_videoUpgradePending = false;
            LOG_WARNING("Video upgrade re-INVITE failed, giving up: "
                        + QString::fromStdString(err.reason));
        } else {
            LOG_DEBUG("Video upgrade re-INVITE retry " + QString::number(m_videoUpgradeRetryCount)
                      + ": " + QString::fromStdString(err.reason));
        }
    }
}

void SipCall::detectVideoOffer()
{
    try {
        pjsua2::CallInfo ci = this->getInfo();

        bool hasVideo = (ci.remVideoCount > 0);
        if (!hasVideo) {
            auto checkMedia = [&hasVideo](const pjsua2::CallMediaInfoVector& list) {
                for (const auto& m : list) {
                    if (m.type == PJMEDIA_TYPE_VIDEO
                        && (m.status != PJSUA_CALL_MEDIA_NONE || m.dir != PJMEDIA_DIR_NONE)) {
                        hasVideo = true;
                        return;
                    }
                }
            };
            checkMedia(ci.media);
            if (!hasVideo) {
                checkMedia(ci.provMedia);
            }
        }

        if (hasVideo && !m_videoCall) {
            m_videoCall = true;
            LOG_INFO("Incoming call offers video: " + m_remoteNumber);
            emit videoStateChanged();
        }
    } catch (const pjsua2::Error& err) {
        LOG_WARNING("Failed to detect video offer: " + QString::fromStdString(err.reason));
    }
}

void SipCall::scheduleVideoRefresh()
{
    // 立即触发下一次主线程 tick 执行 refreshVideoMedia
    m_videoRetryPending = true;
    m_videoRetryAccumMs = 100;
    m_videoRetryCount = 0;
}

void SipCall::scheduleVideoRetry()
{
    if (!m_videoRetryPending) {
        m_videoRetryPending = true;
        m_videoRetryAccumMs = 0;
        m_videoRetryCount = 0;
    }
}

void SipCall::refreshVideoMedia()
{
    if (!SipEndpoint::instance().isInitialized()) {
        return;
    }

    try {
        pjsua2::CallInfo ci = this->getInfo();

        const pjsua2::CallMediaInfo* videoMedia = nullptr;
        for (const auto& media : ci.media) {
            if (media.type == PJMEDIA_TYPE_VIDEO
                && media.status == PJSUA_CALL_MEDIA_ACTIVE) {
                videoMedia = &media;
                break;
            }
        }

        if (!videoMedia) {
            // 纯音频通话没有视频媒体可等待，停止重试避免空跑
            if (!m_videoCall) {
                m_videoRetryPending = false;
            }
            // 音频通话（或视频媒体尚未激活）无需处理；若此前有视频画面则清理
            if (m_videoActive || m_remoteVideoAttached || m_localPreviewStarted) {
                LOG_INFO("Video media not active, cleaning up video surfaces");
                cleanupVideo();
            }
            return;
        }

        const bool prevVideoCall = m_videoCall;
        const bool prevVideoActive = m_videoActive;
        const bool prevRemoteVideo = m_remoteVideoAttached;
        const bool prevLocalVideo = m_localPreviewStarted;

        m_videoCall = true;
        m_videoActive = true;
        m_videoMediaIndex = static_cast<int>(videoMedia->index);

        // ─── 远端视频渲染：把 PJSIP 建好的远端窗口渲染视图嵌入 UI 容器 ───
        const bool remoteExpected = (videoMedia->dir & PJMEDIA_DIR_DECODING) != 0;
        const int winId = static_cast<int>(videoMedia->videoIncomingWindowId);
        const bool hasIncoming = remoteExpected && winId != PJSUA_INVALID_ID;
        if (hasIncoming) {
            if (!m_remoteVideoAttached || m_remoteVideoWinId != winId
                || !VideoWindowBridge::instance().isRemoteAttached()) {
                // hold/unhold 或 re-INVITE 会重建远端窗口：先解除旧画面再嵌入新窗口
                if (m_remoteVideoAttached) {
                    VideoWindowBridge::instance().detachRemoteWindow();
                    m_remoteVideoAttached = false;
                }
                pjsua_vid_win_info wi;
                pj_bzero(&wi, sizeof(wi));
                pj_status_t status = pjsua_vid_win_get_info(
                    static_cast<pjsua_vid_win_id>(winId), &wi);
                const quintptr hwnd = (status == PJ_SUCCESS)
                    ? reinterpret_cast<quintptr>(wi.hwnd.info.window) : 0;
                if (hwnd != 0 && VideoWindowBridge::instance().attachRemoteWindow(hwnd)) {
                    m_remoteVideoWinId = winId;
                    m_remoteVideoAttached = true;
                    m_videoRetryPending = false;
                    m_videoRetryAccumMs = 0;
                    m_videoRetryCount = 0;
                    LOG_INFO("Remote video attached, winId=" + QString::number(winId));
                } else {
                    LOG_WARNING("Failed to attach remote video window, winId="
                                + QString::number(winId)
                                + ", getInfo status=" + QString::number(status));
                    m_remoteVideoAttached = false;
                    m_remoteVideoWinId = PJSUA_INVALID_ID;
                    scheduleVideoRetry();
                }
            }
        } else if (m_remoteVideoAttached) {
            VideoWindowBridge::instance().detachRemoteWindow();
            m_remoteVideoAttached = false;
            m_remoteVideoWinId = PJSUA_INVALID_ID;
        } else if (remoteExpected && winId == PJSUA_INVALID_ID) {
            // 视频接收方向已协商但窗口尚未创建：稍后重试
            scheduleVideoRetry();
        }

        // ─── 本地视频采集与预览 ────────────────────────────────────────────
        const bool answered = m_direction == CallDirection::Incoming
                           || ci.state == PJSIP_INV_STATE_CONNECTING
                           || ci.state == PJSIP_INV_STATE_CONFIRMED;
        const bool hasOutgoing = answered && (videoMedia->dir & PJMEDIA_DIR_ENCODING) != 0;
        if (hasOutgoing) {
            int desiredDev = VideoDeviceManager::instance().currentCaptureDeviceId();
            if (desiredDev < 0) {
                desiredDev = static_cast<int>(videoMedia->videoCapDev);
            }
            // 确保视频流采集设备与当前选择的摄像头一致（首次协商/切换后修正）
            if (desiredDev >= 0 && static_cast<int>(videoMedia->videoCapDev) != desiredDev) {
                try {
                    pjsua2::CallVidSetStreamParam param;
                    param.medIdx = m_videoMediaIndex;
                    param.capDev = static_cast<pjmedia_vid_dev_index>(desiredDev);
                    this->vidSetStream(PJSUA_CALL_VID_STRM_CHANGE_CAP_DEV, param);
                } catch (const pjsua2::Error& err) {
                    LOG_WARNING("Failed to align video capture device: "
                                + QString::fromStdString(err.reason));
                }
            }
            if (!m_localPreviewStarted) {
                startLocalPreview(desiredDev);
            }
            // 未静音时确保视频流处于发送状态（幂等，覆盖 hold/unhold 后流被暂停的情况）
            if (m_localPreviewStarted && !m_videoMuted) {
                try {
                    pjsua2::CallVidSetStreamParam param;
                    param.medIdx = m_videoMediaIndex;
                    param.dir = PJMEDIA_DIR_ENCODING_DECODING;
                    this->vidSetStream(PJSUA_CALL_VID_STRM_START_TRANSMIT, param);
                    if (!m_videoTransmitting) {
                        m_videoTransmitting = true;
                        LOG_INFO("Video transmit started, mediaIndex="
                                 + QString::number(m_videoMediaIndex));
                    }
                } catch (const pjsua2::Error& err) {
                    LOG_WARNING("Failed to start video transmit: "
                                + QString::fromStdString(err.reason));
                }
            }
        } else if (m_localPreviewStarted) {
            // 未接通或方向不允许发送：不需要本地预览
            stopLocalPreview();
        }

        if (m_videoCall != prevVideoCall || m_videoActive != prevVideoActive
            || m_remoteVideoAttached != prevRemoteVideo
            || m_localPreviewStarted != prevLocalVideo) {
            emit videoStateChanged();
        }
    } catch (const pjsua2::Error& err) {
        LOG_WARNING("refreshVideoMedia failed: " + QString::fromStdString(err.reason));
    }
}

void SipCall::updateRemoteVideoSize()
{
    if (m_videoMediaIndex < 0 || !SipEndpoint::instance().isInitialized()) {
        return;
    }
    pjsua_call_info ci;
    if (pjsua_call_get_info(getId(), &ci) != PJ_SUCCESS
        || static_cast<unsigned>(m_videoMediaIndex) >= ci.media_cnt) {
        return;
    }
    const pjsua_call_media_info& mi = ci.media[m_videoMediaIndex];
    if (mi.type != PJMEDIA_TYPE_VIDEO || mi.stream.vid.dec_slot == PJSUA_INVALID_ID) {
        return;
    }
    pjsua_vid_conf_port_info pi;
    if (pjsua_vid_conf_get_port_info(mi.stream.vid.dec_slot, &pi) != PJ_SUCCESS
        || pi.format.type != PJMEDIA_TYPE_VIDEO) {
        return;
    }
    const int w = static_cast<int>(pi.format.det.vid.size.w);
    const int h = static_cast<int>(pi.format.det.vid.size.h);
    if (w <= 0 || h <= 0 || (w == m_remoteVideoW && h == m_remoteVideoH)) {
        return;
    }
    m_remoteVideoW = w;
    m_remoteVideoH = h;
    LOG_INFO("Remote video decoded size: " + QString::number(w) + "x" + QString::number(h));
    VideoWindowBridge::instance().setRemoteVideoSize(w, h);
}

void SipCall::startLocalPreview(int devId)
{
    if (m_localPreviewStarted || !SipEndpoint::instance().isInitialized()) {
        return;
    }
    if (devId < 0) {
        devId = VideoDeviceManager::instance().currentCaptureDeviceId();
    }
    if (devId < 0) {
        LOG_WARNING("No camera capture device available for video preview");
        return;
    }

    // 防御：该设备若已有残留预览窗口，先停掉，避免 create_vid_win 走
    // “PREVIEW 窗口已存在”分支
    const pjmedia_vid_dev_index devIndex = static_cast<pjmedia_vid_dev_index>(devId);
    if (pjsua_vid_preview_get_win(devIndex) != PJSUA_INVALID_ID) {
        pj_status_t stopStatus = pjsua_vid_preview_stop(devIndex);
        LOG_WARNING("Stopped stale preview for device " + QString::number(devId)
                    + ", status=" + QString::number(stopStatus));
    }

    // 不传 wnd（OUTPUT_WINDOW）：PJSIP 2.17 Metal 渲染器 metal_init_view 中
    // param 与 strm->param 为同一结构，先把 window 覆写为 MTKView 自身后再调
    // set_cap(OUTPUT_WINDOW)，导致 “Cannot add view as subview of itself” 崩溃。
    // 改为让 Metal 自建预览窗口，随后提取其中 MTKView 嵌入本地预览容器。
    pjsua_vid_preview_param prm;
    pjsua_vid_preview_param_default(&prm);
    prm.show = PJ_TRUE;
    prm.wnd_flags = 0;
    prm.rend_id = PJMEDIA_VID_DEFAULT_RENDER_DEV;
    // 采集分辨率：未指定时 PJSIP 取默认值；darwin 采集在 stride != 宽度 时 NV12→I420
    // 转换会错位（画面重复成左右两个人），指定前需用 VideoCaptureSize 实测
    const QByteArray capSize = qgetenv("VOICE9_VIDEO_CAP_SIZE");   // 例如 960x540，仅调试用
    if (!capSize.isEmpty()) {
        const QList<QByteArray> wh = capSize.split('x');
        if (wh.size() == 2 && wh[0].toInt() > 0 && wh[1].toInt() > 0) {
            pjmedia_format_init_video(&prm.format, PJMEDIA_FORMAT_I420,
                                      wh[0].toUInt(), wh[1].toUInt(), 30, 1);
            LOG_INFO("Video capture size override: " + QString::fromUtf8(capSize));
        }
    }

    pj_status_t status = pjsua_vid_preview_start(devIndex, &prm);
    if (status != PJ_SUCCESS) {
        LOG_ERROR("Failed to start local video preview, devId=" + QString::number(devId)
                  + ", status=" + QString::number(status));
        return;
    }

    const pjsua_vid_win_id winId = pjsua_vid_preview_get_win(devIndex);
    pjsua_vid_win_info wi;
    pj_bzero(&wi, sizeof(wi));
    pj_status_t infoStatus = (winId != PJSUA_INVALID_ID)
        ? pjsua_vid_win_get_info(winId, &wi) : PJ_EINVALIDOP;
    const quintptr hwnd = (infoStatus == PJ_SUCCESS)
        ? reinterpret_cast<quintptr>(wi.hwnd.info.window) : 0;
    if (infoStatus == PJ_SUCCESS) {
        VideoWindowBridge::instance().setLocalVideoSize(
            static_cast<int>(wi.size.w), static_cast<int>(wi.size.h));
        LOG_INFO("Local preview video size: " + QString::number(wi.size.w) + "x"
                 + QString::number(wi.size.h));
    }
    const bool embedded = hwnd != 0
        && VideoWindowBridge::instance().attachLocalWindow(hwnd);
    if (!embedded) {
        // 非 macOS 平台或未能提取：保留 PJSIP 独立预览窗口继续工作，不算失败
        LOG_WARNING("Local preview not embedded, devId=" + QString::number(devId)
                    + ", winId=" + QString::number(static_cast<int>(winId))
                    + ", hwnd=0x" + QString::number(static_cast<qulonglong>(hwnd), 16)
                    + ", infoStatus=" + QString::number(infoStatus));
    }

    m_localPreviewStarted = true;
    m_localPreviewDevId = devId;
    m_localVideoWinId = static_cast<int>(winId);
    LOG_INFO("Local video preview started, devId=" + QString::number(devId)
             + ", winId=" + QString::number(m_localVideoWinId)
             + ", embedded=" + (embedded ? "1" : "0"));
}

void SipCall::stopLocalPreview()
{
    if (!m_localPreviewStarted) {
        return;
    }

    const int devId = m_localPreviewDevId;
    m_localPreviewStarted = false;
    m_localPreviewDevId = PJMEDIA_VID_INVALID_DEV;
    m_localVideoWinId = PJSUA_INVALID_ID;

    if (SipEndpoint::instance().isInitialized() && devId >= 0) {
        pj_status_t status = pjsua_vid_preview_stop(static_cast<pjmedia_vid_dev_index>(devId));
        if (status != PJ_SUCCESS) {
            LOG_WARNING("pjsua_vid_preview_stop failed, devId=" + QString::number(devId)
                        + ", status=" + QString::number(status));
        }
    }
    VideoWindowBridge::instance().detachLocalWindow();
    LOG_INFO("Local video preview stopped, devId=" + QString::number(devId));
}

void SipCall::cleanupVideo()
{
    m_videoRetryPending = false;
    m_videoRetryAccumMs = 0;
    m_videoRetryCount = 0;

    const bool hadLocal = m_localPreviewStarted;
    const bool hadRemote = m_remoteVideoAttached;
    const bool hadActive = m_videoActive;

    stopLocalPreview();

    VideoWindowBridge::instance().detachRemoteWindow();
    m_remoteVideoAttached = false;
    m_remoteVideoWinId = PJSUA_INVALID_ID;
    m_localVideoWinId = PJSUA_INVALID_ID;
    m_videoActive = false;
    m_videoMediaIndex = -1;
    m_videoTransmitting = false;
    m_remoteVideoW = 0;
    m_remoteVideoH = 0;
    m_remoteSizePollMs = 0;

    if (hadLocal || hadRemote || hadActive) {
        LOG_INFO("Video resources cleaned up for call " + m_remoteNumber);
        emit videoStateChanged();
    }
}

bool SipCall::switchVideoCaptureDevice(int devId)
{
    if (devId < 0 || !m_videoActive || m_videoMediaIndex < 0
        || !SipEndpoint::instance().isInitialized()) {
        LOG_WARNING("switchVideoCaptureDevice skipped: video not active, devId="
                    + QString::number(devId));
        return false;
    }
    if (m_localPreviewStarted && devId == m_localPreviewDevId) {
        LOG_INFO("Camera already in use, devId=" + QString::number(devId));
        return true;
    }

    try {
        // 1. 先停发：cap_win_id 置为无效，确保后续 CHANGE_CAP_DEV 走“仅改字段”路径，
        //    避免 pjsua 内部复杂切换/自建窗口（窗口参数与嵌入式渲染约定不一致）
        if (m_videoTransmitting) {
            pjsua2::CallVidSetStreamParam stopParam;
            stopParam.medIdx = m_videoMediaIndex;
            this->vidSetStream(PJSUA_CALL_VID_STRM_STOP_TRANSMIT, stopParam);
            m_videoTransmitting = false;
        }

        // 2. 切换视频流采集设备（流未启动时仅更新 capDev 字段）
        {
            pjsua2::CallVidSetStreamParam devParam;
            devParam.medIdx = m_videoMediaIndex;
            devParam.capDev = static_cast<pjmedia_vid_dev_index>(devId);
            this->vidSetStream(PJSUA_CALL_VID_STRM_CHANGE_CAP_DEV, devParam);
        }

        // 3. 重建本地预览窗口：旧设备窗口销毁，新设备窗口嵌入容器
        if (m_localPreviewStarted) {
            stopLocalPreview();
            startLocalPreview(devId);
        } else if (!m_videoMuted) {
            startLocalPreview(devId);
        }

        // 4. 恢复发送
        if (m_videoTransmitting == false && !m_videoMuted && m_localPreviewStarted) {
            pjsua2::CallVidSetStreamParam startParam;
            startParam.medIdx = m_videoMediaIndex;
            startParam.dir = PJMEDIA_DIR_ENCODING_DECODING;
            this->vidSetStream(PJSUA_CALL_VID_STRM_START_TRANSMIT, startParam);
            m_videoTransmitting = true;
        }

        LOG_INFO(QString("Video capture device switched to devId=%1 (preview=%2, transmitting=%3)")
                 .arg(devId)
                 .arg(m_localPreviewStarted ? "on" : "off")
                 .arg(m_videoTransmitting ? "on" : "off"));
        emit videoStateChanged();
        return m_localPreviewStarted;
    } catch (const pjsua2::Error& err) {
        LOG_ERROR("Failed to switch video capture device: "
                  + QString::fromStdString(err.reason));
        return false;
    }
}

// ─── 通话录音 ────────────────────────────────────────────────────────────────

void SipCall::startRecording(pjsua2::AudioMedia& callAudio, pjsua2::AudioMedia& micAudio)
{
    try {
        QString dir = StorageManager::dailyRecordDir();

        // 文件名: 时分秒_主叫_被叫_<V9-CALL-ID 或 毫秒时间戳>.wav
        // 多账号体系：本机号码取自通话所属账号（AppConfig::sipUsername 是单账号遗留字段，已废弃）
        QString localNumber = m_sipAccount ? m_sipAccount->username()
                                           : AppConfig::instance().sipUsername();
        QString caller;
        QString callee;
        if (m_direction == CallDirection::Incoming) {
            caller = m_remoteNumber;                                     // 对方为主叫
            callee = localNumber;                                        // 本地账号为被叫
        } else {
            caller = localNumber;                                        // 本地账号为主叫
            callee = m_remoteNumber;                                     // 对方为被叫
        }

        // 优先使用 Kamailio 透传的 V9-CALL-ID，未携带则回退到毫秒时间戳
        QString idPart = !m_callIdTag.isEmpty()
            ? StorageManager::sanitizeFileName(m_callIdTag)
            : QString::number(QDateTime::currentMSecsSinceEpoch());

        QString timePrefix = QDateTime::currentDateTime().toString("yyyy-MM-dd_HH-mm-ss");
        QString fileName = timePrefix + "_" +
                           StorageManager::sanitizeFileName(caller) + "_" +
                           StorageManager::sanitizeFileName(callee) + "_" +
                           idPart + ".wav";

        m_recordingFilePath = dir + "/" + fileName;
        // 双声道开关由设置决定：开启时左右声道分别录到两个单声道临时文件，
        // 通话结束后交织合并（见 mergeStereoRecording）；关闭时麦克风和对方语音
        // 混音后录进同一个单声道文件。
        // m_micRecordingPath 留空作为单声道模式的标记（stopRecording 据此判断）
#ifdef VOICE9_HAS_SNDFILE
        const bool stereo = AppConfig::instance().recordingStereo();
#else
        // 未链接 libsndfile（如 Windows 未配置）无法合并双声道，
        // 无论设置如何都按单声道混音录制，保证自己和对方的声音都在
        const bool stereo = false;
#endif
        m_micRecordingPath.clear();
        m_remoteRecordingPath = stereo ? (dir + "/." + fileName + ".remote.wav")
                                        : m_recordingFilePath;

        if (stereo) {
            m_micRecordingPath = dir + "/." + fileName + ".mic.wav";
            m_micRecorder = new pjsua2::AudioMediaRecorder();
            m_micRecorder->createRecorder(m_micRecordingPath.toStdString());
            micAudio.startTransmit(*m_micRecorder);     // 左声道：本机麦克风
        }

        m_remoteRecorder = new pjsua2::AudioMediaRecorder();
        m_remoteRecorder->createRecorder(m_remoteRecordingPath.toStdString());
        callAudio.startTransmit(*m_remoteRecorder);     // 右声道：对方语音（单声道模式下即最终文件）
        if (!stereo) {
            // 单声道：会议桥会把同一 sink 的多路来源混音，麦克风也接进来，
            // 这样单个文件里同时有自己和对方的声音
            micAudio.startTransmit(*m_remoteRecorder);
        }

        LOG_INFO(QString("Recording started (%1): ").arg(stereo ? "stereo" : "mono") + m_recordingFilePath);

    } catch (const pjsua2::Error& err) {
        LOG_ERROR("Failed to start recording: " + QString::fromStdString(err.reason));
        if (m_micRecorder) {
            delete m_micRecorder;
            m_micRecorder = nullptr;
        }
        if (m_remoteRecorder) {
            delete m_remoteRecorder;
            m_remoteRecorder = nullptr;
        }
        m_recordingFilePath.clear();
        m_micRecordingPath.clear();
        m_remoteRecordingPath.clear();
    }
}

void SipCall::stopRecording()
{
    if (!m_remoteRecorder && !m_micRecorder) {
        return;
    }

    // 销毁 recorder 会断开与会议桥的连接。注意：pjsua_recorder_destroy()
    // 只是提交销毁请求，真正关闭文件、回填 wav 头 data 长度（pjmedia
    // file_on_destroy）发生在 PJSIP 会议桥下一次时钟 tick/事件轮询时，
    // 不在 delete 这一刻同步完成。若在此立即读取临时文件，data 长度仍为 0，
    // libsndfile 会读出 0 帧 —— 因此合并操作必须延迟到下一轮事件循环之后
    delete m_micRecorder;
    m_micRecorder = nullptr;
    delete m_remoteRecorder;
    m_remoteRecorder = nullptr;

    LOG_INFO("Recording stopped: " + m_recordingFilePath);
    // 单声道模式（设置里关闭了双声道）：startRecording 时 m_micRecordingPath 留空，
    // m_remoteRecordingPath 本身就是最终文件路径，录音端口销毁后即是完整文件，无需合并
    const bool isStereoSession = !m_micRecordingPath.isEmpty();
#ifdef VOICE9_HAS_SNDFILE
    if (isStereoSession) {
        // 值捕获，不依赖 this：SipCall 可能已被 CallManager deleteLater
        const QString micPath = m_micRecordingPath;
        const QString remotePath = m_remoteRecordingPath;
        const QString outPath = m_recordingFilePath;
        // 上下文对象用主线程的 CallManager：stopRecording 可能由 PJSIP 传输层回调
        // 线程触发（如入站 BYE），该线程没有 Qt 事件循环，无上下文的 singleShot 永远
        // 不会触发、合并丢失（临时文件残留、无最终 wav、History 无播放按钮）。
        // 指定主线程上下文后，lambda 被排队到主线程事件循环执行，保证合并一定发生
        QTimer::singleShot(300, &CallManager::instance(), [micPath, remotePath, outPath]() {
            mergeStereoRecording(micPath, remotePath, outPath);
            // 通话结束写历史记录时，合并还没完成，播放按钮当时查不到文件、不会显示；
            // 合并完成后补一次刷新信号，History/Contacts 重新检测文件是否存在
            CallManager::instance().notifyRecordingReady();
        });
    }
#else
    // 未链接 libsndfile 时 startRecording 一律按单声道混音录制（isStereoSession 恒为 false），
    // 文件已是最终产物，无需任何处理
    Q_UNUSED(isStereoSession)
#endif
    m_lastRecordingFile = m_recordingFilePath;
    m_recordingFilePath.clear();

    // 录音结束后清理超过保留天数的历史目录（0 = 不限制，由 cleanupRecordings 内部处理）
    StorageManager::cleanupRecordings(AppConfig::instance().recordingKeepDays());
}

#ifdef VOICE9_HAS_SNDFILE
namespace {
// libsndfile 的 sf_open(const char*) 在 Windows 上按系统 ANSI codepage 解析路径，
// 不是 UTF-8；用户目录含中文时（Windows 下很常见）会导致路径乱码、打开失败。
// Windows 下改用 sf_wchar_open（宽字符，Unicode 安全），其他平台 sf_open 本身即
// 按本地 locale/UTF-8 处理，无需特殊处理
SNDFILE* openSndFile(const QString& path, int mode, SF_INFO* info)
{
#ifdef Q_OS_WIN
    return sf_wchar_open(reinterpret_cast<const wchar_t*>(path.utf16()), mode, info);
#else
    return sf_open(path.toUtf8().constData(), mode, info);
#endif
}
}

// 将左（麦克风）右（对方）两个单声道临时文件按样本交织合并为一个立体声 wav。
// 合并失败时（文件损坏等）兜底保留对方语音单声道录音，不丢录音。
// 静态函数：由 stopRecording 通过 QTimer::singleShot 延迟调用，此时 SipCall
// 对象可能已被销毁，因此不依赖 this，所有路径以参数值传入
void SipCall::mergeStereoRecording(const QString& micPath, const QString& remotePath,
                                    const QString& outPath)
{
    SF_INFO micInfo{};
    SF_INFO remoteInfo{};
    SNDFILE* micFile = openSndFile(micPath, SFM_READ, &micInfo);
    SNDFILE* remoteFile = openSndFile(remotePath, SFM_READ, &remoteInfo);

    auto cleanupTemps = [&micFile, &remoteFile, &micPath, &remotePath]() {
        if (micFile) sf_close(micFile);
        if (remoteFile) sf_close(remoteFile);
        QFile::remove(micPath);
        QFile::remove(remotePath);
    };

    if (!micFile || !remoteFile || micInfo.channels != 1 || remoteInfo.channels != 1) {
        LOG_ERROR("Failed to open mic/remote recording for merging, falling back to remote-only");
        if (remoteFile && remoteInfo.channels == 1) {
            // 对方声音文件可用：直接作为最终录音（单声道兜底）
            sf_close(remoteFile);
            remoteFile = nullptr;
            if (micFile) { sf_close(micFile); micFile = nullptr; }
            QFile::remove(outPath);
            QFile::rename(remotePath, outPath);
            QFile::remove(micPath);
        } else {
            cleanupTemps();
        }
        return;
    }

    SF_INFO outInfo{};
    outInfo.samplerate = remoteInfo.samplerate;
    outInfo.channels = 2;
    outInfo.format = SF_FORMAT_WAV | SF_FORMAT_PCM_16;

    SNDFILE* outFile = openSndFile(outPath, SFM_WRITE, &outInfo);
    if (!outFile) {
        LOG_ERROR("Failed to create merged stereo recording file: " + outPath);
        cleanupTemps();
        return;
    }

    constexpr sf_count_t kChunkFrames = 4096;
    std::vector<short> micBuf(kChunkFrames), remoteBuf(kChunkFrames);
    std::vector<short> stereoBuf(kChunkFrames * 2);

    sf_count_t micRead = 0;
    sf_count_t remoteRead = 0;
    do {
        micRead = sf_read_short(micFile, micBuf.data(), kChunkFrames);
        remoteRead = sf_read_short(remoteFile, remoteBuf.data(), kChunkFrames);
        const sf_count_t frames = std::max(micRead, remoteRead);
        if (frames == 0) break;

        for (sf_count_t i = 0; i < frames; ++i) {
            stereoBuf[i * 2]     = i < micRead ? micBuf[i] : 0;     // 左：本机麦克风
            stereoBuf[i * 2 + 1] = i < remoteRead ? remoteBuf[i] : 0; // 右：对方语音
        }
        sf_write_short(outFile, stereoBuf.data(), frames * 2);
    } while (micRead == kChunkFrames || remoteRead == kChunkFrames);

    sf_close(outFile);
    cleanupTemps();

    LOG_INFO("Merged stereo recording: " + outPath);
}
#endif // VOICE9_HAS_SNDFILE

// ─── 动态编解码器管理 ───────────────────────────────────────────────────────
// 音频通话时临时禁用视频编解码器，确保 SDP 不包含 H264/VP8 等视频 codec。
// 通话发起后立即恢复原始优先级，不影响后续视频通话。

void SipCall::saveVideoCodecPriorities()
{
    m_savedVideoCodecPriorities.clear();
    try {
        pjsua2::Endpoint& ep = pjsua2::Endpoint::instance();
        // 视频编解码器必须用独立接口枚举（codecEnum2 仅包含音频 codec）
        pjsua2::CodecInfoVector2 codecs = ep.videoCodecEnum2();
        for (const auto& codec : codecs) {
            if (codec.priority > 0) {
                CodecPriority cp;
                cp.codecId = codec.codecId;
                cp.priority = codec.priority;
                m_savedVideoCodecPriorities.push_back(cp);
            }
        }
        if (!m_savedVideoCodecPriorities.empty()) {
            LOG_INFO(QString("Saved %1 video codec priorities for audio-only call")
                     .arg(m_savedVideoCodecPriorities.size()));
        }
    } catch (const pjsua2::Error& err) {
        LOG_ERROR("Failed to save video codec priorities: " + QString::fromStdString(err.reason));
    }
}

void SipCall::disableVideoCodecs()
{
    try {
        pjsua2::Endpoint& ep = pjsua2::Endpoint::instance();
        for (const auto& cp : m_savedVideoCodecPriorities) {
            ep.videoCodecSetPriority(cp.codecId, 0);
            LOG_INFO("Disabled video codec: " + QString::fromStdString(cp.codecId));
        }
    } catch (const pjsua2::Error& err) {
        LOG_ERROR("Failed to disable video codecs: " + QString::fromStdString(err.reason));
    }
}

void SipCall::restoreVideoCodecPriorities()
{
    try {
        pjsua2::Endpoint& ep = pjsua2::Endpoint::instance();
        for (const auto& cp : m_savedVideoCodecPriorities) {
            ep.videoCodecSetPriority(cp.codecId, static_cast<pj_uint8_t>(cp.priority));
            LOG_INFO("Restored video codec " + QString::fromStdString(cp.codecId) +
                     " priority=" + QString::number(cp.priority));
        }
        m_savedVideoCodecPriorities.clear();
    } catch (const pjsua2::Error& err) {
        LOG_ERROR("Failed to restore video codec priorities: " + QString::fromStdString(err.reason));
    }
}
