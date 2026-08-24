#include "AppConfig.h"
#include "utils/Logger.h"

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
        save();
    }
}

void AppConfig::setSipUsername(const QString& username)
{
    if (m_sipUsername != username) {
        m_sipUsername = username;
        emit sipUsernameChanged();
        save();
    }
}

void AppConfig::setSipPassword(const QString& password)
{
    if (m_sipPassword != password) {
        m_sipPassword = password;
        emit sipPasswordChanged();
        save();
    }
}

void AppConfig::setTransport(const QString& transport)
{
    if (m_transport != transport) {
        m_transport = transport;
        emit transportChanged();
        save();
    }
}

// ─── 自动应答 ────────────────────────────────────────────────────────────────

void AppConfig::setSipDisplayName(const QString& displayName)
{
    if (m_sipDisplayName != displayName) {
        m_sipDisplayName = displayName;
        emit sipDisplayNameChanged();
        save();
    }
}

void AppConfig::setAutoAnswerEnabled(bool enabled)
{
    if (m_autoAnswerEnabled != enabled) {
        m_autoAnswerEnabled = enabled;
        emit autoAnswerEnabledChanged();
        save();
    }
}

void AppConfig::setAutoAnswerDelay(int delay)
{
    if (m_autoAnswerDelay != delay) {
        m_autoAnswerDelay = delay;
        emit autoAnswerDelayChanged();
        save();
    }
}

// ─── 音频 ────────────────────────────────────────────────────────────────────

void AppConfig::setAudioCaptureDevice(int device)
{
    if (m_audioCaptureDevice != device) {
        m_audioCaptureDevice = device;
        emit audioCaptureDeviceChanged();
        save();
    }
}

void AppConfig::setAudioPlaybackDevice(int device)
{
    if (m_audioPlaybackDevice != device) {
        m_audioPlaybackDevice = device;
        emit audioPlaybackDeviceChanged();
        save();
    }
}

// ─── 视频 ────────────────────────────────────────────────────────────────────

void AppConfig::setVideoCaptureDevice(int device)
{
    if (m_videoCaptureDevice != device) {
        m_videoCaptureDevice = device;
        emit videoCaptureDeviceChanged();
        save();
    }
}

// ─── 编解码器 ────────────────────────────────────────────────────────────────

void AppConfig::setEnableG729(bool enabled)
{
    if (m_enableG729 != enabled) {
        m_enableG729 = enabled;
        emit enableG729Changed();
        save();
    }
}

void AppConfig::setEnableH264(bool enabled)
{
    if (m_enableH264 != enabled) {
        m_enableH264 = enabled;
        emit enableH264Changed();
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

    obj["autoAnswerEnabled"] = m_autoAnswerEnabled;
    obj["autoAnswerDelay"]   = m_autoAnswerDelay;

    obj["audioCaptureDevice"]  = m_audioCaptureDevice;
    obj["audioPlaybackDevice"] = m_audioPlaybackDevice;
    obj["videoCaptureDevice"]  = m_videoCaptureDevice;

    obj["enableG729"] = m_enableG729;
    obj["enableH264"] = m_enableH264;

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

    m_autoAnswerEnabled = obj["autoAnswerEnabled"].toBool(false);
    m_autoAnswerDelay   = obj["autoAnswerDelay"].toInt(3);

    m_audioCaptureDevice  = obj["audioCaptureDevice"].toInt(0);
    m_audioPlaybackDevice = obj["audioPlaybackDevice"].toInt(0);
    m_videoCaptureDevice  = obj["videoCaptureDevice"].toInt(0);

    m_enableG729 = obj["enableG729"].toBool(true);
    m_enableH264 = obj["enableH264"].toBool(true);

    LOG_INFO("Configuration loaded from " + path);

    // 通知所有属性变更
    emit sipServerChanged();
    emit sipUsernameChanged();
    emit sipDisplayNameChanged();
    emit sipPasswordChanged();
    emit transportChanged();
    emit autoAnswerEnabledChanged();
    emit autoAnswerDelayChanged();
    emit audioCaptureDeviceChanged();
    emit audioPlaybackDeviceChanged();
    emit videoCaptureDeviceChanged();
    emit enableG729Changed();
    emit enableH264Changed();
}

QString AppConfig::configFilePath() const
{
    QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    return dataDir + "/config/settings.json";
}
