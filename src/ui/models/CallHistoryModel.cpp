#include "CallHistoryModel.h"

CallHistoryModel::CallHistoryModel(QObject* parent)
    : QAbstractListModel(parent)
{
}

int CallHistoryModel::rowCount(const QModelIndex& parent) const
{
    if (parent.isValid()) return 0;
    return m_entries.size();
}

QVariant CallHistoryModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() >= m_entries.size()) {
        return QVariant();
    }

    const auto& entry = m_entries.at(index.row());

    switch (role) {
    case NumberRole:
        return entry.number;
    case NameRole:
        return entry.name;
    case DirectionRole:
        return entry.direction;
    case TimestampRole:
        return entry.timestamp;
    case DurationRole:
        return entry.durationSeconds;
    case DurationTextRole: {
        int mins = entry.durationSeconds / 60;
        int secs = entry.durationSeconds % 60;
        if (entry.durationSeconds == 0) {
            return entry.direction == "missed" ? "Missed" : "0:00";
        }
        return QString("%1:%2").arg(mins).arg(secs, 2, 10, QChar('0'));
    }
    }

    return QVariant();
}

QHash<int, QByteArray> CallHistoryModel::roleNames() const
{
    return {
        {NumberRole,     "number"},
        {NameRole,       "name"},
        {DirectionRole,  "direction"},
        {TimestampRole,  "timestamp"},
        {DurationRole,   "duration"},
        {DurationTextRole, "durationText"}
    };
}

void CallHistoryModel::refresh()
{
    beginResetModel();
    m_entries = CallManager::instance().callHistory();
    endResetModel();
}

void CallHistoryModel::clear()
{
    CallManager::instance().clearCallHistory();
    beginResetModel();
    m_entries.clear();
    endResetModel();
}
