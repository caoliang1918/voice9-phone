#include "CallHistoryModel.h"

#include <QLocale>

CallHistoryModel::CallHistoryModel(QObject* parent)
    : QAbstractListModel(parent)
{
}

int CallHistoryModel::rowCount(const QModelIndex& parent) const
{
    if (parent.isValid()) return 0;
    return m_visible.size();
}

QVariant CallHistoryModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() >= m_visible.size()) {
        return QVariant();
    }

    const auto& entry = m_entries.at(m_visible.at(index.row()));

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
        if (!entry.answered) {
            return entry.direction == "incoming" ? QStringLiteral("Missed")
                                                 : QStringLiteral("No answer");
        }
        int hours = entry.durationSeconds / 3600;
        int mins = (entry.durationSeconds % 3600) / 60;
        int secs = entry.durationSeconds % 60;
        if (hours > 0) {
            return QString("%1:%2:%3").arg(hours)
                .arg(mins, 2, 10, QChar('0')).arg(secs, 2, 10, QChar('0'));
        }
        return QString("%1:%2").arg(mins).arg(secs, 2, 10, QChar('0'));
    }
    case AnsweredRole:
        return entry.answered;
    case AccountRole:
        return entry.accountId;
    case DateGroupRole: {
        // 分组标题：Today / Yesterday / 本年内 "MMM d" / 更早 "MMM d, yyyy"
        const QDate date = entry.timestamp.date();
        const QDate today = QDate::currentDate();
        if (date == today) return QStringLiteral("Today");
        if (date == today.addDays(-1)) return QStringLiteral("Yesterday");
        const QLocale en(QLocale::English);
        return date.year() == today.year() ? en.toString(date, "MMM d")
                                           : en.toString(date, "MMM d, yyyy");
    }
    case TimeTextRole:
        return entry.timestamp.toString("HH:mm");
    }

    return QVariant();
}

QHash<int, QByteArray> CallHistoryModel::roleNames() const
{
    return {
        {NumberRole,       "number"},
        {NameRole,         "name"},
        {DirectionRole,    "direction"},
        {TimestampRole,    "timestamp"},
        {DurationRole,     "duration"},
        {DurationTextRole, "durationText"},
        {AnsweredRole,     "answered"},
        {AccountRole,      "account"},
        {DateGroupRole,    "dateGroup"},
        {TimeTextRole,     "timeText"}
    };
}

void CallHistoryModel::setFilter(const QString& filter)
{
    if (m_filter == filter) return;
    m_filter = filter;
    emit filterChanged();
    rebuild();
}

void CallHistoryModel::setSearchText(const QString& text)
{
    const QString trimmed = text.trimmed();
    if (m_searchText == trimmed) return;
    m_searchText = trimmed;
    emit searchTextChanged();
    rebuild();
}

int CallHistoryModel::missedCount() const
{
    int count = 0;
    for (const auto& entry : m_entries) {
        if (entry.direction == "incoming" && !entry.answered) ++count;
    }
    return count;
}

bool CallHistoryModel::matches(const CallHistoryEntry& entry) const
{
    if (m_filter == "incoming" && entry.direction != "incoming") return false;
    if (m_filter == "outgoing" && entry.direction != "outgoing") return false;
    if (m_filter == "missed" && (entry.direction != "incoming" || entry.answered)) return false;

    if (!m_searchText.isEmpty()) {
        return entry.number.contains(m_searchText, Qt::CaseInsensitive)
            || entry.name.contains(m_searchText, Qt::CaseInsensitive);
    }
    return true;
}

void CallHistoryModel::rebuild()
{
    beginResetModel();
    m_visible.clear();
    for (int i = 0; i < m_entries.size(); ++i) {
        if (matches(m_entries.at(i))) m_visible.append(i);
    }
    endResetModel();
}

void CallHistoryModel::refresh()
{
    m_entries = CallManager::instance().callHistory();
    rebuild();
    emit countsChanged();
}

void CallHistoryModel::clear()
{
    // CallManager 清空后发出 callHistoryChanged，由 refresh() 同步本模型
    CallManager::instance().clearCallHistory();
}

void CallHistoryModel::remove(int row)
{
    if (row < 0 || row >= m_visible.size()) return;
    CallManager::instance().removeCallHistory(m_visible.at(row));
}
