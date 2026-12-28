#pragma once

#include <QObject>
#include <QString>
#include <QList>
#include <QDateTime>
#include <QVariantMap>
#include <QAbstractListModel>
#include <memory>
#include "pjsua2_compat.h"

#include "SipCall.h"

class SipAccount;

/**
 * @brief 通话记录条目
 */
struct CallHistoryEntry {
    QString number;
    QString name;
    QString direction;      // "incoming"（呼入）/ "outgoing"（外呼）
    bool answered = false;  // 是否接通：呼入未接通 = 未接来电，外呼未接通 = 未接听/失败
    QString accountId;      // 所属账号（username@server）
    QString recordingFile;  // 通话录音文件绝对路径（未录音为空）
    QDateTime timestamp;    // 通话开始时间
    int durationSeconds = 0;
};

/**
 * @brief 全局通话管理器
 *
 * 单例模式，管理当前活跃通话、通话历史记录。
 * 提供 QML 可绑定的信号和属性。
 */
class CallManager : public QObject
{
    Q_OBJECT

    // 当前通话状态
    Q_PROPERTY(bool    hasActiveCall    READ hasActiveCall    NOTIFY activeCallChanged)
    Q_PROPERTY(bool    isIncoming       READ isIncoming       NOTIFY activeCallChanged)
    Q_PROPERTY(bool    isRinging        READ isRinging        NOTIFY callStateChanged)
    Q_PROPERTY(QString remoteNumber     READ remoteNumber     NOTIFY activeCallChanged)
    Q_PROPERTY(QString remoteName       READ remoteName       NOTIFY activeCallChanged)
    // 当前通话所属账号 ID（username@server:port）：多账号下来电可能落在非默认账号，
    // UI 展示 SIP URI 时必须用它而非默认账号
    Q_PROPERTY(QString activeCallAccountId READ activeCallAccountId NOTIFY activeCallChanged)
    Q_PROPERTY(int     callDuration     READ callDuration     NOTIFY callDurationChanged)
    Q_PROPERTY(bool    isOnHold         READ isOnHold         NOTIFY callStateChanged)
    Q_PROPERTY(bool    isAudioMuted     READ isAudioMuted     NOTIFY callStateChanged)
    Q_PROPERTY(bool    isVideoMuted     READ isVideoMuted     NOTIFY callStateChanged)
    Q_PROPERTY(bool    isVideoCall      READ isVideoCall      NOTIFY callStateChanged)
    Q_PROPERTY(bool    isVideoActive    READ isVideoActive    NOTIFY callStateChanged)
    Q_PROPERTY(bool    hasRemoteVideo   READ hasRemoteVideo   NOTIFY callStateChanged)
    Q_PROPERTY(bool    hasLocalVideo    READ hasLocalVideo    NOTIFY callStateChanged)
    // 远端（服务器端）请求升级视频，等待用户确认（Linphone 风格隐私弹窗）
    Q_PROPERTY(bool    videoRequestPending READ videoRequestPending NOTIFY callStateChanged)
    Q_PROPERTY(bool    autoAnswering    READ autoAnswering    NOTIFY callStateChanged)
    Q_PROPERTY(int     autoAnswerCountdown READ autoAnswerCountdown NOTIFY autoAnswerCountdownChanged)
    Q_PROPERTY(QString callStateText    READ callStateText    NOTIFY callStateChanged)

public:
    explicit CallManager(QObject* parent = nullptr);
    ~CallManager() override;

    static CallManager& instance();

    /**
     * @brief 设置关联的 SIP 账户
     */
    void setAccount(SipAccount* account);

    // ─── 通话操作（供 QML 调用）────────────────────────────────────────────

    Q_INVOKABLE void makeCall(const QString& number, bool videoEnabled = false,
                              const QString& accountId = QString());
    Q_INVOKABLE void answerCall(); // QML 兼容：应答当前活跃通话
    Q_INVOKABLE void answerCallByUsername(const QString& username = QString());
    Q_INVOKABLE void hangupCall();
    Q_INVOKABLE void transferCall(const QString& target);
    Q_INVOKABLE void deflectCall(const QString& target);
    Q_INVOKABLE void holdCall();
    Q_INVOKABLE void resumeCall();
    Q_INVOKABLE void muteAudio(bool mute);
    Q_INVOKABLE void muteSpeaker(bool mute);
    Q_INVOKABLE void muteVideo(bool mute);
    Q_INVOKABLE void switchCameraDevice(int devId);
    Q_INVOKABLE void sendDtmf(const QString& digits);
    // 确认/拒绝远端视频协商请求（Privacy 弹窗按钮）
    Q_INVOKABLE void acceptVideoRequest();
    Q_INVOKABLE void declineVideoRequest();

    /**
     * @brief 获取当前通话的音频实时统计（码率/丢包/抖动等，供 UI 面板展示）
     */
    Q_INVOKABLE QVariantMap audioStats();

    // ─── 状态查询 ────────────────────────────────────────────────────────────

    bool hasActiveCall() const { return m_activeCall != nullptr; }
    // 指定通话是否为当前活跃通话（视频协商弹窗仅对活跃通话生效）
    bool isActiveCall(const SipCall* call) const { return m_activeCall == call; }
    bool hasIncomingCallForUsername(const QString& username) const;
    bool isIncoming() const;
    bool isRinging() const;
    QString remoteNumber() const;
    QString remoteName() const;
    QString activeCallAccountId() const;
    int callDuration() const;
    bool isOnHold() const;
    bool isAudioMuted() const;
    bool isVideoMuted() const;
    bool isVideoCall() const;
    bool isVideoActive() const;
    bool hasRemoteVideo() const;
    bool hasLocalVideo() const;
    bool videoRequestPending() const;
    bool autoAnswering() const;
    int autoAnswerCountdown() const { return m_autoAnswerCountdown; }
    QString callStateText() const;

    // ─── 通话记录 ────────────────────────────────────────────────────────────

    const QList<CallHistoryEntry>& callHistory() const { return m_callHistory; }
    Q_INVOKABLE void clearCallHistory();
    void removeCallHistory(int index);
    /**
     * @brief 从磁盘加载通话记录（应用启动时调用一次）
     */
    void loadCallHistory();

    // ─── 内部回调（由 SipAccount/SipCall 调用）─────────────────────────────

    void handleIncomingCall(int callId);
    void handleIncomingCall(int callId, const QString& v9CallId);
    /**
     * @brief 多账号：来电走所属账号（由 SipAccount::onIncomingCall 传入 this）
     * @param answerMode 来电 INVITE 的 Answer-Mode 头值（RFC 5373），"auto" 时强制自动应答
     */
    void handleIncomingCall(int callId, const QString& v9CallId, SipAccount* account,
                            const QString& answerMode = QString());
    void onCallEnded(int callId, const QString& number, int duration);

    /**
     * @brief 双声道录音合并完成后调用，通知 History/Contacts 重新检测录音文件是否存在。
     * 录音合并延迟到挂断后才完成（见 SipCall::stopRecording），通话结束时写入历史记录
     * 那一刻文件还不存在，播放按钮不会显示，需要靠这个信号补一次刷新
     */
    void notifyRecordingReady() { emit callHistoryChanged(); }

signals:
    void activeCallChanged();
    void callStateChanged();
    void callDurationChanged();
    void callHistoryChanged();
    void incomingCallReceived(const QString& number, const QString& name);
    void callEnded(const QString& number, int duration);
    void autoAnswerCountdownChanged();
    void callFailed(const QString& reason);

private:
    void setActiveCall(SipCall* call);
    /**
     * @brief 解析外呼账号：非空 accountId 精确查找，否则取默认账号
     */
    SipAccount* resolveAccount(const QString& accountId) const;
    void addCallHistory(const CallHistoryEntry& entry);
    void saveCallHistory() const;
    SipCall* findCall(int callId) const;

    // 协商式转接（attended transfer）：hold 原通话 → 呼叫目标 → 接通后 REFER+Replaces
    void onTransferConsultStateChanged(SipCall* consult);
    void handleTransferStatus(int code);
    void abortAttendedTransfer(const QString& reason);

    SipAccount* m_account = nullptr;
    SipCall* m_activeCall = nullptr;
    QList<SipCall*> m_callPool;
    QList<CallHistoryEntry> m_callHistory;
    int m_autoAnswerCountdown = 0;

    // 协商转接状态：原通话（保持中）与协商呼叫（拨给转接目标）
    SipCall* m_transferOrigCall = nullptr;
    SipCall* m_transferConsultCall = nullptr;
    bool m_transferReferSent = false; // REFER 已成功发出：后续两腿断开属服务端接管，不视为失败
};
