#include "StorageManager.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFileInfoList>
#include <QDate>
#include <QDateTime>
#include <QRegularExpression>
#include <QStringList>

QString StorageManager::baseDir()
{
    QString path = QDir::homePath() + "/Documents/voice9-phone";
    QDir dir(path);
    if (!dir.exists()) {
        dir.mkpath(".");
    }
    return path;
}

QString StorageManager::logsDir()
{
    QString path = baseDir() + "/logs";
    QDir dir(path);
    if (!dir.exists()) {
        dir.mkpath(".");
    }
    return path;
}

QString StorageManager::recordRootDir()
{
    QString path = baseDir() + "/record";
    QDir dir(path);
    if (!dir.exists()) {
        dir.mkpath(".");
    }
    return path;
}

QString StorageManager::dailyLogFilePath()
{
    return logsDir() + "/" + QDate::currentDate().toString("yyyyMMdd") + ".log";
}

QString StorageManager::dailyRecordDir()
{
    QString path = recordRootDir() + "/" + QDate::currentDate().toString("yyyyMMdd");
    QDir dir(path);
    if (!dir.exists()) {
        dir.mkpath(".");
    }
    return path;
}

QString StorageManager::sanitizeFileName(const QString& name)
{
    QString out = name;
    out.replace(QRegularExpression(QStringLiteral("[\\/:*?\"<>|\\s]")), QStringLiteral("_"));
    if (out.isEmpty()) {
        out = QStringLiteral("unknown");
    }
    return out;
}

void StorageManager::cleanupLogs(int keepDays)
{
    if (keepDays <= 0) {
        return;
    }

    QDir dir(logsDir());
    if (!dir.exists()) {
        return;
    }

    QDate cutoff = QDate::currentDate().addDays(-keepDays);
    const QFileInfoList files = dir.entryInfoList(
        QStringList() << QStringLiteral("*.log"), QDir::Files);

    for (const QFileInfo& fi : files) {
        if (fi.lastModified().date() < cutoff) {
            QFile::remove(fi.absoluteFilePath());
        }
    }
}

void StorageManager::cleanupRecordings(int keepDays)
{
    if (keepDays <= 0) {
        return;
    }

    QDir root(recordRootDir());
    if (!root.exists()) {
        return;
    }

    QDate cutoff = QDate::currentDate().addDays(-keepDays);
    const QFileInfoList dirs = root.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot);

    static const QRegularExpression dateRe(QStringLiteral("^\\d{8}$"));
    for (const QFileInfo& di : dirs) {
        const QString name = di.fileName();
        if (!dateRe.match(name).hasMatch()) {
            continue;
        }
        QDate d = QDate::fromString(name, QStringLiteral("yyyyMMdd"));
        if (d.isValid() && d < cutoff) {
            QDir(di.absoluteFilePath()).removeRecursively();
        }
    }
}
