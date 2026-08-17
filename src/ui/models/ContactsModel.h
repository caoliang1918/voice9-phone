#pragma once

#include <QAbstractListModel>
#include <QList>
#include <QString>

/**
 * @brief 联系人条目
 */
struct ContactEntry {
    QString name;
    QString number;
    QString avatar;  // 头像路径（可选）
};

/**
 * @brief 联系人列表模型
 *
 * 为 QML 提供联系人数据的列表模型。
 * 支持本地联系人管理。
 */
class ContactsModel : public QAbstractListModel
{
    Q_OBJECT

public:
    enum Roles {
        NameRole = Qt::UserRole + 1,
        NumberRole,
        AvatarRole
    };

    explicit ContactsModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    /**
     * @brief 添加联系人
     */
    Q_INVOKABLE void addContact(const QString& name, const QString& number);

    /**
     * @brief 删除联系人
     */
    Q_INVOKABLE void removeContact(int index);

    /**
     * @brief 搜索联系人
     */
    Q_INVOKABLE QList<int> searchContacts(const QString& query) const;

    /**
     * @brief 加载联系人
     */
    void loadContacts();

    /**
     * @brief 保存联系人
     */
    void saveContacts();

private:
    QList<ContactEntry> m_contacts;
};
