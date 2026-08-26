#pragma once

#include <QObject>
#include <QString>
#include <QFile>
#include <QTextStream>
#include <QDateTime>
#include <QDate>
#include <QMutex>
#include <QDebug>
#include <QTimer>

/**
 * @brief 简单的日志工具类
 *
 * 提供统一的日志输出接口，支持文件输出和控制台输出。
 * 日志级别: DEBUG, INFO, WARNING, ERROR
 */
class Logger : public QObject
{
    Q_OBJECT

public:
    enum LogLevel {
        Debug   = 0,
        Info    = 1,
        Warning = 2,
        Error   = 3
    };
    Q_ENUM(LogLevel)

    static Logger& instance();

    void init(const QString& logFilePath = QString());
    void setLogLevel(LogLevel level);
    LogLevel logLevel() const { return m_logLevel; }

    void debug(const QString& msg, const QString& context = QString());
    void info(const QString& msg, const QString& context = QString());
    void warning(const QString& msg, const QString& context = QString());
    void error(const QString& msg, const QString& context = QString());

private:
    explicit Logger(QObject* parent = nullptr);
    ~Logger() override;
    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;

    void writeLog(LogLevel level, const QString& msg, const QString& context);
    QString levelToString(LogLevel level) const;

    // 跨天时把 voice9-phone.log 归档压缩为 voice9-phone.yyyy-MM-dd.gz
    // 并清理过期归档（日志默认保留最近 5 天）
    void rollLogFileIfNeeded();
    void cleanupOldLogs();

    LogLevel m_logLevel = Debug;
    QFile m_logFile;
    bool m_fileOutput = false;
    bool m_dailyRollEnabled = false;
    QDate m_logDate; // 当前日志文件对应的日期，用于跨天判断
    QMutex m_mutex;
    QTimer* m_rollTimer = nullptr;
};

// 便捷宏
#define LOG_DEBUG(msg)   Logger::instance().debug(msg, QLatin1StringView(__FUNCTION__))
#define LOG_INFO(msg)    Logger::instance().info(msg, QLatin1StringView(__FUNCTION__))
#define LOG_WARNING(msg) Logger::instance().warning(msg, QLatin1StringView(__FUNCTION__))
#define LOG_ERROR(msg)   Logger::instance().error(msg, QLatin1StringView(__FUNCTION__))
