#pragma once

#include <QString>

/**
 * @brief 存储目录管理
 *
 * 统一管理日志与录音文件的存储位置：
 * - 日志:    ~/Documents/voice9-phone/logs/20260818.log（每天一个文件）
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
     * @brief 当天日志文件路径
     */
    static QString dailyLogFilePath();

    /**
     * @brief 当天录音目录（不存在则创建）
     */
    static QString dailyRecordDir();

    /**
     * @brief 将文件名中的非法字符替换为下划线
     */
    static QString sanitizeFileName(const QString& name);

    /**
     * @brief 清理日志目录中超过 keepDays 天的文件
     */
    static void cleanupLogs(int keepDays = 5);

    /**
     * @brief 清理录音根目录中超过 keepDays 天的按天目录
     */
    static void cleanupRecordings(int keepDays = 30);
};
