#include "AccountManager.h"
#include "SipEndpoint.h"
#include "config/AppConfig.h"
#include "utils/Logger.h"

AccountManager& AccountManager::instance()
{
    static AccountManager inst;
    return inst;
}

AccountManager::AccountManager(QObject* parent)
    : QAbstractListModel(parent)
{
}

AccountManager::~AccountManager()
{
    // 退出时仍有账号在等注销确认：直接释放，避免泄漏（与 m_accounts 随
    // QObject 父子关系销毁的既有行为一致）
    const QList<SipAccount*> retiring = m_retiringAccounts;
    m_retiringAccounts.clear();
    for (SipAccount* acc : retiring) {
        disconnect(acc, nullptr, this, nullptr);
        delete acc;
    }
}

// ─── 模型接口 ─────────────────────────────────────────────────────────────────

int AccountManager::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : m_accounts.size();
}

QVariant AccountManager::data(const QModelIndex& index, int role) const
{
    if (index.row() < 0 || index.row() >= m_accounts.size()) {
        return {};
    }
    SipAccount* acc = m_accounts.at(index.row());
    switch (role) {
    case AccountIdRole:     return acc->accountId();
    case UsernameRole:      return acc->username();
    case PasswordRole:      return acc->password();
    case DisplayNameRole:   return acc->displayName();
    case ServerRole:        return acc->server();
    case TransportRole:     return acc->transport();
    case RegStateRole:      return static_cast<int>(acc->regState());
    case RegStateTextRole:  return acc->regStateText();
    case IsDefaultRole:     return acc->accountId() == m_defaultAccountId;
    case SipUriRole:        return acc->sipUri();
    case RegPeriodRole:     return acc->regPeriod();
    case EnabledRole:       return acc->enabled();
    }
    return {};
}

QHash<int, QByteArray> AccountManager::roleNames() const
{
    QHash<int, QByteArray> roles;
    roles[AccountIdRole]    = "accountId";
    roles[UsernameRole]     = "username";
    roles[PasswordRole]     = "password";
    roles[DisplayNameRole]  = "displayName";
    roles[ServerRole]       = "server";
    roles[TransportRole]    = "transport";
    roles[RegStateRole]     = "regState";
    roles[RegStateTextRole] = "regStateText";
    roles[IsDefaultRole]    = "isDefault";
    roles[SipUriRole]       = "sipUri";
    roles[RegPeriodRole]    = "regPeriod";
    // 角色名用 regEnabled 而非 enabled：后者会与 QML Item 自带的 enabled 属性冲突，
    // 导致 delegate 里读到的一直是 Item.enabled（恒为 true）而非账号注册启用标志
    roles[EnabledRole]      = "regEnabled";
    return roles;
}

bool AccountManager::anyRegistered() const
{
    for (const auto* acc : m_accounts) {
        if (acc->regState() == SipAccount::RegState::Registered) {
            return true;
        }
    }
    return false;
}

int AccountManager::defaultAccountRegState() const
{
    const SipAccount* def = defaultAccount();
    return def ? static_cast<int>(def->regState())
               : static_cast<int>(SipAccount::RegState::Unregistered);
}

SipAccount* AccountManager::defaultAccount() const
{
    if (!m_defaultAccountId.isEmpty()) {
        if (SipAccount* acc = findAccount(m_defaultAccountId)) {
            return acc;
        }
    }
    return m_accounts.isEmpty() ? nullptr : m_accounts.first();
}

SipAccount* AccountManager::findAccount(const QString& accountId) const
{
    for (SipAccount* acc : m_accounts) {
        if (acc->accountId() == accountId) {
            return acc;
        }
    }
    return nullptr;
}

// ─── 账号操作 ─────────────────────────────────────────────────────────────────

QString AccountManager::addAccount(const QString& server,
                                   const QString& username,
                                   const QString& password,
                                   const QString& transport,
                                   const QString& displayName,
                                   int regPeriod,
                                   bool enabled)
{
    QString srv = server.trimmed();
    QString usr = username.trimmed();
    if (srv.isEmpty() || usr.isEmpty() || password.isEmpty()) {
        LOG_WARNING("Add account: server/username/password must not be empty");
        m_lastError = "server/username/password must not be empty";
        return QString();
    }

    QString id = usr + "@" + srv;
    SipAccount* acc = findAccount(id);
    const int row = acc ? m_accounts.indexOf(acc) : m_accounts.size();
    const bool isNew = !acc;

    if (isNew && m_accounts.size() >= MaxAccounts) {
        LOG_WARNING("Add account rejected: maximum number of accounts reached ("
                    + QString::number(MaxAccounts) + ")");
        m_lastError = QString("maximum number of accounts reached (%1)").arg(MaxAccounts);
        return QString();
    }

    if (!acc) {
        beginInsertRows(QModelIndex(), row, row);
        acc = new SipAccount(this);
        connect(acc, &SipAccount::regStateChanged, this, [this, acc]() {
            // regState 角色变化：刷新该行 + 汇总属性
            int r = m_accounts.indexOf(acc);
            if (r >= 0) {
                emit dataChanged(index(r), index(r), {RegStateRole, RegStateTextRole});
            }
            emit anyRegStateChanged();
            emit accountRegStateChanged();
            emit defaultAccountRegStateChanged();
        });
        // 账号信息在 endInsertRows 之后才由 configure() 填充，delegate 创建时
        // 读到的是空值，必须靠这里刷新行数据，UI 才会显示出用户名/名称
        connect(acc, &SipAccount::accountInfoChanged, this, [this, acc]() {
            int r = m_accounts.indexOf(acc);
            if (r >= 0) {
                emit dataChanged(index(r), index(r),
                                 {AccountIdRole, UsernameRole, DisplayNameRole,
                                  ServerRole, TransportRole, SipUriRole, IsDefaultRole,
                                  RegPeriodRole, EnabledRole});
            }
            // 通知顶部状态栏刷新显示
            emit accountInfoChanged();
            // 若是默认账号，通知 transport 变化（状态栏 URI 显示依赖）
            if (acc->accountId() == m_defaultAccountId) {
                emit defaultAccountTransportChanged();
            }
        });
        m_accounts.append(acc);
        endInsertRows();
    }

    if (!acc->configure(srv, usr, password, transport, displayName, regPeriod, enabled)) {
        LOG_ERROR("Add account failed (configure error): " + id);
        // configure 拒绝（如通话中）不能留下未填充的空壳账号（UI 显示 sip:@()）：
        // 新账号回滚销毁，已有账号保持原配置，均返回空串表示失败
        m_lastError = "account configuration rejected (active call in progress?)";
        if (isNew) {
            int r = m_accounts.indexOf(acc);
            if (r >= 0) {
                beginRemoveRows(QModelIndex(), r, r);
                m_accounts.removeAt(r);
                endRemoveRows();
            }
            acc->deleteLater();
        }
        return QString();
    }
    m_lastError.clear();

    // 首个账号自动设为默认；已有默认则保持不变
    if (m_defaultAccountId.isEmpty()) {
        setDefaultAccountId(id);
    }
    persist();
    // countChanged 放在 configure 之后发：拨号盘下拉框的 model 绑定依赖 count，
    // 若在插入时就发，QML 求值时账号字段还是空值且后续不会刷新
    if (isNew) {
        emit countChanged();
    }
    return id;
}

void AccountManager::removeAccount(const QString& accountId)
{
    int row = -1;
    for (int i = 0; i < m_accounts.size(); ++i) {
        if (m_accounts.at(i)->accountId() == accountId) {
            row = i;
            break;
        }
    }
    if (row < 0) {
        LOG_WARNING("Remove account: not found " + accountId);
        return;
    }

    SipAccount* acc = m_accounts.at(row);
    LOG_INFO("Removing SIP account: " + accountId);

    beginRemoveRows(QModelIndex(), row, row);
    m_accounts.removeAt(row);
    endRemoveRows();

    // 先转入待销毁列表发起注销，不能在此直接 delete：析构会走 pjsua_acc_del，
    // 强制取消在途的 Expires=0 REGISTER，服务端收不到注销报文会一直保持在线
    retireAccount(acc);

    if (m_defaultAccountId == accountId) {
        setDefaultAccountId(m_accounts.isEmpty() ? QString()
                                                 : m_accounts.first()->accountId());
    }
    emit countChanged();
    emit anyRegStateChanged();
    emit accountRegStateChanged();
    emit defaultAccountRegStateChanged();
    persist();
}

void AccountManager::reRegister(const QString& accountId)
{
    SipAccount* acc = findAccount(accountId);
    if (acc) {
        // 手动重新启用注册：同步持久化标志，重启后保持开启状态
        acc->setEnabled(true);
        persist();
        acc->reregister();
    }
}

QString AccountManager::displayNameAt(int row) const
{
    if (row < 0 || row >= m_accounts.size()) {
        return QString();
    }
    const SipAccount* acc = m_accounts.at(row);
    return acc->displayName().isEmpty() ? acc->username() : acc->displayName();
}

QString AccountManager::accountIdAt(int row) const
{
    if (row < 0 || row >= m_accounts.size()) {
        return QString();
    }
    return m_accounts.at(row)->accountId();
}

QString AccountManager::defaultAccountTransport() const
{
    SipAccount* acc = defaultAccount();
    return acc ? acc->transport() : QString();
}

bool AccountManager::editAccount(const QString& oldAccountId,
                                 const QString& server,
                                 const QString& username,
                                 const QString& password,
                                 const QString& transport,
                                 const QString& displayName,
                                 int regPeriod)
{
    SipAccount* oldAcc = findAccount(oldAccountId);
    if (!oldAcc) {
        LOG_WARNING("Edit account: not found " + oldAccountId);
        return false;
    }

    QString newId = username.trimmed() + "@" + server.trimmed();
    bool wasDefault = (m_defaultAccountId == oldAccountId);
    // 编辑时保留当前的注册启用标志，避免“保存修改”意外重新启用已关闭的账号
    const bool keepEnabled = oldAcc->enabled();

    if (newId == oldAccountId) {
        // 标识不变：直接重新配置（内部会注销旧注册并重新注册）
        oldAcc->configure(server, username, password, transport, displayName, regPeriod, keepEnabled);
    } else {
        // 标识改变：先按原位置移除，再在原位置插入新账号，保持列表顺序
        int row = m_accounts.indexOf(oldAcc);
        if (row < 0) {
            return false;
        }

        beginRemoveRows(QModelIndex(), row, row);
        m_accounts.removeAt(row);
        endRemoveRows();
        // 旧账号同样先注销再销毁，避免服务端残留旧注册
        retireAccount(oldAcc);

        SipAccount* acc = new SipAccount(this);
        connect(acc, &SipAccount::regStateChanged, this, [this, acc]() {
            int r = m_accounts.indexOf(acc);
            if (r >= 0) {
                emit dataChanged(index(r), index(r), {RegStateRole, RegStateTextRole});
            }
            emit anyRegStateChanged();
            emit accountRegStateChanged();
            emit defaultAccountRegStateChanged();
        });
        connect(acc, &SipAccount::accountInfoChanged, this, [this, acc]() {
            int r = m_accounts.indexOf(acc);
            if (r >= 0) {
                emit dataChanged(index(r), index(r),
                                 {AccountIdRole, UsernameRole, PasswordRole, DisplayNameRole,
                                  ServerRole, TransportRole, SipUriRole, IsDefaultRole,
                                  RegPeriodRole, EnabledRole});
            }
            // 通知顶部状态栏刷新显示
            emit accountInfoChanged();
            // 若是默认账号，通知 transport 变化（状态栏 URI 显示依赖）
            if (acc->accountId() == m_defaultAccountId) {
                emit defaultAccountTransportChanged();
            }
        });

        beginInsertRows(QModelIndex(), row, row);
        m_accounts.insert(row, acc);
        endInsertRows();

        acc->configure(server, username, password, transport, displayName, regPeriod, keepEnabled);

        // 保持默认账号跟随修改后的新账号
        if (wasDefault) {
            setDefaultAccountId(newId);
        }
    }

    persist();
    emit anyRegStateChanged();
    emit accountRegStateChanged();
    emit defaultAccountRegStateChanged();
    return true;
}

// ─── 账号延迟销毁（保证注销 REGISTER 真正送达服务端）─────────────────────

void AccountManager::retireAccount(SipAccount* acc)
{
    if (!acc || m_retiringAccounts.contains(acc)) {
        return;
    }
    m_retiringAccounts.append(acc);

    // 先连接再发起：账号本就未注册时 unregisterForDeletion() 会同步 emit
    connect(acc, &SipAccount::readyForDeletion, this, [this, acc]() {
        destroyRetiredAccount(acc);
    });
    acc->unregisterForDeletion();
}

void AccountManager::destroyRetiredAccount(SipAccount* acc)
{
    // 不在列表说明已销毁（确认与超时兜底可能都触发），避免重复 delete
    if (!m_retiringAccounts.removeOne(acc)) {
        return;
    }
    disconnect(acc, nullptr, this, nullptr);
    LOG_INFO("SIP account destroyed after unregistration: " + acc->accountId());
    // deleteLater：本函数由 acc 自己 emit 的 readyForDeletion() 触发，
    // 直接 delete 会让 emit 之后的调用栈访问已析构对象
    acc->deleteLater();
}

void AccountManager::unregisterAccount(const QString& accountId)
{
    SipAccount* acc = findAccount(accountId);
    if (acc) {
        acc->unregister();
        // 持久化“关闭注册”意图，重启后 loadFromConfig 不会自动 REGISTER
        acc->setEnabled(false);
        persist();
    }
}

void AccountManager::setDefaultAccountId(const QString& accountId)
{
    if (m_defaultAccountId == accountId) {
        return;
    }
    m_defaultAccountId = accountId;
    emit defaultAccountIdChanged();
    emit defaultAccountRegStateChanged();
    // isDefault 角色整体刷新
    if (!m_accounts.isEmpty()) {
        emit dataChanged(index(0), index(m_accounts.size() - 1), {IsDefaultRole});
    }
    LOG_INFO("Default outgoing account: " + (accountId.isEmpty() ? "(none)" : accountId));
    persist();
}

// ─── 配置持久化 ───────────────────────────────────────────────────────────────

void AccountManager::loadFromConfig()
{
    const auto accounts = AppConfig::instance().sipAccounts();
    QString defaultId = AppConfig::instance().defaultAccountId();

    for (const auto& a : accounts) {
        addAccount(a.server, a.username, a.password, a.transport, a.displayName,
                   a.regPeriod, a.enabled);
    }

    // 配置中的默认账号若在列表中则采用，否则 addAccount 已把首个设为默认
    if (!defaultId.isEmpty() && findAccount(defaultId)) {
        setDefaultAccountId(defaultId);
    }
}

void AccountManager::persist() const
{
    QList<AppConfig::SipAccountEntry> entries;
    entries.reserve(m_accounts.size());
    for (const SipAccount* acc : m_accounts) {
        AppConfig::SipAccountEntry e;
        e.server = acc->server();
        e.username = acc->username();
        e.password = acc->password();
        e.transport = acc->transport();
        e.displayName = acc->displayName();
        e.regPeriod = acc->regPeriod();
        e.enabled = acc->enabled();
        entries.append(e);
    }
    AppConfig::instance().saveSipAccounts(entries, m_defaultAccountId);
}
