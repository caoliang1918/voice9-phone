#include "ContactsModel.h"
#include "utils/Logger.h"

#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QFile>
#include <QDir>
#include <QStandardPaths>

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
    }

    return QVariant();
}

QHash<int, QByteArray> ContactsModel::roleNames() const
{
    return {
        {NameRole,   "name"},
        {NumberRole, "number"},
        {AvatarRole, "avatar"}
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
