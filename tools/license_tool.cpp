/**
 * Voice9 Phone 授权生成工具
 *
 * 用法：
 *   license_tool --machine-id=XXXX-XXXX-XXXX-XXXX --days=365 [--tier=pro]
 *   license_tool --machine-id=XXXX-XXXX-XXXX-XXXX --expire=2027-01-01 [--tier=pro]
 *
 * 输出：
 *   激活码（可直接复制给用户的文本）
 */

#include <iostream>
#include <string>
#include <cstring>
#include <ctime>

#include <QCoreApplication>
#include <QString>
#include <QByteArray>
#include <QJsonObject>
#include <QJsonDocument>
#include <QDate>
#include <QCommandLineParser>
#include <QMessageAuthenticationCode>
#include <QCryptographicHash>

// 内置签名密钥（与 LicenseManager 共享）
static QByteArray signingKey()
{
    return QByteArrayLiteral("Voice9_Phone_License_Key_2026_Secret!");
}

// Base64 URL-safe 编码
static QString toBase64(const QByteArray& data)
{
    return data.toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals);
}

// 格式化激活码（每 4 字符一组，每 5 组换行）
static QString formatActivationCode(const QString& raw)
{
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

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    app.setApplicationName("Voice9 License Tool");
    app.setApplicationVersion("1.0.0");

    QCommandLineParser parser;
    parser.setApplicationDescription("Voice9 Phone 授权生成工具");
    parser.addHelpOption();
    parser.addVersionOption();

    QCommandLineOption machineIdOption(
        "machine-id",
        "目标机器的机器码（格式：XXXX-XXXX-XXXX-XXXX）",
        "id"
    );
    parser.addOption(machineIdOption);

    QCommandLineOption daysOption(
        "days",
        "授权有效天数（从今天起算）",
        "days"
    );
    parser.addOption(daysOption);

    QCommandLineOption expireOption(
        "expire",
        "授权到期日期（格式：YYYY-MM-DD）",
        "date"
    );
    parser.addOption(expireOption);

    QCommandLineOption tierOption(
        "tier",
        "授权等级（basic 或 pro，默认 basic）",
        "tier",
        "basic"
    );
    parser.addOption(tierOption);

    parser.process(app);

    // 验证参数
    if (!parser.isSet(machineIdOption)) {
        std::cerr << "错误：必须指定 --machine-id" << std::endl;
        parser.showHelp(1);
    }

    if (!parser.isSet(daysOption) && !parser.isSet(expireOption)) {
        std::cerr << "错误：必须指定 --days 或 --expire" << std::endl;
        parser.showHelp(1);
    }

    QString machineId = parser.value(machineIdOption);
    QString tier = parser.value(tierOption);

    // 验证机器码格式
    if (machineId.length() != 19 || machineId.count('-') != 3) {
        std::cerr << "错误：机器码格式不正确（应为 XXXX-XXXX-XXXX-XXXX）" << std::endl;
        return 1;
    }

    // 验证授权等级
    if (tier != "basic" && tier != "pro") {
        std::cerr << "错误：授权等级必须是 basic 或 pro" << std::endl;
        return 1;
    }

    // 计算到期日期
    QDate expireDate;
    if (parser.isSet(expireOption)) {
        expireDate = QDate::fromString(parser.value(expireOption), Qt::ISODate);
        if (!expireDate.isValid()) {
            std::cerr << "错误：到期日期格式不正确（应为 YYYY-MM-DD）" << std::endl;
            return 1;
        }
    } else {
        int days = parser.value(daysOption).toInt();
        if (days <= 0) {
            std::cerr << "错误：有效天数必须是正整数" << std::endl;
            return 1;
        }
        expireDate = QDate::currentDate().addDays(days);
    }

    // 构造授权数据
    QJsonObject payload;
    payload["machineId"] = machineId;
    payload["issueDate"] = QDate::currentDate().toString(Qt::ISODate);
    payload["expireDate"] = expireDate.toString(Qt::ISODate);
    payload["tier"] = tier;

    // 计算签名
    QByteArray jsonData = QJsonDocument(payload).toJson(QJsonDocument::Compact);
    QByteArray signature = QMessageAuthenticationCode::hash(
        jsonData, signingKey(), QCryptographicHash::Sha256
    );
    payload["signature"] = toBase64(signature);

    // 编码为激活码
    QByteArray fullJson = QJsonDocument(payload).toJson(QJsonDocument::Compact);
    QString activationCode = toBase64(fullJson);
    QString formattedCode = formatActivationCode(activationCode);

    // 输出结果
    std::cout << "========================================" << std::endl;
    std::cout << "Voice9 Phone 授权信息" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << "机器码: " << machineId.toStdString() << std::endl;
    std::cout << "授权等级: " << tier.toStdString() << std::endl;
    std::cout << "签发日期: " << QDate::currentDate().toString(Qt::ISODate).toStdString() << std::endl;
    std::cout << "到期日期: " << expireDate.toString(Qt::ISODate).toStdString() << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << "激活码（请复制以下内容给用户）：" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << formattedCode.toStdString() << std::endl;
    std::cout << "========================================" << std::endl;

    return 0;
}
