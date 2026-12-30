#pragma once

#include <QObject>
#include <QAbstractListModel>
#include <QList>
#include <memory>

#include "SipAccount.h"

/**
 * @brief 多 SIP 账号管理器
 *
 * 以 QAbstractListModel 形式向 QML 暴露账号列表（设置页账号管理、
 * 拨号盘外呼账号下拉共用），支持：
 * - 添加/删除账号（单个删除）
 * - 多账号同时注册（每个账号一个 pjsua2::Account 实例）
 * - 设置默认外呼账号
 *
 * 账号唯一标识为 username@server；列表顺序即展示顺序。
 */
class AccountManager : public QAbstractListModel
{
    Q_OBJECT

    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(int maxAccounts READ maxAccounts CONSTANT)
    Q_PROPERTY(QString defaultAccountId READ defaultAccountId WRITE setDefaultAccountId NOTIFY defaultAccountIdChanged)
    Q_PROPERTY(bool anyRegistered READ anyRegistered NOTIFY anyRegStateChanged)
    // 默认外呼账号的注册状态（SipAccount::RegState 枚举值，无账号时为 Unregistered），
    // 供状态栏账号指示点绑定（注册/失败/切换默认账号时都会变化）
    Q_PROPERTY(int defaultAccountRegState READ defaultAccountRegState NOTIFY defaultAccountRegStateChanged)
    // 默认外呼账号的传输协议（UDP/TCP/TLS），供状态栏 URI 显示绑定
    Q_PROPERTY(QString defaultAccountTransport READ defaultAccountTransport NOTIFY defaultAccountTransportChanged)

public:
    static constexpr int MaxAccounts = 32;
    enum Roles {
        AccountIdRole = Qt::UserRole + 1,
        UsernameRole,
        PasswordRole,
        DisplayNameRole,
        ServerRole,
        TransportRole,
        RegStateRole,        // SipAccount::RegState 枚举值
        RegStateTextRole,
        IsDefaultRole,
        SipUriRole,
        RegPeriodRole,       // 注册周期（秒）
        EnabledRole          // 注册启用标志（持久化，重启时决定是否自动 REGISTER）
    };
    Q_ENUM(Roles)

    static AccountManager& instance();

    // ─── QAbstractListModel ────────────────────────────────────────────────
    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return m_accounts.size(); }
    int maxAccounts() const { return MaxAccounts; }
    QString defaultAccountId() const { return m_defaultAccountId; }
    bool anyRegistered() const;
    int defaultAccountRegState() const;

    /**
     * @brief 默认外呼账号（列表为空返回 nullptr）
     */
    SipAccount* defaultAccount() const;

    /**
     * @brief 按账号标识查找
     */
    SipAccount* findAccount(const QString& accountId) const;

    /**
     * @brief 账号是否存在（供 QML 判断通话记录绑定的账号是否已被删除）
     */
    Q_INVOKABLE bool hasAccount(const QString& accountId) const { return findAccount(accountId) != nullptr; }

    /**
     * @brief 最近一次 addAccount 失败原因（成功时为空），供 HTTP API 回传调用方
     */
    Q_INVOKABLE QString lastError() const { return m_lastError; }

    /**
     * @brief 添加账号并发起注册（同 id 已存在则重新配置）
     * @param enabled 是否启用自动注册：false 时创建后不发送 REGISTER，
     *                供启动时从配置恢复“已关闭”状态的账号使用
     * @return 账号唯一标识；参数不合法返回空串
     */
    Q_INVOKABLE QString addAccount(const QString& server,
                                   const QString& username,
                                   const QString& password,
                                   const QString& transport = "TCP",
                                   const QString& displayName = QString(),
                                   int regPeriod = 300,
                                   bool enabled = true);

    /**
     * @brief 删除账号（先向服务端注销，再移出列表）；删除默认账号时自动切到首个剩余账号
     *
     * 对象不会在 removeAccount() 返回前销毁：必须等 Expires=0 的 REGISTER
     * 发出并到达最终状态（确认或超时）后才能释放，否则服务端仍显示在线
     */
    Q_INVOKABLE void removeAccount(const QString& accountId);

    /**
     * @brief 重新注册指定账号（注册失败后手动重试）
     */
    Q_INVOKABLE void reRegister(const QString& accountId);

    /**
     * @brief 取指定行账号的显示名（显示名优先，回退用户名）
     */
    Q_INVOKABLE QString displayNameAt(int row) const;

    /**
     * @brief 取指定行账号的 ID（username@server）
     */
    Q_INVOKABLE QString accountIdAt(int row) const;

    /**
     * @brief 取默认账号的传输协议（UDP/TCP/TLS），无账号返回空串
     */
    QString defaultAccountTransport() const;

    /**
     * @brief 编辑账号（重新配置；若 username/server 改变则替换为新账号）
     */
    Q_INVOKABLE bool editAccount(const QString& oldAccountId,
                                 const QString& server,
                                 const QString& username,
                                 const QString& password,
                                 const QString& transport = "TCP",
                                 const QString& displayName = QString(),
                                 int regPeriod = 300);

    /**
     * @brief 注销指定账号（保留配置）
     */
    Q_INVOKABLE void unregisterAccount(const QString& accountId);

    /**
     * @brief 从配置加载全部账号并逐个注册
     */
    void loadFromConfig();

signals:
    void countChanged();
    void defaultAccountIdChanged();
    void anyRegStateChanged();
    void defaultAccountRegStateChanged();
    void defaultAccountTransportChanged();
    /**
     * @brief 任一账号注册状态变化（Application 汇总状态用）
     */
    void accountRegStateChanged();
    
    /**
     * @brief 任一账号信息变化（用于刷新顶部状态栏显示）
     */
    void accountInfoChanged();

private:
    explicit AccountManager(QObject* parent = nullptr);
    ~AccountManager() override;

    void setDefaultAccountId(const QString& accountId);
    void persist() const;

    /**
     * @brief 把账号转入“待销毁”列表并发起注销，等 readyForDeletion() 再释放
     */
    void retireAccount(SipAccount* acc);

    /**
     * @brief 注销已到最终状态，销毁对象（重复调用安全）
     */
    void destroyRetiredAccount(SipAccount* acc);

    QList<SipAccount*> m_accounts;
    QList<SipAccount*> m_retiringAccounts;   // 已移出列表、等待注销确认后销毁
    QString m_defaultAccountId;
    QString m_lastError;                     // addAccount 最近失败原因
};
