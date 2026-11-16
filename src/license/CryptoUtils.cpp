#include "CryptoUtils.h"

#include <QCryptographicHash>
#include <QMessageAuthenticationCode>

QByteArray CryptoUtils::hmacSha256(const QByteArray& data, const QByteArray& key)
{
    return QMessageAuthenticationCode::hash(data, key, QCryptographicHash::Sha256);
}

QByteArray CryptoUtils::sha256(const QByteArray& data)
{
    return QCryptographicHash::hash(data, QCryptographicHash::Sha256);
}

QString CryptoUtils::toBase64(const QByteArray& data)
{
    // 使用 URL-safe 变体：+ → -，/ → _，去掉末尾 =
    QString b64 = data.toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals);
    return b64;
}

QByteArray CryptoUtils::fromBase64(const QString& encoded)
{
    // URL-safe Base64 解码
    return QByteArray::fromBase64(encoded.toUtf8(), QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals);
}

QString CryptoUtils::formatActivationCode(const QString& raw)
{
    // 每 4 个字符一组，用 - 分隔，每 5 组换行
    QString formatted;
    int groupCount = 0;
    for (int i = 0; i < raw.length(); ++i) {
        if (i > 0 && i % 4 == 0) {
            formatted += '-';
            groupCount++;
            if (groupCount % 5 == 0) {
                formatted += '\n';
            }
        }
        formatted += raw[i];
    }
    return formatted;
}

QString CryptoUtils::unformatActivationCode(const QString& formatted)
{
    // 去除所有空格、换行、连字符
    QString result = formatted;
    result.remove(' ');
    result.remove('\n');
    result.remove('\r');
    result.remove('-');
    return result;
}
