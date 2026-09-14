#pragma once

#include <QDate>
#include <QString>

/**
 * @brief 存储目录管理
 *
 * 统一管理日志与录音文件的存储位置：
 * - 日志:    ~/Documents/voice9-phone/logs/voice9-phone.log（当前活动日志，固定名）
 *            ~/Documents/voice9-phone/logs/voice9-phone.yyyy-MM-dd.gz（跨天后归档的压缩历史）
 * - 录音:    ~/Documents/voice9-phone/record/YYYYMMDD/主叫_被叫_毫秒时间戳.wav（按天分目录）
 * 并提供按保留天数清理过期文件的工具方法。
 */
class StorageManager
{
public:
    /**
     * @brief 存储根目录 (~/Documents/voice9-phone)
     */
    static QString baseDir();

    /**
     * @brief 日志目录 (~/Documents/voice9-phone/logs)
     */
    static QString logsDir();

    /**
     * @brief 录音根目录 (~/Documents/voice9-phone/record)
     */
    static QString recordRootDir();

    /**
     * @brief 铃声目录 (~/Documents/voice9-phone/sounds)
     */
    static QString soundsDir();

    /**
     * @brief 将 Qt 资源中的铃声文件复制到 sounds 目录（不覆盖已有文件）
     */
    static void copyBundledSounds();

    /**
     * @brief 当前活动日志文件路径（固定名 voice9-phone.log）
     */
    static QString logFilePath();

    /**
     * @brief 归档日志路径（voice9-phone.yyyy-MM-dd.gz）
     */
    static QString compressedLogFilePath(const QDate& date);

    /**
     * @brief 将源文件 gzip 压缩为目标文件（失败返回 false）
     */
    static bool compressToGzip(const QString& srcPath, const QString& dstPath);

    /**
     * @brief 当天录音目录（不存在则创建）
     */
    static QString dailyRecordDir();

    /**
     * @brief 将文件名中的非法字符替换为下划线
     */
    static QString sanitizeFileName(const QString& name);

    /**
     * @brief 清理日志目录中超过 keepDays 天的归档文件（voice9-phone.*.gz）
     */
    static void cleanupLogs(int keepDays = 5);

    /**
     * @brief 清理录音根目录中超过 keepDays 天的按天目录
     */
    static void cleanupRecordings(int keepDays = 30);
};
