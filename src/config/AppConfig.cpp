#include "AppConfig.h"
#include "utils/Logger.h"
#include "utils/StorageManager.h"
#include "license/LicenseManager.h"

AppConfig::AppConfig(QObject* parent)
    : QObject(parent)
{
}

AppConfig::~AppConfig()
{
    save();
}

AppConfig& AppConfig::instance()
{
    static AppConfig inst;
    return inst;
}

// ─── SIP ─────────────────────────────────────────────────────────────────────

void AppConfig::setSipServer(const QString& server)
{
    if (m_sipServer != server) {
        m_sipServer = server;
        emit sipServerChanged();
        saveIfNotBatching();
    }
}

void AppConfig::setSipUsername(const QString& username)
{
    if (m_sipUsername != username) {
        m_sipUsername = username;
        emit sipUsernameChanged();
        saveIfNotBatching();
    }
}

void AppConfig::setSipPassword(const QString& password)
{
    if (m_sipPassword != password) {
        m_sipPassword = password;
        emit sipPasswordChanged();
        saveIfNotBatching();
    }
}

void AppConfig::setTransport(const QString& transport)
{
    if (m_transport != transport) {
        m_transport = transport;
        emit transportChanged();
        saveIfNotBatching();
    }
}

// ─── 自动应答 ────────────────────────────────────────────────────────────────

void AppConfig::setSipDisplayName(const QString& displayName)
{
    if (m_sipDisplayName != displayName) {
        m_sipDisplayName = displayName;
        emit sipDisplayNameChanged();
        saveIfNotBatching();
    }
}

void AppConfig::setAutoAnswerEnabled(bool enabled)
{
    if (m_autoAnswerEnabled != enabled) {
        m_autoAnswerEnabled = enabled;
        emit autoAnswerEnabledChanged();
        saveIfNotBatching();
    }
}

void AppConfig::setAutoAnswerDelay(int delay)
{
    if (m_autoAnswerDelay != delay) {
        m_autoAnswerDelay = delay;
        emit autoAnswerDelayChanged();
        saveIfNotBatching();
    }
}

// ─── 通话录音 ────────────────────────────────────────────────────────────────

void AppConfig::setRecordingEnabled(bool enabled)
{
    // 授权检查：basic 等级不允许启用录音
    if (enabled && !LicenseManager::instance().isFeatureEnabled("recording")) {
        LOG_WARNING("Call recording requires pro license");
        return;
    }

    if (m_recordingEnabled != enabled) {
        m_recordingEnabled = enabled;
        emit recordingEnabledChanged();
        saveIfNotBatching();
    }
}

void AppConfig::setRecordingStereo(bool stereo)
{
    if (m_recordingStereo != stereo) {
        m_recordingStereo = stereo;
        emit recordingStereoChanged();
        saveIfNotBatching();
    }
}

void AppConfig::setRecordingKeepDays(int days)
{
    // 负数没有意义，统一归零（0 = 不限制，与 StorageManager::cleanupRecordings 语义一致）
    const int clamped = qMax(0, days);
    if (m_recordingKeepDays != clamped) {
        m_recordingKeepDays = clamped;
        emit recordingKeepDaysChanged();
        saveIfNotBatching();
    }
}

// ─── 音频 ────────────────────────────────────────────────────────────────────

void AppConfig::setAudioCaptureDevice(int device)
{
    if (m_audioCaptureDevice != device) {
        m_audioCaptureDevice = device;
        emit audioCaptureDeviceChanged();
        saveIfNotBatching();
    }
}

void AppConfig::setAudioPlaybackDevice(int device)
{
    if (m_audioPlaybackDevice != device) {
        m_audioPlaybackDevice = device;
        emit audioPlaybackDeviceChanged();
        saveIfNotBatching();
    }
}

void AppConfig::setRingToneFile(const QString& file)
{
    if (m_ringToneFile != file) {
        m_ringToneFile = file;
        emit ringToneFileChanged();
        saveIfNotBatching();
    }
}

// ─── 视频 ────────────────────────────────────────────────────────────────────

void AppConfig::setVideoCaptureDevice(int device)
{
    if (m_videoCaptureDevice != device) {
        m_videoCaptureDevice = device;
        emit videoCaptureDeviceChanged();
        saveIfNotBatching();
    }
}

// ─── 编解码器 ────────────────────────────────────────────────────────────────

void AppConfig::setEnableG729(bool enabled)
{
    // 授权检查：basic 等级不允许启用 G729
    if (enabled && !LicenseManager::instance().isFeatureEnabled("g729")) {
        LOG_WARNING("G729 codec requires pro license");
        return;
    }

    if (m_enableG729 != enabled) {
        m_enableG729 = enabled;
        emit enableG729Changed();
        saveIfNotBatching();
    }
}

void AppConfig::setEnableH264(bool enabled)
{
    // 授权检查：basic 等级不允许启用 H264
    if (enabled && !LicenseManager::instance().isFeatureEnabled("h264")) {
        LOG_WARNING("H264 codec requires pro license");
        return;
    }

    if (m_enableH264 != enabled) {
        m_enableH264 = enabled;
        emit enableH264Changed();
        saveIfNotBatching();
    }
}

// ─── 网络 ────────────────────────────────────────────────────────────────────

void AppConfig::setDtmfMethod(const QString& method)
{
    if (m_dtmfMethod != method) {
        m_dtmfMethod = method;
        emit dtmfMethodChanged();
        saveIfNotBatching();
    }
}

void AppConfig::setAllowIPv6(bool allow)
{
    if (m_allowIPv6 != allow) {
        m_allowIPv6 = allow;
        emit allowIPv6Changed();
        saveIfNotBatching();
    }
}

void AppConfig::setDownloadBandwidth(int kbps)
{
    if (m_downloadBandwidth != kbps) {
        m_downloadBandwidth = kbps;
        emit downloadBandwidthChanged();
        saveIfNotBatching();
    }
}

void AppConfig::setUploadBandwidth(int kbps)
{
    if (m_uploadBandwidth != kbps) {
        m_uploadBandwidth = kbps;
        emit uploadBandwidthChanged();
        saveIfNotBatching();
    }
}

void AppConfig::setAdaptiveRateControl(bool enable)
{
    if (m_adaptiveRateControl != enable) {
        m_adaptiveRateControl = enable;
        emit adaptiveRateControlChanged();
        saveIfNotBatching();
    }
}

void AppConfig::setPresenceRlsUri(const QString& uri)
{
    if (m_presenceRlsUri != uri) {
        m_presenceRlsUri = uri;
        emit presenceRlsUriChanged();
        saveIfNotBatching();
    }
}

void AppConfig::setSipUdpPort(int port)
{
    if (m_sipUdpPort != port) {
        m_sipUdpPort = port;
        emit sipUdpPortChanged();
        saveIfNotBatching();
    }
}

void AppConfig::setSipTcpPort(int port)
{
    if (m_sipTcpPort != port) {
        m_sipTcpPort = port;
        emit sipTcpPortChanged();
        saveIfNotBatching();
    }
}

void AppConfig::setAudioRtpPort(int port)
{
    if (m_audioRtpPort != port) {
        m_audioRtpPort = port;
        emit audioRtpPortChanged();
        saveIfNotBatching();
    }
}

void AppConfig::setVideoRtpPort(int port)
{
    if (m_videoRtpPort != port) {
        m_videoRtpPort = port;
        emit videoRtpPortChanged();
        saveIfNotBatching();
    }
}

void AppConfig::setMediaEncryption(const QString& encryption)
{
    if (m_mediaEncryption != encryption) {
        m_mediaEncryption = encryption;
        emit mediaEncryptionChanged();
        saveIfNotBatching();
    }
}

void AppConfig::setEncryptionMandatory(bool mandatory)
{
    if (m_encryptionMandatory != mandatory) {
        m_encryptionMandatory = mandatory;
        emit encryptionMandatoryChanged();
        saveIfNotBatching();
    }
}

// ─── 多账号存取 ──────────────────────────────────────────────────────────────

QList<AppConfig::SipAccountEntry> AppConfig::sipAccounts() const
{
    return m_sipAccounts;
}

QString AppConfig::defaultAccountId() const
{
    return m_defaultAccountId;
}

void AppConfig::saveSipAccounts(const QList<SipAccountEntry>& accounts,
                                 const QString& defaultAccountId)
{
    m_sipAccounts = accounts;
    m_defaultAccountId = defaultAccountId;
    save();
}

// ─── 批量保存 ─────────────────────────────────────────────────────────────────

void AppConfig::beginBatchSave()
{
    m_batchSaving = true;
}

void AppConfig::endBatchSave()
{
    m_batchSaving = false;
    save();
}

void AppConfig::saveIfNotBatching()
{
    if (!m_batchSaving) {
        save();
    }
}

// ─── 持久化 ──────────────────────────────────────────────────────────────────

void AppConfig::save()
{
    QJsonObject obj;
    obj["sipServer"]   = m_sipServer;
    obj["sipUsername"] = m_sipUsername;
    obj["sipDisplayName"] = m_sipDisplayName;
    obj["sipPassword"] = m_sipPassword;
    obj["transport"]   = m_transport;

    // 多账号列表
    QJsonArray accArray;
    for (const auto& a : m_sipAccounts) {
        QJsonObject acc;
        acc["server"] = a.server;
        acc["username"] = a.username;
        acc["password"] = a.password;
        acc["transport"] = a.transport;
        acc["displayName"] = a.displayName;
        acc["regPeriod"] = a.regPeriod;
        acc["enabled"] = a.enabled;
        accArray.append(acc);
    }
    obj["sipAccounts"] = accArray;
    obj["defaultAccountId"] = m_defaultAccountId;

    obj["autoAnswerEnabled"] = m_autoAnswerEnabled;
    obj["autoAnswerDelay"]   = m_autoAnswerDelay;

    obj["recordingEnabled"]  = m_recordingEnabled;
    obj["recordingStereo"]   = m_recordingStereo;
    obj["recordingKeepDays"] = m_recordingKeepDays;

    obj["audioCaptureDevice"]  = m_audioCaptureDevice;
    obj["audioPlaybackDevice"] = m_audioPlaybackDevice;
    obj["ringToneFile"]        = m_ringToneFile;
    obj["videoCaptureDevice"]  = m_videoCaptureDevice;

    obj["enableG729"] = m_enableG729;
    obj["enableH264"] = m_enableH264;

    // 网络
    obj["dtmfMethod"] = m_dtmfMethod;
    obj["allowIPv6"] = m_allowIPv6;
    obj["downloadBandwidth"] = m_downloadBandwidth;
    obj["uploadBandwidth"] = m_uploadBandwidth;
    obj["adaptiveRateControl"] = m_adaptiveRateControl;
    obj["presenceRlsUri"] = m_presenceRlsUri;
    obj["sipUdpPort"] = m_sipUdpPort;
    obj["sipTcpPort"] = m_sipTcpPort;
    obj["audioRtpPort"] = m_audioRtpPort;
    obj["videoRtpPort"] = m_videoRtpPort;

    // 媒体加密
    obj["mediaEncryption"] = m_mediaEncryption;
    obj["encryptionMandatory"] = m_encryptionMandatory;

    QJsonDocument doc(obj);
    QString path = configFilePath();

    // 确保目录存在
    QFileInfo fi(path);
    QDir dir = fi.absoluteDir();
    if (!dir.exists()) {
        dir.mkpath(".");
    }

    QFile file(path);
    if (file.open(QIODevice::WriteOnly)) {
        file.write(doc.toJson(QJsonDocument::Indented));
        file.close();
        LOG_INFO("Configuration saved to " + path);
    } else {
        LOG_ERROR("Failed to save configuration to " + path);
    }
}

void AppConfig::load()
{
    QString path = configFilePath();
    QFile file(path);

    if (!file.exists()) {
        LOG_INFO("No configuration file found, using defaults");
        return;
    }

    if (!file.open(QIODevice::ReadOnly)) {
        LOG_ERROR("Failed to open configuration file: " + path);
        return;
    }

    QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    file.close();

    if (!doc.isObject()) {
        LOG_ERROR("Invalid configuration file format");
        return;
    }

    QJsonObject obj = doc.object();

    m_sipServer   = obj["sipServer"].toString();
    // 兼容旧配置：如果存在 sipPort 且 sipServer 不含端口，则合并
    if (obj.contains("sipPort") && !m_sipServer.contains(':')) {
        int port = obj["sipPort"].toInt(5060);
        if (!m_sipServer.isEmpty() && port != 5060) {
            m_sipServer = m_sipServer + ":" + QString::number(port);
        }
    }
    m_sipUsername = obj["sipUsername"].toString();
    m_sipDisplayName = obj["sipDisplayName"].toString();
    m_sipPassword = obj["sipPassword"].toString();
    m_transport   = obj["transport"].toString("TCP");

    // 多账号列表；无 accounts 数组时把旧单账号字段迁移为首个账号
    m_sipAccounts.clear();
    const QJsonArray accArray = obj["sipAccounts"].toArray();
    for (const auto& v : accArray) {
        QJsonObject acc = v.toObject();
        SipAccountEntry e;
        e.server = acc["server"].toString();
        e.username = acc["username"].toString();
        e.password = acc["password"].toString();
        e.transport = acc["transport"].toString("TCP");
        e.displayName = acc["displayName"].toString();
        // 注册周期：缺失/非法（<=0）回退默认 300 秒
        e.regPeriod = acc["regPeriod"].toInt(300);
        if (e.regPeriod <= 0) {
            e.regPeriod = 300;
        }
        // 注册启用标志：缺失时默认 true，保持与旧配置行为兼容
        e.enabled = acc["enabled"].toBool(true);
        if (!e.server.isEmpty() && !e.username.isEmpty()) {
            m_sipAccounts.append(e);
        }
    }
    m_defaultAccountId = obj["defaultAccountId"].toString();
    if (m_sipAccounts.isEmpty() && !m_sipServer.isEmpty() && !m_sipUsername.isEmpty()) {
        SipAccountEntry e;
        e.server = m_sipServer;
        e.username = m_sipUsername;
        e.password = m_sipPassword;
        e.transport = m_transport;
        e.displayName = m_sipDisplayName;
        m_sipAccounts.append(e);
        m_defaultAccountId = e.username + "@" + e.server;
        LOG_INFO("Migrated legacy single account to multi-account list");
    }

    m_autoAnswerEnabled = obj["autoAnswerEnabled"].toBool(false);
    m_autoAnswerDelay   = obj["autoAnswerDelay"].toInt(3);

    m_recordingEnabled  = obj["recordingEnabled"].toBool(true);
    m_recordingStereo   = obj["recordingStereo"].toBool(false);
    m_recordingKeepDays = qMax(0, obj["recordingKeepDays"].toInt(30));

    m_audioCaptureDevice  = obj["audioCaptureDevice"].toInt(0);
    m_audioPlaybackDevice = obj["audioPlaybackDevice"].toInt(0);

    // 默认铃声：使用存储目录中的文件
    QString defaultRingTone = StorageManager::soundsDir() + "/ring.wav";
    QString savedRingTone = obj["ringToneFile"].toString("");
    // 旧版本默认值为 "ring.wav"，迁移为新路径
    if (savedRingTone.isEmpty() || savedRingTone == "ring.wav") {
        m_ringToneFile = defaultRingTone;
    } else {
        m_ringToneFile = savedRingTone;
    }

    m_videoCaptureDevice  = obj["videoCaptureDevice"].toInt(0);

    m_enableG729 = obj["enableG729"].toBool(true);
    m_enableH264 = obj["enableH264"].toBool(true);

    m_dtmfMethod = obj["dtmfMethod"].toString("RFC2833");
    m_allowIPv6 = obj["allowIPv6"].toBool(false);
    m_downloadBandwidth = obj["downloadBandwidth"].toInt(0);
    m_uploadBandwidth = obj["uploadBandwidth"].toInt(0);
    m_adaptiveRateControl = obj["adaptiveRateControl"].toBool(true);
    m_presenceRlsUri = obj["presenceRlsUri"].toString();
    m_sipUdpPort = obj["sipUdpPort"].toInt(0);
    m_sipTcpPort = obj["sipTcpPort"].toInt(0);
    m_audioRtpPort = obj["audioRtpPort"].toInt(0);
    m_videoRtpPort = obj["videoRtpPort"].toInt(0);

    // 媒体加密
    m_mediaEncryption = obj["mediaEncryption"].toString("None");
    m_encryptionMandatory = obj["encryptionMandatory"].toBool(false);

    LOG_INFO("Configuration loaded from " + path);

    // 通知所有属性变更
    emit sipServerChanged();
    emit sipUsernameChanged();
    emit sipDisplayNameChanged();
    emit sipPasswordChanged();
    emit transportChanged();
    emit autoAnswerEnabledChanged();
    emit autoAnswerDelayChanged();
    emit recordingEnabledChanged();
    emit recordingStereoChanged();
    emit recordingKeepDaysChanged();
    emit audioCaptureDeviceChanged();
    emit audioPlaybackDeviceChanged();
    emit ringToneFileChanged();
    emit videoCaptureDeviceChanged();
    emit enableG729Changed();
    emit enableH264Changed();
    emit dtmfMethodChanged();
    emit allowIPv6Changed();
    emit downloadBandwidthChanged();
    emit uploadBandwidthChanged();
    emit adaptiveRateControlChanged();
    emit presenceRlsUriChanged();
    emit sipUdpPortChanged();
    emit sipTcpPortChanged();
    emit audioRtpPortChanged();
    emit videoRtpPortChanged();
    emit mediaEncryptionChanged();
    emit encryptionMandatoryChanged();
}

QString AppConfig::configFilePath() const
{
    QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    return dataDir + "/config/settings.json";
}
