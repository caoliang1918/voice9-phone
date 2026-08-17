#pragma once

#include <QObject>
#include <QString>
#include <QJsonObject>
#include <QJsonDocument>
#include <QFile>
#include <QStandardPaths>
#include <QDir>

/**
 * @brief 应用配置管理
 *
 * 管理 SIP 账户信息、音频/视频设备配置、自动应答设置等。
 * 配置以 JSON 格式持久化到本地文件。
 */
class AppConfig : public QObject
{
    Q_OBJECT

    // SIP 账户属性
    Q_PROPERTY(QString sipServer   READ sipServer   WRITE setSipServer   NOTIFY sipServerChanged)
    Q_PROPERTY(int     sipPort     READ sipPort     WRITE setSipPort     NOTIFY sipPortChanged)
    Q_PROPERTY(QString sipUsername READ sipUsername WRITE setSipUsername NOTIFY sipUsernameChanged)
    Q_PROPERTY(QString sipPassword READ sipPassword WRITE setSipPassword NOTIFY sipPasswordChanged)
    Q_PROPERTY(QString sipDomain   READ sipDomain   WRITE setSipDomain   NOTIFY sipDomainChanged)
    Q_PROPERTY(QString transport   READ transport   WRITE setTransport   NOTIFY transportChanged)

    // 自动应答
    Q_PROPERTY(bool autoAnswerEnabled READ autoAnswerEnabled WRITE setAutoAnswerEnabled NOTIFY autoAnswerEnabledChanged)
    Q_PROPERTY(int  autoAnswerDelay   READ autoAnswerDelay   WRITE setAutoAnswerDelay   NOTIFY autoAnswerDelayChanged)

    // 音频设备
    Q_PROPERTY(int  audioCaptureDevice READ audioCaptureDevice WRITE setAudioCaptureDevice NOTIFY audioCaptureDeviceChanged)
    Q_PROPERTY(int  audioPlaybackDevice READ audioPlaybackDevice WRITE setAudioPlaybackDevice NOTIFY audioPlaybackDeviceChanged)

    // 视频设备
    Q_PROPERTY(int  videoCaptureDevice READ videoCaptureDevice WRITE setVideoCaptureDevice NOTIFY videoCaptureDeviceChanged)

    // 编解码器
    Q_PROPERTY(bool enableG729  READ enableG729  WRITE setEnableG729  NOTIFY enableG729Changed)
    Q_PROPERTY(bool enableH264  READ enableH264  WRITE setEnableH264  NOTIFY enableH264Changed)

public:
    explicit AppConfig(QObject* parent = nullptr);
    ~AppConfig() override;

    static AppConfig& instance();

    // SIP
    QString sipServer() const { return m_sipServer; }
    void setSipServer(const QString& server);

    int sipPort() const { return m_sipPort; }
    void setSipPort(int port);

    QString sipUsername() const { return m_sipUsername; }
    void setSipUsername(const QString& username);

    QString sipPassword() const { return m_sipPassword; }
    void setSipPassword(const QString& password);

    QString sipDomain() const { return m_sipDomain; }
    void setSipDomain(const QString& domain);

    QString transport() const { return m_transport; }
    void setTransport(const QString& transport);

    // 自动应答
    bool autoAnswerEnabled() const { return m_autoAnswerEnabled; }
    void setAutoAnswerEnabled(bool enabled);

    int autoAnswerDelay() const { return m_autoAnswerDelay; }
    void setAutoAnswerDelay(int delay);

    // 音频
    int audioCaptureDevice() const { return m_audioCaptureDevice; }
    void setAudioCaptureDevice(int device);

    int audioPlaybackDevice() const { return m_audioPlaybackDevice; }
    void setAudioPlaybackDevice(int device);

    // 视频
    int videoCaptureDevice() const { return m_videoCaptureDevice; }
    void setVideoCaptureDevice(int device);

    // 编解码器
    bool enableG729() const { return m_enableG729; }
    void setEnableG729(bool enabled);

    bool enableH264() const { return m_enableH264; }
    void setEnableH264(bool enabled);

    // 持久化
    Q_INVOKABLE void save();
    Q_INVOKABLE void load();

signals:
    void sipServerChanged();
    void sipPortChanged();
    void sipUsernameChanged();
    void sipPasswordChanged();
    void sipDomainChanged();
    void transportChanged();
    void autoAnswerEnabledChanged();
    void autoAnswerDelayChanged();
    void audioCaptureDeviceChanged();
    void audioPlaybackDeviceChanged();
    void videoCaptureDeviceChanged();
    void enableG729Changed();
    void enableH264Changed();

private:
    QString configFilePath() const;

    // SIP
    QString m_sipServer;
    int m_sipPort = 5060;
    QString m_sipUsername;
    QString m_sipPassword;
    QString m_sipDomain;
    QString m_transport = "UDP";

    // 自动应答
    bool m_autoAnswerEnabled = false;
    int m_autoAnswerDelay = 3; // 秒

    // 音频
    int m_audioCaptureDevice = 0;
    int m_audioPlaybackDevice = 0;

    // 视频
    int m_videoCaptureDevice = 0;

    // 编解码器
    bool m_enableG729 = true;
    bool m_enableH264 = true;
};
