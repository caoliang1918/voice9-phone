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
    QString direction;  // "incoming", "outgoing", "missed"
    QDateTime timestamp;
    int durationSeconds;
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
    Q_PROPERTY(int     callDuration     READ callDuration     NOTIFY callDurationChanged)
    Q_PROPERTY(bool    isOnHold         READ isOnHold         NOTIFY callStateChanged)
    Q_PROPERTY(bool    isAudioMuted     READ isAudioMuted     NOTIFY callStateChanged)
    Q_PROPERTY(bool    isVideoMuted     READ isVideoMuted     NOTIFY callStateChanged)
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

    Q_INVOKABLE void makeCall(const QString& number, bool videoEnabled = false);
    Q_INVOKABLE void answerCall();
    Q_INVOKABLE void hangupCall();
    Q_INVOKABLE void transferCall(const QString& target);
    Q_INVOKABLE void deflectCall(const QString& target);
    Q_INVOKABLE void holdCall();
    Q_INVOKABLE void resumeCall();
    Q_INVOKABLE void muteAudio(bool mute);
    Q_INVOKABLE void muteVideo(bool mute);
    Q_INVOKABLE void sendDtmf(const QString& digits);

    /**
     * @brief 获取当前通话的音频实时统计（码率/丢包/抖动等，供 UI 面板展示）
     */
    Q_INVOKABLE QVariantMap audioStats();

    // ─── 状态查询 ────────────────────────────────────────────────────────────

    bool hasActiveCall() const { return m_activeCall != nullptr; }
    bool isIncoming() const;
    bool isRinging() const;
    QString remoteNumber() const;
    QString remoteName() const;
    int callDuration() const;
    bool isOnHold() const;
    bool isAudioMuted() const;
    bool isVideoMuted() const;
    bool autoAnswering() const;
    int autoAnswerCountdown() const { return m_autoAnswerCountdown; }
    QString callStateText() const;

    // ─── 通话记录 ────────────────────────────────────────────────────────────

    const QList<CallHistoryEntry>& callHistory() const { return m_callHistory; }
    Q_INVOKABLE void clearCallHistory();

    // ─── 内部回调（由 SipAccount/SipCall 调用）─────────────────────────────

    void handleIncomingCall(int callId);
    void handleIncomingCall(int callId, const QString& v9CallId);
    void onCallEnded(int callId, const QString& number, int duration);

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
    void addCallHistory(const QString& number, const QString& name,
                        const QString& direction, int duration);
    SipCall* findCall(int callId) const;

    SipAccount* m_account = nullptr;
    SipCall* m_activeCall = nullptr;
    QList<SipCall*> m_callPool;
    QList<CallHistoryEntry> m_callHistory;
    int m_autoAnswerCountdown = 0;
};
