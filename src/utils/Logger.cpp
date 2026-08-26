#include "Logger.h"
#include "StorageManager.h"

#include <QCoreApplication>
#include <QStandardPaths>
#include <QDir>

Logger::Logger(QObject* parent)
    : QObject(parent)
{
}

Logger::~Logger()
{
    if (m_logFile.isOpen()) {
        m_logFile.close();
    }
}

Logger& Logger::instance()
{
    static Logger inst;
    return inst;
}

void Logger::init(const QString& logFilePath)
{
    // 未指定路径时使用默认位置：~/Documents/voice9-phone/logs/voice9-phone.log（固定名）
    QString path = logFilePath;
    if (path.isEmpty()) {
        path = StorageManager::logFilePath();
    }
    m_dailyRollEnabled = logFilePath.isEmpty();

    // 确保日志文件目录存在
    QFileInfo fi(path);
    QDir dir = fi.absoluteDir();
    if (!dir.exists()) {
        dir.mkpath(".");
    }

    // 固定名日志：若已有的 voice9-phone.log 最后修改时间不是今天，
    // 说明上次运行跨了天，先归档压缩为 voice9-phone.yyyy-MM-dd.gz 再重新开始写
    if (m_dailyRollEnabled && fi.exists()) {
        const QDate fileDate = fi.lastModified().date();
        const QDate today = QDate::currentDate();
        if (fileDate.isValid() && fileDate < today) {
            StorageManager::compressToGzip(path, StorageManager::compressedLogFilePath(fileDate));
            QFile::remove(path);
        }
    }
    m_logDate = QDate::currentDate();

    m_logFile.setFileName(path);
    m_fileOutput = m_logFile.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text);

    // 每分钟检查一次是否需要切换当天日志文件，并清理过期日志
    if (!m_rollTimer) {
        m_rollTimer = new QTimer(this);
        m_rollTimer->setInterval(60 * 1000);
        QObject::connect(m_rollTimer, &QTimer::timeout, [this]() {
            rollLogFileIfNeeded();
        });
        m_rollTimer->start();
    }

    cleanupOldLogs();

    info("Logger initialized", "Logger::init");
}

void Logger::rollLogFileIfNeeded()
{
    if (!m_dailyRollEnabled) {
        return;
    }

    const QDate today = QDate::currentDate();
    if (m_logDate == today && m_logFile.isOpen()) {
        return;
    }

    if (m_logFile.isOpen()) {
        m_logFile.close();
    }

    // 跨天归档：voice9-phone.log → voice9-phone.yyyy-MM-dd.gz
    // 归档日期用 m_logDate（文件内容对应的日期，而非新的一天）
    const QString currentPath = StorageManager::logFilePath();
    if (QFile::exists(currentPath)) {
        const QDate archiveDate = m_logDate.isValid() ? m_logDate : today;
        const QString dstPath = StorageManager::compressedLogFilePath(archiveDate);
        // 同名归档已存在（如多次重启）则覆盖
        QFile::remove(dstPath);
        if (StorageManager::compressToGzip(currentPath, dstPath)) {
            QFile::remove(currentPath);
        } else {
            // 压缩失败：保留原文件继续追加，避免丢失日志
            warning("Failed to archive log file: " + currentPath, "Logger::rollLogFileIfNeeded");
        }
    }

    m_logDate = today;
    m_fileOutput = m_logFile.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text);
    cleanupOldLogs();

    info("Log rolled to new day", "Logger::rollLogFileIfNeeded");
}

void Logger::cleanupOldLogs()
{
    StorageManager::cleanupLogs(5);
}

void Logger::setLogLevel(LogLevel level)
{
    m_logLevel = level;
}

void Logger::debug(const QString& msg, const QString& context)
{
    writeLog(Debug, msg, context);
}

void Logger::info(const QString& msg, const QString& context)
{
    writeLog(Info, msg, context);
}

void Logger::warning(const QString& msg, const QString& context)
{
    writeLog(Warning, msg, context);
}

void Logger::error(const QString& msg, const QString& context)
{
    writeLog(Error, msg, context);
}

void Logger::writeLog(LogLevel level, const QString& msg, const QString& context)
{
    if (level < m_logLevel) {
        return;
    }

    QMutexLocker locker(&m_mutex);

    QString timestamp = QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss.zzz");
    QString levelStr = levelToString(level);
    QString ctx = context.isEmpty() ? "" : QString("[%1] ").arg(context);
    QString logLine = QString("%1 [%2] %3%4\n").arg(timestamp, levelStr, ctx, msg);

    // 输出到控制台
    qDebug().noquote() << logLine.trimmed();

    // 输出到文件
    if (m_fileOutput && m_logFile.isOpen()) {
        QTextStream stream(&m_logFile);
        stream << logLine;
        stream.flush();
    }
}

QString Logger::levelToString(LogLevel level) const
{
    switch (level) {
    case Debug:   return "DEBUG";
    case Info:    return "INFO ";
    case Warning: return "WARN ";
    case Error:   return "ERROR";
    }
    return "UNKNOWN";
}
