#pragma once

#include <QByteArray>
#include <QString>

/**
 * @brief 加密工具类
 *
 * 提供授权系统需要的加密功能：
 * - HMAC-SHA256 签名
 * - SHA-256 哈希
 * - Base64 编解码
 * - 激活码格式化
 */
namespace CryptoUtils {

/**
 * @brief 计算 HMAC-SHA256 签名
 */
QByteArray hmacSha256(const QByteArray& data, const QByteArray& key);

/**
 * @brief 计算 SHA-256 哈希
 */
QByteArray sha256(const QByteArray& data);

/**
 * @brief Base64 编码（URL-safe 变体）
 */
QString toBase64(const QByteArray& data);

/**
 * @brief Base64 解码（URL-safe 变体）
 */
QByteArray fromBase64(const QString& encoded);

/**
 * @brief 将激活码格式化为 4 字符一组（便于阅读和抄录）
 */
QString formatActivationCode(const QString& raw);

/**
 * @brief 去除激活码的格式字符（空格、换行、连字符）
 */
QString unformatActivationCode(const QString& formatted);

} // namespace CryptoUtils
