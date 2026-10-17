#include "CallHistoryModel.h"

#include "utils/StorageManager.h"

#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QLocale>
#include <QProcess>
#include <QUrl>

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
        return entry.timestamp.toString("HH:mm:ss");
    case RecordingRole: {
        const QString path = resolveRecording(entry);
        return path.isEmpty() ? QString() : QUrl::fromLocalFile(path).toString();
    }
    case HasRecordingRole:
        return !resolveRecording(entry).isEmpty();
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
        {TimeTextRole,     "timeText"},
        {RecordingRole,    "recording"},
        {HasRecordingRole, "hasRecording"}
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

QVariantList CallHistoryModel::recentCalls(const QString& number, int limit) const
{
    QVariantList result;
    for (const auto& entry : m_entries) {
        if (entry.number != number)
            continue;
        const QDate date = entry.timestamp.date();
        const QDate today = QDate::currentDate();
        QString dateText;
        if (date == today) dateText = QStringLiteral("Today");
        else if (date == today.addDays(-1)) dateText = QStringLiteral("Yesterday");
        else dateText = QLocale(QLocale::English).toString(date, date.year() == today.year() ? "MMM d" : "MMM d, yyyy");

        QString durationText;
        if (!entry.answered) {
            durationText = entry.direction == "incoming" ? QStringLiteral("Missed") : QStringLiteral("No answer");
        } else {
            const int m = entry.durationSeconds / 60, sec = entry.durationSeconds % 60;
            durationText = QString("%1:%2").arg(m).arg(sec, 2, 10, QChar('0'));
        }

        result.append(QVariantMap{
            {"direction", entry.direction},
            {"answered", entry.answered},
            {"account", entry.accountId},
            {"when", dateText + "  " + entry.timestamp.toString("HH:mm:ss")},
            {"durationText", durationText}
        });
        if (result.size() >= limit)
            break;
    }
    return result;
}

QString CallHistoryModel::resolveRecording(const CallHistoryEntry& entry) const
{
    if (!entry.recordingFile.isEmpty())
        return QFileInfo::exists(entry.recordingFile) ? entry.recordingFile : QString();

    // 未接通的通话没有录音。旧版本会在回铃音（early media）阶段误录，
    // 这些遗留文件不再关联到历史记录
    if (!entry.answered)
        return QString();

    // 旧记录（没有保存路径）：录音文件名为 "yyyy-MM-dd_HH-mm-ss_主叫_被叫_ID.wav"，
    // 按 本机账号 + 对方号码 + 时间窗口 匹配：
    // 录音开始 ≈ 记录开始时间（挂断 - 时长），容差 10 秒
    const QString local = StorageManager::sanitizeFileName(entry.accountId.section('@', 0, 0));
    const int before = 10;
    const QDir dir(StorageManager::recordRootDir() + "/" + entry.timestamp.date().toString("yyyyMMdd"));
    if (!dir.exists())
        return QString();

    const QString remote = StorageManager::sanitizeFileName(entry.number);
    const QStringList files = dir.entryList({QStringLiteral("*.wav")}, QDir::Files, QDir::Name);
    for (const QString& name : files) {
        const QStringList parts = name.split('_');
        if (parts.size() < 5)
            continue;
        const QDateTime t = QDateTime::fromString(parts[0] + "_" + parts[1], "yyyy-MM-dd_HH-mm-ss");
        const bool incoming = entry.direction == "incoming";
        const QString& fileRemote = incoming ? parts[2] : parts[3];
        const QString& fileLocal = incoming ? parts[3] : parts[2];
        if (fileRemote != remote || (!local.isEmpty() && fileLocal != local) || !t.isValid())
            continue;
        const qint64 delta = entry.timestamp.secsTo(t);  // 录音开始 - 记录时间
        if (delta >= -before && delta <= 10)
            return dir.absoluteFilePath(name);
    }
    return QString();
}

void CallHistoryModel::revealRecording(int row) const
{
    if (row < 0 || row >= m_visible.size())
        return;
    const QString path = resolveRecording(m_entries.at(m_visible.at(row)));
    if (path.isEmpty())
        return;
#ifdef Q_OS_MACOS
    QProcess::startDetached("open", {"-R", path});
#elif defined(Q_OS_WIN)
    QProcess::startDetached("explorer", {"/select,", QDir::toNativeSeparators(path)});
#else
    QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(path).absolutePath()));
#endif
}

void CallHistoryModel::remove(int row)
{
    if (row < 0 || row >= m_visible.size()) return;
    CallManager::instance().removeCallHistory(m_visible.at(row));
}
