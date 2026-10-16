#pragma once

#include <QAbstractListModel>
#include <QList>
#include <QDateTime>
#include "sip/CallManager.h"

/**
 * @brief 通话记录列表模型
 *
 * 为 QML 提供通话历史数据的列表模型，支持按方向筛选与按号码/名称搜索。
 * 筛选（filter）："all" / "incoming"（呼入）/ "outgoing"（外呼）/ "missed"（未接来电）
 */
class CallHistoryModel : public QAbstractListModel
{
    Q_OBJECT

    Q_PROPERTY(QString filter READ filter WRITE setFilter NOTIFY filterChanged)
    Q_PROPERTY(QString searchText READ searchText WRITE setSearchText NOTIFY searchTextChanged)
    // 全部记录数（不受筛选影响，用于区分"无记录"与"无匹配"）
    Q_PROPERTY(int totalCount READ totalCount NOTIFY countsChanged)
    Q_PROPERTY(int missedCount READ missedCount NOTIFY countsChanged)

public:
    enum Roles {
        NumberRole = Qt::UserRole + 1,
        NameRole,
        DirectionRole,
        TimestampRole,
        DurationRole,
        DurationTextRole,
        AnsweredRole,
        AccountRole,
        DateGroupRole,
        TimeTextRole,
        RecordingRole,     // 录音文件 URL（file://，文件不存在时为空）
        HasRecordingRole
    };

    explicit CallHistoryModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    QString filter() const { return m_filter; }
    void setFilter(const QString& filter);
    QString searchText() const { return m_searchText; }
    void setSearchText(const QString& text);
    int totalCount() const { return m_entries.size(); }
    int missedCount() const;

    /**
     * @brief 从 CallManager 刷新数据
     */
    Q_INVOKABLE void refresh();

    /**
     * @brief 清空通话记录
     */
    Q_INVOKABLE void clear();

    /**
     * @brief 删除当前列表中的第 row 条记录
     */
    Q_INVOKABLE void remove(int row);

    /**
     * @brief 与指定号码的最近通话（不受筛选/搜索影响），供联系人详情展示
     */
    Q_INVOKABLE QVariantList recentCalls(const QString& number, int limit = 5) const;

    /**
     * @brief 在 Finder 中显示录音文件
     */
    Q_INVOKABLE void revealRecording(int row) const;

signals:
    void filterChanged();
    void searchTextChanged();
    void countsChanged();

private:
    bool matches(const CallHistoryEntry& entry) const;
    /**
     * @brief 记录对应的录音文件：优先用记录中保存的路径；旧记录（无路径）按
     *        录音文件名中的时间与双方号码在当天录音目录中匹配
     */
    QString resolveRecording(const CallHistoryEntry& entry) const;
    void rebuild();

    QList<CallHistoryEntry> m_entries;
    QList<int> m_visible;  // 筛选后可见行 → m_entries 下标
    QString m_filter = QStringLiteral("all");
    QString m_searchText;
};
