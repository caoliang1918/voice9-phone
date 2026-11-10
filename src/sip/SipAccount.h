#pragma once

#include <QObject>
#include <QString>
#include "pjsua2_compat.h"

/**
 * @brief SIP 账户管理
 *
 * 继承 pjsua2::Account，处理 SIP 注册和账户状态管理。
 * 支持多账户注册。
 */
class SipAccount : public QObject, public pjsua2::Account
{
    Q_OBJECT

    Q_PROPERTY(QString sipUri READ sipUri NOTIFY sipUriChanged)
    Q_PROPERTY(QString accountId READ accountId NOTIFY accountInfoChanged)
    Q_PROPERTY(QString username READ username NOTIFY accountInfoChanged)
    Q_PROPERTY(QString displayName READ displayName NOTIFY accountInfoChanged)
    Q_PROPERTY(QString server READ server NOTIFY accountInfoChanged)
    Q_PROPERTY(QString transport READ transport NOTIFY accountInfoChanged)

public:
    enum class RegState {
        Unregistered,
        Registering,
        Registered,
        RegistrationFailed
    };
    Q_ENUM(RegState)

    explicit SipAccount(QObject* parent = nullptr);
    ~SipAccount() override;

    /**
     * @brief 配置并注册 SIP 账户
     * @param server   SIP 服务器地址（可含端口，如 192.168.1.1:5060）
     * @param username 用户名
     * @param password 密码
     * @param domain   SIP 域
     * @param transport 传输协议 (UDP/TCP/TLS)
     * @param enabled  是否启用自动注册：false 时创建后不发送 REGISTER，
     *                 后续由 reregister() 手动发起
     * @return 是否成功创建账号
     */
    bool configure(const QString& server,
                   const QString& username, const QString& password,
                   const QString& transport = "UDP",
                   const QString& displayName = QString(),
                   int regPeriod = 300,
                   bool enabled = true);

    /**
     * @brief 注销账户
     * @return 注销 REGISTER 是否已提交到底层（false 表示本就无注册会话，无需等响应）
     */
    bool unregister();

    /**
     * @brief 为销毁而注销：先发出 Expires=0 的 REGISTER，等服务端确认（或超时兜底）
     *        后关闭底层 PJSIP 账号并 emit readyForDeletion()
     *
     * 立即析构会让 pjsua_acc_del 强制取消在途注销事务，服务端收不到 REGISTER
     * 就一直保持账号在线；调用方须等 readyForDeletion() 再 delete 本对象。
     */
    void unregisterForDeletion();

    /**
     * @brief 立即销毁底层 PJSIP 账号（对象删除前调用，避免删除过程与回调竞争）
     */
    void shutdownNow();

    /**
     * @brief 重新注册（对已有账号直接发起注册，不走 shutdown/create 流程）
     */
    void reregister();

    /**
     * @brief 当前注册状态
     */
    RegState regState() const { return m_regState; }

    /**
     * @brief 注册状态描述文本
     */
    QString regStateText() const;

    /**
     * @brief SIP URI
     */
    QString sipUri() const { return m_sipUri; }

    // ─── 多账号信息（供 AccountManager 管理与展示）─────────────────────────

    /**
     * @brief 账号唯一标识（username@server，用作多账号的增删/默认主键）
     */
    QString accountId() const { return m_username + "@" + m_server; }

    QString username() const { return m_username; }
    QString displayName() const { return m_displayName; }
    QString server() const { return m_server; }
    QString transport() const { return m_transport; }
    QString password() const { return m_password; }
    int regPeriod() const { return m_regPeriod; }

    /**
     * @brief 注册启用标志（持久化后重启时决定是否自动 REGISTER）
     */
    bool enabled() const { return m_enabled; }
    void setEnabled(bool enabled);

    // ─── pjsua2::Account 回调 ────────────────────────────────────────────────

    /**
     * @brief 注册状态变更回调
     */
    void onRegState(pjsua2::OnRegStateParam& prm) override;

    /**
     * @brief 来电回调
     */
    void onIncomingCall(pjsua2::OnIncomingCallParam& prm) override;

    /**
     * @brief 即时消息回调
     */
    void onInstantMessage(pjsua2::OnInstantMessageParam& prm) override;

signals:
    void regStateChanged();
    /**
     * @brief 注销已到最终状态（服务端确认或超时），持有者可安全销毁本对象
     */
    void readyForDeletion();
    void incomingCall(int callId, const QString& fromNumber, const QString& fromName);
    void sipUriChanged();
    /**
     * @brief 账号信息（用户名/服务器/显示名等）变化
     */
    void accountInfoChanged();

private:
    void setRegState(RegState state);

    /**
     * @brief 下一轮事件循环再关闭底层账号并 emit readyForDeletion()
     *
     * 注销确认从 pjsua 注册回调栈内到达，回调未返回就销毁 regc 不安全
     */
    void finishDeletionAsync();

    QObject* m_parent = nullptr;
    RegState m_regState = RegState::Unregistered;
    QString m_sipUri;
    QString m_server;
    QString m_username;
    QString m_displayName;
    QString m_transport;
    QString m_password;
    int m_regPeriod = 300;   // 注册周期（秒）
    bool m_enabled = true;   // 注册启用标志：false 时 configure 不触发自动 REGISTER
    bool m_cancelRequested = false;   // 用户主动取消注册标志：抑制在途注册事务的迟到回调
    bool m_deleting = false;          // 正在等待注销完成以便安全销毁

    // 等待服务端注销确认的上限：超时后按已到最终状态处理，避免账号一直挂着
    static constexpr int kUnregWaitMs = 3000;
};
