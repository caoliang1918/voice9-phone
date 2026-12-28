#pragma once

#include <QObject>
#include <QString>
#include <QTimer>
#include <QVariantMap>
#include "pjsua2_compat.h"

class SipAccount;

/**
 * @brief SIP 通话会话管理
 *
 * 继承 pjsua2::Call，管理单个通话的完整生命周期。
 * 支持呼叫、接听、挂断、转接、保持、静音等操作。
 * 包含自动应答逻辑。
 */
class SipCall : public QObject, public pjsua2::Call
{
    Q_OBJECT

public:
    enum class CallDirection {
        Incoming,
        Outgoing
    };

    enum class CallState {
        Idle,
        Calling,        // 正在呼叫（外呼）
        Ringing,        // 来电振铃
        Connecting,     // 正在连接
        Connected,      // 通话中
        OnHold,         // 保持中
        Transferring,   // 转接中
        Disconnecting,  // 正在挂断
        Disconnected    // 已挂断
    };

    explicit SipCall(pjsua2::Account& acc, int callId = PJSUA_INVALID_ID);
    ~SipCall() override;

    /**
     * @brief 本通话所属的 SIP 账号（多账号场景下转接等后续操作须复用同一账号）
     */
    SipAccount* sipAccount() const { return m_sipAccount; }

    // ─── 通话操作 ────────────────────────────────────────────────────────────

    /**
     * @brief 发起外呼
     * @param destination 目标号码或 SIP URI
     * @param videoEnabled 是否启用视频（true=视频通话带H264，false=纯音频不带H264）
     */
    bool makeCall(const QString& destination, bool videoEnabled = false);

    /**
     * @brief 接听来电
     */
    void answerCall();

    /**
     * @brief 挂断通话
     */
    void hangupCall();

    /**
     * @brief 忙转到目标号码（REFER 后本端立即挂断）
     * @param target 忙转目标号码
     */
    void deflectCall(const QString& target);

    /**
     * @brief 协商式转接（attended transfer）：在本通话 dialog 内发 REFER + Replaces，
     *        让对端与协商呼叫（destCall）的对端桥接。
     *        由 CallManager 在协商呼叫接通后对原通话调用。
     * @return REFER 是否成功发出（防止重复发送）
     */
    bool transferReplaces(SipCall& destCall);

    /**
     * @brief 保持通话
     */
    void holdCall();

    /**
     * @brief 恢复通话
     */
    void resumeCall();

    /**
     * @brief 静音/取消静音音频（麦克风：归零发送电平，对端听不到本端）
     */
    void muteAudio(bool mute);

    /**
     * @brief 静音/取消静音对端声音（扬声器：归零接收电平，本端听不到对端）
     */
    void muteSpeaker(bool mute);

    /**
     * @brief 静音/取消静音视频（停发/恢复，本地预览保留）
     */
    void muteVideo(bool mute);

    /**
     * @brief 切换视频采集设备（通话中热切换，不重协商）
     * @param devId PJSIP 真实采集设备 ID
     * @return 是否切换成功
     */
    bool switchVideoCaptureDevice(int devId);

    /**
     * @brief 发送 DTMF 信号
     */
    void sendDtmf(const QString& digits);

    // ─── 状态查询 ────────────────────────────────────────────────────────────

    CallState callState() const { return m_callState; }
    CallDirection direction() const { return m_direction; }
    QString remoteNumber() const { return m_remoteNumber; }
    QString remoteName() const { return m_remoteName; }
    int durationSeconds() const { return m_durationSeconds; }
    bool isAudioMuted() const { return m_audioMuted; }
    bool isVideoMuted() const { return m_videoMuted; }
    bool isOnHold() const { return m_callState == CallState::OnHold; }
    bool isAutoAnswering() const { return m_autoAnswerPending; }

    // ─── 视频状态 ────────────────────────────────────────────────────────────

    // 本通话是否为视频通话（外呼显式指定，或来电 SDP 含视频媒体）
    bool isVideoCall() const { return m_videoCall; }
    // 视频媒体是否已激活（协商成功、可收发视频）
    bool isVideoActive() const { return m_videoActive; }
    // 远端视频画面是否已嵌入 UI 容器
    bool hasRemoteVideo() const { return m_remoteVideoAttached; }
    // 本地预览是否已启动并嵌入 UI 容器
    bool hasLocalVideo() const { return m_localPreviewStarted; }

    // ─── 远端视频协商请求（隐私确认）────────────────────────────────────────

    // 是否有待用户确认的远端视频协商请求（服务器端 re-INVITE 请求升级视频）
    bool hasPendingVideoRequest() const { return m_videoRenegPending; }

    /**
     * @brief 用户确认/拒绝远端的视频协商请求（Linphone 风格隐私确认）
     * @param allow true=允许视频（先音频应答保证通话不断，再发视频升级 re-INVITE）
     *              false=拒绝视频，仅音频应答
     */
    void answerPendingVideoRequest(bool allow);

    // 断开原因（SIP 状态码 + 原因文本）
    int disconnectCode() const { return m_disconnectCode; }
    QString disconnectReason() const { return m_disconnectReason; }
    bool isLocalHangup() const { return m_localHangup; }

    // 最近一次 makeCall 失败是否为声卡（麦克风/扬声器）故障，供 UI 给出准确提示
    bool lastErrorIsAudioDevice() const { return m_lastErrorIsAudioDevice; }

    void setDirection(CallDirection dir) { m_direction = dir; }

    // 协商转接的协商呼叫标记（Transfer 第一阶段拨给转接目标的那通呼叫）
    bool isTransferConsult() const { return m_transferConsult; }
    // 本通通话的录音文件（录音停止后仍保留，供通话记录绑定；未录音为空）
    QString recordingFile() const { return m_lastRecordingFile; }
    void setTransferConsult(bool v) { m_transferConsult = v; }
    void setRemoteNumber(const QString& number) { m_remoteNumber = number; }
    void setRemoteName(const QString& name) { m_remoteName = name; }

    /**
     * @brief 设置 Kamailio 透传的 V9-CALL-ID（用于录音文件命名）
     */
    void setCallIdTag(const QString& tag) { m_callIdTag = tag; }

    /**
     * @brief 置为振铃状态（来电时由 CallManager 调用）
     */
    void setRinging() { setCallState(CallState::Ringing); }

    /**
     * @brief 检测来电 SDP 是否携带视频 offer（有则置 m_videoCall 并通知）
     */
    void detectVideoOffer();

    /**
     * @brief 清理视频资源（停止本地预览、解除远端画面嵌入、重置视频状态）
     */
    void cleanupVideo();

    /**
     * @brief 向主叫发送 180 Ringing 响应
     */
    void sendRinging();

    /**
     * @brief 启动自动应答倒计时
     * @param force true 时无视设置页开关强制应答（对方 Answer-Mode: auto 请求）
     */
    void startAutoAnswer(bool force = false) { handleAutoAnswer(force); }

    /**
     * @brief 获取音频流实时统计（参考 Linphone 通话信息面板）
     *
     * 返回 codec/上下行带宽/IP 系列/收发丢包率/抖动等，供 UI 展示。
     */
    QVariantMap audioStats();

    // ─── pjsua2::Call 回调 ──────────────────────────────────────────────────

    void onCallState(pjsua2::OnCallStateParam& prm) override;
    void onCallMediaState(pjsua2::OnCallMediaStateParam& prm) override;
    void onCallRxOffer(pjsua2::OnCallRxOfferParam& prm) override;
    void onCallRxReinvite(pjsua2::OnCallRxReinviteParam& prm) override;
    void onCallSdpCreated(pjsua2::OnCallSdpCreatedParam& prm) override;
    void onCallTransferRequest(pjsua2::OnCallTransferRequestParam& prm) override;
    void onCallTransferStatus(pjsua2::OnCallTransferStatusParam& prm) override;

    /**
     * @brief 通话计时累加（由 SipEndpoint 事件轮询驱动）
     * @param elapsedMs 距上次调用的经过毫秒数
     */
    void tickDuration(int elapsedMs);

signals:
    void stateChanged();
    void mediaStateChanged();
    void durationUpdated();
    void videoStateChanged();
    // 远端视频协商请求状态变化（弹窗显示/关闭）
    void videoRequestChanged();
    // REFER 转接受理状态（SIP 状态码，2xx 表示服务端已受理）
    void transferStatusReceived(int statusCode);

private:
    void setCallState(CallState state);
    void startDurationTimer();
    void stopDurationTimer();
    void handleAutoAnswer(bool force = false);
    void cancelAutoAnswer();

    // 动态编解码器管理：音频通话时临时禁用视频 codec，避免 SDP 携带 H264
    void saveVideoCodecPriorities();
    void restoreVideoCodecPriorities();
    void disableVideoCodecs();

    // 视频通话：媒体状态刷新、本地预览与远端画面嵌入
    void refreshVideoMedia();
    void updateRemoteVideoSize();
    void startLocalPreview(int devId);
    void stopLocalPreview();
    void scheduleVideoRefresh();
    void scheduleVideoRetry();
    // 用户允许视频后，等上一轮 re-INVITE 的 ACK 到达再发起带视频的 re-INVITE
    void sendVideoUpgradeReinvite();

    // 通话录音（双声道：左=本机麦克风，右=对方语音）
    void startRecording(pjsua2::AudioMedia& callAudio, pjsua2::AudioMedia& micAudio);
    void stopRecording();

    CallState m_callState = CallState::Idle;
    CallDirection m_direction = CallDirection::Outgoing;
    SipAccount* m_sipAccount = nullptr; // 所属账号（构造时由 acc 转型保存）
    QString m_remoteNumber;
    QString m_remoteName;
    int m_durationSeconds = 0;
    bool m_countDuration = false;
    int m_durationAccumMs = 0;
    bool m_audioMuted = false;
    bool m_videoMuted = false;

    // ─── 视频通话状态 ──────────────────────────────────────────────────────────
    bool m_videoCall = false;            // 本通话为视频通话
    bool m_videoActive = false;          // 视频媒体已激活
    bool m_remoteVideoAttached = false;  // 远端画面已嵌入容器
    bool m_localPreviewStarted = false;  // 本地预览已启动
    bool m_videoTransmitting = false;    // 视频流处于发送状态
    int  m_videoMediaIndex = -1;         // 视频媒体在 SDP 中的 index
    int  m_localPreviewDevId = -1;       // 预览使用的采集设备 ID（PJMEDIA_VID_INVALID_DEV）
    int  m_remoteVideoWinId = -1;        // 远端视频窗口 ID（PJSUA_INVALID_ID）
    int  m_localVideoWinId = -1;         // 本地预览窗口 ID（PJSUA_INVALID_ID）

    // ─── 远端视频协商请求（隐私确认）───────────────────────────────────────────
    // 收到带视频的 re-INVITE 时挂起事务（isAsync），先让用户确认是否允许视频。
    // 挂起期间 pjsua 已生成仅音频 answer SDP（onCallSdpCreated 中捕获），
    // 用户确认/拒绝/超时后用该 SDP 应答 200 OK
    bool m_videoRenegPending = false;
    std::string m_videoRenegAnswerSdp;
    int m_videoRenegAccumMs = 0;
    int m_videoRenegCountdown = 0;
    // 用户允许后待发起的视频升级 re-INVITE（需等 ACK 清空 invite_tsx，tick 中重试）
    bool m_videoUpgradePending = false;
    int m_videoUpgradeAccumMs = 0;
    int m_videoUpgradeRetryCount = 0;

    // 远端画面/发送状态重试：由 tickDuration 累加驱动（mainThreadOnly 模式下不能用独立 QTimer）
    bool m_videoRetryPending = false;
    int  m_videoRetryAccumMs = 0;
    int  m_videoRetryCount = 0;
    int  m_remoteVideoW = 0;             // 远端解码后的真实分辨率（0 表示尚未收到首帧）
    int  m_remoteVideoH = 0;
    int  m_remoteSizePollMs = 0;

    bool m_localHangup = false;          // 本机主动挂断（用于区分对端拒接的 603）
    int m_disconnectCode = 0;
    QString m_disconnectReason;

    // 最近一次外呼失败是否为声卡故障（区分于网络问题，决定 UI 的提示文案）
    bool m_lastErrorIsAudioDevice = false;

    int m_autoAnswerCountdown = 0;

    // 是否为协商转接的协商呼叫（Transfer 拨给转接目标的那通）
    bool m_transferConsult = false;

    // 自动应答倒计时（由 PJSIP 事件轮询驱动 tickDuration 递减，
    // mainThreadOnly 模式下独立 QTimer 不可靠）
    bool m_autoAnswerPending = false;
    int m_autoAnswerAccumMs = 0;

    // 录音：左声道=本机麦克风，右声道=对方语音，分别录到两个单声道临时文件，
    // 通话结束后交织合并为一个立体声 wav（见 mergeStereoRecording）
    pjsua2::AudioMediaRecorder* m_micRecorder = nullptr;
    pjsua2::AudioMediaRecorder* m_remoteRecorder = nullptr;
    QString m_micRecordingPath;
    QString m_remoteRecordingPath;
    QString m_recordingFilePath;   // 合并后的最终立体声文件路径
    QString m_lastRecordingFile;  // 最近一次完成的录音文件（stopRecording 后保留）
    QString m_callIdTag;

#ifdef VOICE9_HAS_SNDFILE
    // 静态独立函数：通过 QTimer::singleShot 延迟执行（见 stopRecording 中的说明），
    // 调用时 SipCall 对象可能已被 deleteLater 销毁，不能依赖 this
    static void mergeStereoRecording(const QString& micPath, const QString& remotePath,
                                      const QString& outPath);
#endif

    // 码率采样：两次 audioStats() 间的字节增量换算瞬时带宽
    quint64 m_lastTxBytes = 0;
    quint64 m_lastRxBytes = 0;
    qint64  m_lastStatMs = 0;

    // 视频编解码器原始优先级（音频通话时临时禁用，通话后恢复）
    struct CodecPriority {
        std::string codecId;
        unsigned priority;
    };
    std::vector<CodecPriority> m_savedVideoCodecPriorities;
};
