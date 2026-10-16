#include "ContactsModel.h"
#include "utils/Logger.h"

#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QFile>
#include <QDir>
#include <QStandardPaths>
#include <QCollator>
#include <QLocale>

namespace {
// GB2312 一级汉字按拼音排序，用各声母区间的首字边界判断拼音首字母
QString pinyinInitial(QChar ch)
{
    static const struct { const char16_t* boundary; char letter; } table[] = {
        {u"阿", 'A'}, {u"芭", 'B'}, {u"擦", 'C'}, {u"搭", 'D'}, {u"蛾", 'E'},
        {u"发", 'F'}, {u"噶", 'G'}, {u"哈", 'H'}, {u"击", 'J'}, {u"喀", 'K'},
        {u"垃", 'L'}, {u"妈", 'M'}, {u"拿", 'N'}, {u"哦", 'O'}, {u"啪", 'P'},
        {u"期", 'Q'}, {u"然", 'R'}, {u"撒", 'S'}, {u"塌", 'T'}, {u"挖", 'W'},
        {u"昔", 'X'}, {u"压", 'Y'}, {u"匝", 'Z'},
    };
    static const QCollator collator(QLocale(QLocale::Chinese, QLocale::China));
    const QString s(ch);
    if (collator.compare(s, QString::fromUtf16(table[0].boundary)) < 0)
        return QString();
    QString result;
    for (const auto& entry : table) {
        if (collator.compare(s, QString::fromUtf16(entry.boundary)) >= 0)
            result = QString(QLatin1Char(entry.letter));
        else
            break;
    }
    return result;
}
}

QString ContactsModel::initialOf(const QString& name)
{
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty())
        return QStringLiteral("#");
    const QChar ch = trimmed.at(0);
    if (ch.isLetter() && ch.unicode() < 128)
        return QString(ch.toUpper());
    if (ch.script() == QChar::Script_Han) {
        const QString py = pinyinInitial(ch);
        if (!py.isEmpty())
            return py;
    }
    return QStringLiteral("#");
}

ContactsModel::ContactsModel(QObject* parent)
    : QAbstractListModel(parent)
{
    loadContacts();
}

int ContactsModel::rowCount(const QModelIndex& parent) const
{
    if (parent.isValid()) return 0;
    return m_contacts.size();
}

QVariant ContactsModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() >= m_contacts.size()) {
        return QVariant();
    }

    const auto& contact = m_contacts.at(index.row());

    switch (role) {
    case NameRole:
        return contact.name;
    case NumberRole:
        return contact.number;
    case AvatarRole:
        return contact.avatar;
    case RowRole:
        return index.row();
    case SearchRole:
        return contact.name + QLatin1Char('\n') + contact.number;
    case InitialRole:
        return initialOf(contact.name);
    case SortKeyRole: {
        const QString initial = initialOf(contact.name);
        // "#" 组映射为 "~"（ASCII 大于 A-Z）排到最后；代理需关闭 locale 排序
        return (initial == QLatin1String("#") ? QStringLiteral("~") : initial)
               + contact.name.toLower();
    }
    }

    return QVariant();
}

QHash<int, QByteArray> ContactsModel::roleNames() const
{
    return {
        {NameRole,   "name"},
        {NumberRole, "number"},
        {AvatarRole, "avatar"},
        {RowRole,    "row"},
        {InitialRole, "initial"}
    };
}

void ContactsModel::addContact(const QString& name, const QString& number)
{
    ContactEntry entry;
    entry.name = name;
    entry.number = number;

    beginInsertRows(QModelIndex(), m_contacts.size(), m_contacts.size());
    m_contacts.append(entry);
    endInsertRows();

    saveContacts();
    LOG_INFO("Contact added: " + name + " (" + number + ")");
}

void ContactsModel::updateContact(int index, const QString& name, const QString& number)
{
    if (index < 0 || index >= m_contacts.size()) {
        return;
    }

    m_contacts[index].name = name;
    m_contacts[index].number = number;
    const QModelIndex idx = this->index(index);
    emit dataChanged(idx, idx);

    saveContacts();
    LOG_INFO("Contact updated: " + name + " (" + number + ")");
}

bool ContactsModel::hasNumber(const QString& number, int excludeIndex) const
{
    for (int i = 0; i < m_contacts.size(); ++i) {
        if (i != excludeIndex && m_contacts.at(i).number == number) {
            return true;
        }
    }
    return false;
}

void ContactsModel::removeContact(int index)
{
    if (index < 0 || index >= m_contacts.size()) {
        return;
    }

    beginRemoveRows(QModelIndex(), index, index);
    m_contacts.removeAt(index);
    endRemoveRows();

    saveContacts();
}

QList<int> ContactsModel::searchContacts(const QString& query) const
{
    QList<int> results;
    QString lowerQuery = query.toLower();

    for (int i = 0; i < m_contacts.size(); ++i) {
        const auto& contact = m_contacts.at(i);
        if (contact.name.toLower().contains(lowerQuery) ||
            contact.number.contains(query)) {
            results.append(i);
        }
    }

    return results;
}

void ContactsModel::loadContacts()
{
    QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QString path = dataDir + "/config/contacts.json";

    QFile file(path);
    if (!file.exists()) {
        return;
    }

    if (!file.open(QIODevice::ReadOnly)) {
        return;
    }

    QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    file.close();

    if (!doc.isArray()) {
        return;
    }

    beginResetModel();
    m_contacts.clear();

    QJsonArray arr = doc.array();
    for (const auto& val : arr) {
        QJsonObject obj = val.toObject();
        ContactEntry entry;
        entry.name = obj["name"].toString();
        entry.number = obj["number"].toString();
        entry.avatar = obj["avatar"].toString();
        m_contacts.append(entry);
    }

    endResetModel();
    LOG_INFO("Loaded " + QString::number(m_contacts.size()) + " contacts");
}

void ContactsModel::saveContacts()
{
    QJsonArray arr;
    for (const auto& contact : m_contacts) {
        QJsonObject obj;
        obj["name"] = contact.name;
        obj["number"] = contact.number;
        obj["avatar"] = contact.avatar;
        arr.append(obj);
    }

    QJsonDocument doc(arr);
    QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QString path = dataDir + "/config/contacts.json";

    QDir dir(dataDir + "/config");
    if (!dir.exists()) {
        dir.mkpath(".");
    }

    QFile file(path);
    if (file.open(QIODevice::WriteOnly)) {
        file.write(doc.toJson(QJsonDocument::Indented));
        file.close();
    }
}
