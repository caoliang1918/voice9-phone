#include "Logger.h"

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
    QString path = logFilePath;
    if (path.isEmpty()) {
        QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        QDir dir(dataDir);
        if (!dir.exists()) {
            dir.mkpath(".");
        }
        path = dataDir + "/logs/voice9phone.log";
    }

    // 确保日志文件目录存在
    QFileInfo fi(path);
    QDir dir = fi.absoluteDir();
    if (!dir.exists()) {
        dir.mkpath(".");
    }

    m_logFile.setFileName(path);
    m_fileOutput = m_logFile.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text);

    info("Logger initialized", "Logger::init");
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
