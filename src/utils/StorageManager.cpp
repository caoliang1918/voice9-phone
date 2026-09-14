#include "StorageManager.h"
#include "Logger.h"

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

QString StorageManager::soundsDir()
{
    QString path = baseDir() + "/sounds";
    QDir dir(path);
    if (!dir.exists()) {
        dir.mkpath(".");
    }
    return path;
}

void StorageManager::copyBundledSounds()
{
    QString dstDir = soundsDir();
    // 需要复制的铃声文件列表（必须在 resources.qrc 中注册）
    QStringList files = {"ring.wav", "ring_ring.wav"};

    for (const QString& fileName : files) {
        QString dstPath = dstDir + "/" + fileName;
        // 不覆盖已有文件（用户可能已自定义）
        if (QFile::exists(dstPath)) {
            continue;
        }
        QString srcPath = ":/sounds/" + fileName;
        if (QFile::copy(srcPath, dstPath)) {
            LOG_INFO("Copied bundled sound: " + fileName + " -> " + dstPath);
        } else {
            LOG_WARNING("Failed to copy bundled sound: " + fileName);
        }
    }
}

QString StorageManager::logFilePath()
{
    return logsDir() + "/voice9-phone.log";
}

QString StorageManager::compressedLogFilePath(const QDate& date)
{
    return logsDir() + "/voice9-phone." + date.toString("yyyy-MM-dd") + ".gz";
}

// ─── gzip 压缩（纯 Qt 实现，不依赖外部命令，跨平台）────────────────────
// 基于 qCompress 构造 gzip：先解出 raw deflate 流，再补 gzip 固定头 +
// CRC32 + ISIZE 尾部即可。

static quint32 g_crc32Table[256];
static bool g_crc32TableReady = false;

static void ensureCrc32Table()
{
    if (g_crc32TableReady) {
        return;
    }
    for (quint32 i = 0; i < 256; ++i) {
        quint32 c = i;
        for (int k = 0; k < 8; ++k) {
            c = (c & 1) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
        }
        g_crc32Table[i] = c;
    }
    g_crc32TableReady = true;
}

static quint32 crc32Of(const QByteArray& data)
{
    ensureCrc32Table();
    quint32 c = 0xFFFFFFFFu;
    for (char ch : data) {
        c = g_crc32Table[(c ^ static_cast<quint8>(ch)) & 0xFF] ^ (c >> 8);
    }
    return c ^ 0xFFFFFFFFu;
}

static void appendLe32(QByteArray& out, quint32 v)
{
    out.append(static_cast<char>(v & 0xFF));
    out.append(static_cast<char>((v >> 8) & 0xFF));
    out.append(static_cast<char>((v >> 16) & 0xFF));
    out.append(static_cast<char>((v >> 24) & 0xFF));
}

bool StorageManager::compressToGzip(const QString& srcPath, const QString& dstPath)
{
    QFile src(srcPath);
    if (!src.open(QIODevice::ReadOnly)) {
        return false;
    }
    const QByteArray data = src.readAll();
    src.close();
    if (data.isEmpty()) {
        return false;
    }

    // qCompress 产出 = 4 字节 Qt 长度头 + 完整 zlib 流（2 字节 zlib 头
    // + raw deflate + 4 字节 adler32 尾）。gzip body 需要的是 raw deflate，
    // 因此依次去掉 Qt 长度头、zlib 头与 adler32 尾，再补 gzip 头 + CRC32 + ISIZE。
    const QByteArray zlibData = qCompress(data, 9).mid(4);
    const QByteArray deflateData = zlibData.mid(2, zlibData.size() - 6);

    QByteArray gz;
    // gzip 固定头：1f 8b 08 00 + MTIME=0 + XFL=0 + OS=0(FAT，通用)
    gz.append("\x1f\x8b\x08\x00", 4);
    gz.append(6, '\0');
    gz.append(deflateData);
    appendLe32(gz, crc32Of(data));    // CRC32
    appendLe32(gz, static_cast<quint32>(data.size())); // ISIZE（原始长度）

    QFile dst(dstPath);
    if (!dst.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return false;
    }
    const qint64 written = dst.write(gz);
    dst.close();
    return written == gz.size();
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

    // 归档日志：voice9-phone.yyyy-MM-dd.gz，按文件名日期判断
    static const QRegularExpression gzRe(
        QStringLiteral("^voice9-phone\\.(\\d{4}-\\d{2}-\\d{2})\\.gz$"));
    const QFileInfoList gzFiles = dir.entryInfoList(
        QStringList() << QStringLiteral("voice9-phone.*.gz"), QDir::Files);
    for (const QFileInfo& fi : gzFiles) {
        const auto m = gzRe.match(fi.fileName());
        if (!m.hasMatch()) {
            continue;
        }
        const QDate d = QDate::fromString(m.captured(1), QStringLiteral("yyyy-MM-dd"));
        if (d.isValid() && d < cutoff) {
            QFile::remove(fi.absoluteFilePath());
        }
    }

    // 兼容旧格式按天日志（yyyyMMdd.log），按文件修改时间判断
    static const QRegularExpression oldRe(QStringLiteral("^\\d{8}\\.log$"));
    const QFileInfoList oldLogs = dir.entryInfoList(
        QStringList() << QStringLiteral("*.log"), QDir::Files);
    for (const QFileInfo& fi : oldLogs) {
        if (!oldRe.match(fi.fileName()).hasMatch()) {
            continue;
        }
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
