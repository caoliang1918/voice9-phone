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
        AvatarRole,
        RowRole,     // 源模型行号（经排序/过滤代理后用于编辑、删除定位）
        SearchRole,  // 搜索用文本：名称 + 号码
        InitialRole, // 分组首字母：A-Z，中文按拼音首字母，其他为 "#"
        SortKeyRole  // 排序键：首字母 + 名称（"#" 组排最后）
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
     * @brief 修改联系人
     */
    Q_INVOKABLE void updateContact(int index, const QString& name, const QString& number);

    /**
     * @brief 号码是否已存在（excludeIndex 为编辑中的联系人自身，不参与比较）
     */
    Q_INVOKABLE bool hasNumber(const QString& number, int excludeIndex = -1) const;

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

    /**
     * @brief 分组首字母：英文取首字母，中文取拼音首字母，其他为 "#"
     */
    static QString initialOf(const QString& name);

private:
    QList<ContactEntry> m_contacts;
};
