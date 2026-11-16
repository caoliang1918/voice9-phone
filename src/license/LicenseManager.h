#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QJsonObject>
#include <QDate>

/**
 * @brief 授权管理器
 *
 * 管理软件的授权状态，包括：
 * - 生成和验证机器码（硬件指纹）
 * - 加载/保存授权信息（license.json）
 * - 验证激活码签名
 * - 检查功能可用性（根据授权等级和有效期）
 *
 * 授权状态：
 * - 未授权：无 license.json，仅基本功能
 * - 已授权且有效：按 tier 开放功能
 * - 已过期：降级为 basic 功能，界面提示
 */
class LicenseManager : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QString machineId     READ machineId     CONSTANT)
    Q_PROPERTY(bool   licensed       READ licensed      NOTIFY licenseChanged)
    Q_PROPERTY(bool   expired        READ expired       NOTIFY licenseChanged)
    Q_PROPERTY(QString expireDate    READ expireDate    NOTIFY licenseChanged)
    Q_PROPERTY(QString tier          READ tier          NOTIFY licenseChanged)
    Q_PROPERTY(QString statusText    READ statusText    NOTIFY licenseChanged)

public:
    static LicenseManager& instance();

    /**
     * @brief 本机硬件指纹（16 位十六进制，格式 XXXX-XXXX-XXXX-XXXX）
     */
    QString machineId() const;

    /**
     * @brief 机器码的二维码点阵（供界面渲染为可扫描的二维码）
     *
     * @return 每行一个字符串，'1' 为深色模块、'0' 为浅色模块，列表长度即边长；
     *         编码失败时返回空列表。
     */
    Q_INVOKABLE QStringList machineIdQrMatrix() const;

    /**
     * @brief 是否有有效授权（存在 license.json 且未过期）
     */
    bool licensed() const;

    /**
     * @brief 授权是否已过期
     */
    bool expired() const;

    /**
     * @brief 到期日期字符串（YYYY-MM-DD）
     */
    QString expireDate() const;

    /**
     * @brief 授权等级（"basic" / "pro"）
     */
    QString tier() const;

    /**
     * @brief 人类可读状态文本
     */
    QString statusText() const;

    /**
     * @brief 检查指定功能是否可用
     *
     * 支持的功能：
     * - "recording": 通话录音（pro）
     * - "video": 视频通话（pro）
     * - "multi_account": 多 SIP 账号（pro）
     * - "g729": G729 编解码器（pro）
     * - "h264": H264 编解码器（pro）
     * - "basic_call": 基本通话（始终可用）
     */
    Q_INVOKABLE bool isFeatureEnabled(const QString& feature) const;

    /**
     * @brief 使用激活码激活授权
     * @param code 激活码（可带格式，会自动去除）
     * @return 激活成功返回 true
     */
    Q_INVOKABLE bool activate(const QString& code);

    /**
     * @brief 反激活（删除 license.json）
     */
    Q_INVOKABLE void deactivate();

    /**
     * @brief 初始化（启动时调用，加载 license.json）
     */
    void initialize();

signals:
    void licenseChanged();

private:
    explicit LicenseManager(QObject* parent = nullptr);

    /**
     * @brief 从 license.json 加载授权信息
     */
    bool loadLicense();

    /**
     * @brief 保存授权信息到 license.json
     */
    bool saveLicense(const QJsonObject& licenseData);

    /**
     * @brief 验证激活码签名并提取 payload
     */
    bool verifyCode(const QString& code, QJsonObject& payload) const;

    /**
     * @brief 生成机器码（基于硬件指纹）
     */
    QString generateMachineId() const;

    /**
     * @brief license.json 文件路径
     */
    QString licenseFilePath() const;

    /**
     * @brief 内置签名密钥（与 license_tool 共享）
     */
    static QByteArray signingKey();

    // 缓存的授权状态
    QString m_machineId;
    bool m_licensed = false;
    bool m_expired = false;
    QString m_expireDate;
    QString m_tier = "basic";
    QJsonObject m_licenseData;
};
