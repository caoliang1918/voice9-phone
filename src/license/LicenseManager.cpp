#include "LicenseManager.h"
#include "CryptoUtils.h"
#include "utils/Logger.h"
#include "utils/StorageManager.h"
#include "utils/QrCode.h"

#include <QFile>
#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkInterface>
#include <QHostInfo>
#include <QDate>

#ifdef Q_OS_MACOS
#include <sys/types.h>
#include <sys/sysctl.h>
#endif

#ifdef Q_OS_WIN
#include <windows.h>
#include <winbase.h>
#endif

LicenseManager::LicenseManager(QObject* parent)
    : QObject(parent)
{
}

LicenseManager& LicenseManager::instance()
{
    static LicenseManager inst;
    return inst;
}

void LicenseManager::initialize()
{
    // 生成机器码
    m_machineId = generateMachineId();
    LOG_INFO("Machine ID: " + m_machineId);

    // 加载授权信息
    loadLicense();
}

QString LicenseManager::machineId() const
{
    return m_machineId;
}

QStringList LicenseManager::machineIdQrMatrix() const
{
    return QrCode::encode(m_machineId);
}

bool LicenseManager::licensed() const
{
    return m_licensed && !m_expired;
}

bool LicenseManager::expired() const
{
    return m_expired;
}

QString LicenseManager::expireDate() const
{
    return m_expireDate;
}

QString LicenseManager::tier() const
{
    return m_tier;
}

QString LicenseManager::statusText() const
{
    if (!m_licensed) {
        return QStringLiteral("未授权");
    }
    if (m_expired) {
        return QStringLiteral("授权已过期");
    }
    if (m_tier == "pro") {
        return QStringLiteral("专业版 (到期: %1)").arg(m_expireDate);
    }
    return QStringLiteral("基础版 (到期: %1)").arg(m_expireDate);
}

bool LicenseManager::isFeatureEnabled(const QString& feature) const
{
    // 基本通话始终可用
    if (feature == "basic_call") {
        return true;
    }

    // 未授权或过期：仅基本功能
    if (!m_licensed || m_expired) {
        return false;
    }

    // pro 等级开放全部功能
    if (m_tier == "pro") {
        return true;
    }

    // basic 等级：仅基本功能
    if (feature == "recording" || feature == "video" ||
        feature == "multi_account" || feature == "g729" || feature == "h264") {
        return false;
    }

    return true;
}

bool LicenseManager::activate(const QString& code)
{
    QJsonObject payload;
    if (!verifyCode(code, payload)) {
        LOG_ERROR("Invalid activation code");
        return false;
    }

    // 验证机器码
    QString codeMachineId = payload["machineId"].toString();
    if (codeMachineId != m_machineId) {
        LOG_ERROR("Machine ID mismatch: code=" + codeMachineId + ", local=" + m_machineId);
        return false;
    }

    // 保存授权信息
    if (!saveLicense(payload)) {
        LOG_ERROR("Failed to save license");
        return false;
    }

    // 重新加载
    loadLicense();

    LOG_INFO("License activated successfully, tier=" + m_tier + ", expire=" + m_expireDate);
    return true;
}

void LicenseManager::deactivate()
{
    QString path = licenseFilePath();
    if (QFile::exists(path)) {
        QFile::remove(path);
        LOG_INFO("License deactivated");
    }

    m_licensed = false;
    m_expired = false;
    m_expireDate.clear();
    m_tier = "basic";
    m_licenseData = QJsonObject();

    emit licenseChanged();
}

bool LicenseManager::loadLicense()
{
    QString path = licenseFilePath();
    QFile file(path);

    if (!file.exists()) {
        m_licensed = false;
        m_expired = false;
        m_expireDate.clear();
        m_tier = "basic";
        m_licenseData = QJsonObject();
        emit licenseChanged();
        return false;
    }

    if (!file.open(QIODevice::ReadOnly)) {
        LOG_ERROR("Failed to open license file: " + path);
        return false;
    }

    QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    file.close();

    if (!doc.isObject()) {
        LOG_ERROR("Invalid license file format");
        return false;
    }

    m_licenseData = doc.object();

    // 提取授权信息
    m_expireDate = m_licenseData["expireDate"].toString();
    m_tier = m_licenseData["tier"].toString("basic");

    // 检查是否过期
    QDate expDate = QDate::fromString(m_expireDate, Qt::ISODate);
    if (expDate.isValid()) {
        m_expired = QDate::currentDate() >= expDate;
    } else {
        m_expired = true;
    }

    m_licensed = true;
    emit licenseChanged();

    LOG_INFO("License loaded: tier=" + m_tier + ", expire=" + m_expireDate +
             ", expired=" + (m_expired ? "yes" : "no"));
    return true;
}

bool LicenseManager::saveLicense(const QJsonObject& licenseData)
{
    QString path = licenseFilePath();
    QDir dir(QFileInfo(path).absolutePath());
    if (!dir.exists()) {
        dir.mkpath(".");
    }

    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        LOG_ERROR("Failed to open license file for writing: " + path);
        return false;
    }

    QJsonDocument doc(licenseData);
    file.write(doc.toJson(QJsonDocument::Indented));
    file.close();

    return true;
}

bool LicenseManager::verifyCode(const QString& code, QJsonObject& payload) const
{
    // 去除格式字符
    QString rawCode = CryptoUtils::unformatActivationCode(code);
    if (rawCode.isEmpty()) {
        return false;
    }

    // Base64 解码
    QByteArray decoded = CryptoUtils::fromBase64(rawCode);
    if (decoded.isEmpty()) {
        return false;
    }

    // 解析 JSON
    QJsonDocument doc = QJsonDocument::fromJson(decoded);
    if (!doc.isObject()) {
        return false;
    }

    payload = doc.object();

    // 提取签名
    QString signature = payload["signature"].toString();
    if (signature.isEmpty()) {
        return false;
    }

    // 移除签名字段后验证
    QJsonObject dataToVerify = payload;
    dataToVerify.remove("signature");

    // 计算 HMAC
    QByteArray jsonData = QJsonDocument(dataToVerify).toJson(QJsonDocument::Compact);
    QByteArray expectedSig = CryptoUtils::hmacSha256(jsonData, signingKey());
    QString expectedSigStr = CryptoUtils::toBase64(expectedSig);

    // 比较签名
    return signature == expectedSigStr;
}

QString LicenseManager::generateMachineId() const
{
    // 采集硬件信息
    QString mac;
    QList<QNetworkInterface> interfaces = QNetworkInterface::allInterfaces();
    for (const QNetworkInterface& iface : interfaces) {
        if (iface.flags().testFlag(QNetworkInterface::IsUp) &&
            !iface.flags().testFlag(QNetworkInterface::IsLoopBack)) {
            QString hwAddr = iface.hardwareAddress();
            if (!hwAddr.isEmpty() && hwAddr != "00:00:00:00:00:00") {
                mac = hwAddr;
                break;
            }
        }
    }
    if (mac.isEmpty()) {
        mac = "unknown";
    }

    QString hostname = QHostInfo::localHostName();
    if (hostname.isEmpty()) {
        hostname = "unknown";
    }

    QString diskSerial = "unknown";

#ifdef Q_OS_MACOS
    // macOS: 获取 IOPlatformSerialNumber
    char buffer[256];
    size_t bufferLen = sizeof(buffer);
    if (sysctlbyname("io.platform.serial-number", buffer, &bufferLen, nullptr, 0) == 0) {
        diskSerial = QString::fromUtf8(buffer, static_cast<int>(bufferLen));
    }
#elif defined(Q_OS_WIN)
    // Windows: 获取卷序列号
    DWORD serial = 0;
    if (GetVolumeInformationW(L"C:\\", nullptr, 0, &serial, nullptr, nullptr, nullptr, 0)) {
        diskSerial = QString::number(serial, 16).toUpper();
    }
#endif

    // 组合并计算 SHA-256
    QString combined = mac + "|" + hostname + "|" + diskSerial;
    QByteArray hash = CryptoUtils::sha256(combined.toUtf8());

    // 取前 16 位十六进制
    QString machineId = hash.toHex().left(16).toUpper();

    // 格式化为 XXXX-XXXX-XXXX-XXXX
    return machineId.mid(0, 4) + "-" + machineId.mid(4, 4) + "-" +
           machineId.mid(8, 4) + "-" + machineId.mid(12, 4);
}

QString LicenseManager::licenseFilePath() const
{
    return StorageManager::baseDir() + "/license/license.json";
}

QByteArray LicenseManager::signingKey()
{
    // 内置签名密钥（与 license_tool 共享）
    // 生产环境应使用更复杂的密钥
    return QByteArrayLiteral("Voice9_Phone_License_Key_2026_Secret!");
}
