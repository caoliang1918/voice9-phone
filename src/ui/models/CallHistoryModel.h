#pragma once

#include <QAbstractListModel>
#include <QList>
#include <QDateTime>
#include "sip/CallManager.h"

/**
 * @brief 通话记录列表模型
 *
 * 为 QML 提供通话历史数据的列表模型。
 */
class CallHistoryModel : public QAbstractListModel
{
    Q_OBJECT

public:
    enum Roles {
        NumberRole = Qt::UserRole + 1,
        NameRole,
        DirectionRole,
        TimestampRole,
        DurationRole,
        DurationTextRole
    };

    explicit CallHistoryModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    /**
     * @brief 从 CallManager 刷新数据
     */
    Q_INVOKABLE void refresh();

    /**
     * @brief 清空通话记录
     */
    Q_INVOKABLE void clear();

private:
    QList<CallHistoryEntry> m_entries;
};
