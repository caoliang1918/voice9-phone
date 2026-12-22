#pragma once

#include <QObject>
#include <QString>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonDocument>
#include <QFile>
#include <QStandardPaths>
#include <QDir>
#include <QList>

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
    Q_PROPERTY(QString sipUsername READ sipUsername WRITE setSipUsername NOTIFY sipUsernameChanged)
    Q_PROPERTY(QString sipDisplayName READ sipDisplayName WRITE setSipDisplayName NOTIFY sipDisplayNameChanged)
    Q_PROPERTY(QString sipPassword READ sipPassword WRITE setSipPassword NOTIFY sipPasswordChanged)
    Q_PROPERTY(QString transport   READ transport   WRITE setTransport   NOTIFY transportChanged)

    // 自动应答
    Q_PROPERTY(bool autoAnswerEnabled READ autoAnswerEnabled WRITE setAutoAnswerEnabled NOTIFY autoAnswerEnabledChanged)
    Q_PROPERTY(int  autoAnswerDelay   READ autoAnswerDelay   WRITE setAutoAnswerDelay   NOTIFY autoAnswerDelayChanged)

    // 通话录音
    Q_PROPERTY(bool recordingEnabled   READ recordingEnabled   WRITE setRecordingEnabled   NOTIFY recordingEnabledChanged)
    Q_PROPERTY(bool recordingStereo    READ recordingStereo    WRITE setRecordingStereo    NOTIFY recordingStereoChanged)
    Q_PROPERTY(int  recordingKeepDays  READ recordingKeepDays  WRITE setRecordingKeepDays  NOTIFY recordingKeepDaysChanged)

    // 音频设备
    Q_PROPERTY(int  audioCaptureDevice READ audioCaptureDevice WRITE setAudioCaptureDevice NOTIFY audioCaptureDeviceChanged)
    Q_PROPERTY(int  audioPlaybackDevice READ audioPlaybackDevice WRITE setAudioPlaybackDevice NOTIFY audioPlaybackDeviceChanged)

    // 铃声
    Q_PROPERTY(QString ringToneFile READ ringToneFile WRITE setRingToneFile NOTIFY ringToneFileChanged)

    // 视频设备
    Q_PROPERTY(int  videoCaptureDevice READ videoCaptureDevice WRITE setVideoCaptureDevice NOTIFY videoCaptureDeviceChanged)

    // 编解码器
    Q_PROPERTY(bool enableG729  READ enableG729  WRITE setEnableG729  NOTIFY enableG729Changed)
    Q_PROPERTY(bool enableH264  READ enableH264  WRITE setEnableH264  NOTIFY enableH264Changed)

    // 网络
    Q_PROPERTY(QString dtmfMethod       READ dtmfMethod       WRITE setDtmfMethod       NOTIFY dtmfMethodChanged)
    Q_PROPERTY(bool    allowIPv6        READ allowIPv6        WRITE setAllowIPv6        NOTIFY allowIPv6Changed)
    Q_PROPERTY(int     downloadBandwidth READ downloadBandwidth WRITE setDownloadBandwidth NOTIFY downloadBandwidthChanged)
    Q_PROPERTY(int     uploadBandwidth   READ uploadBandwidth   WRITE setUploadBandwidth   NOTIFY uploadBandwidthChanged)
    Q_PROPERTY(bool    adaptiveRateControl READ adaptiveRateControl WRITE setAdaptiveRateControl NOTIFY adaptiveRateControlChanged)
    Q_PROPERTY(QString presenceRlsUri   READ presenceRlsUri   WRITE setPresenceRlsUri   NOTIFY presenceRlsUriChanged)
    Q_PROPERTY(int     sipUdpPort       READ sipUdpPort       WRITE setSipUdpPort       NOTIFY sipUdpPortChanged)
    Q_PROPERTY(int     sipTcpPort       READ sipTcpPort       WRITE setSipTcpPort       NOTIFY sipTcpPortChanged)
    Q_PROPERTY(int     audioRtpPort     READ audioRtpPort     WRITE setAudioRtpPort     NOTIFY audioRtpPortChanged)
    Q_PROPERTY(int     videoRtpPort     READ videoRtpPort     WRITE setVideoRtpPort     NOTIFY videoRtpPortChanged)
    
    // 媒体加密
    Q_PROPERTY(QString mediaEncryption      READ mediaEncryption      WRITE setMediaEncryption      NOTIFY mediaEncryptionChanged)
    Q_PROPERTY(bool    encryptionMandatory  READ encryptionMandatory  WRITE setEncryptionMandatory  NOTIFY encryptionMandatoryChanged)

public:
    explicit AppConfig(QObject* parent = nullptr);
    ~AppConfig() override;

    static AppConfig& instance();

    // ─── 多账号（AccountManager 使用；旧的单账号字段仅作兼容迁移）─────────

    /**
     * @brief SIP 账号条目（持久化用）
     */
    struct SipAccountEntry {
        QString server;
        QString username;
        QString password;
        QString transport;
        QString displayName;
        int regPeriod = 300;   // 注册周期（秒），默认 300，不可为空
        // 是否启用注册：false 表示用户在设置里关掉了该账号的注册开关，
        // 启动时不应自动 REGISTER（映射到 pjsua2 regConfig.registerOnAdd）
        bool enabled = true;
    };

    QList<SipAccountEntry> sipAccounts() const;
    QString defaultAccountId() const;

    /**
     * @brief 保存账号列表与默认账号（整体覆写，由 AccountManager 调用）
     */
    void saveSipAccounts(const QList<SipAccountEntry>& accounts,
                          const QString& defaultAccountId);

    // SIP
    QString sipServer() const { return m_sipServer; }
    void setSipServer(const QString& server);

    QString sipUsername() const { return m_sipUsername; }
    void setSipUsername(const QString& username);

    QString sipDisplayName() const { return m_sipDisplayName; }
    void setSipDisplayName(const QString& displayName);

    QString sipPassword() const { return m_sipPassword; }
    void setSipPassword(const QString& password);

    QString transport() const { return m_transport; }
    void setTransport(const QString& transport);

    // 自动应答
    bool autoAnswerEnabled() const { return m_autoAnswerEnabled; }
    void setAutoAnswerEnabled(bool enabled);

    int autoAnswerDelay() const { return m_autoAnswerDelay; }
    void setAutoAnswerDelay(int delay);

    // 通话录音
    bool recordingEnabled() const { return m_recordingEnabled; }
    void setRecordingEnabled(bool enabled);

    bool recordingStereo() const { return m_recordingStereo; }
    void setRecordingStereo(bool stereo);

    // 录音保留天数，0 表示不限制
    int recordingKeepDays() const { return m_recordingKeepDays; }
    void setRecordingKeepDays(int days);

    // 音频
    int audioCaptureDevice() const { return m_audioCaptureDevice; }
    void setAudioCaptureDevice(int device);

    int audioPlaybackDevice() const { return m_audioPlaybackDevice; }
    void setAudioPlaybackDevice(int device);

    // 铃声
    QString ringToneFile() const { return m_ringToneFile; }
    void setRingToneFile(const QString& file);

    // 视频
    int videoCaptureDevice() const { return m_videoCaptureDevice; }
    void setVideoCaptureDevice(int device);
    // 摄像头按设备名持久化（序号会随 iPhone 连续互通相机等设备增减而错位）
    QString videoCaptureDeviceName() const { return m_videoCaptureDeviceName; }
    void setVideoCaptureDeviceName(const QString& name);

    // 编解码器
    bool enableG729() const { return m_enableG729; }
    void setEnableG729(bool enabled);

    bool enableH264() const { return m_enableH264; }
    void setEnableH264(bool enabled);

    // 网络
    QString dtmfMethod() const { return m_dtmfMethod; }
    void setDtmfMethod(const QString& method);

    bool allowIPv6() const { return m_allowIPv6; }
    void setAllowIPv6(bool allow);

    int downloadBandwidth() const { return m_downloadBandwidth; }
    void setDownloadBandwidth(int kbps);

    int uploadBandwidth() const { return m_uploadBandwidth; }
    void setUploadBandwidth(int kbps);

    bool adaptiveRateControl() const { return m_adaptiveRateControl; }
    void setAdaptiveRateControl(bool enable);

    QString presenceRlsUri() const { return m_presenceRlsUri; }
    void setPresenceRlsUri(const QString& uri);

    int sipUdpPort() const { return m_sipUdpPort; }
    void setSipUdpPort(int port);

    int sipTcpPort() const { return m_sipTcpPort; }
    void setSipTcpPort(int port);

    int audioRtpPort() const { return m_audioRtpPort; }
    void setAudioRtpPort(int port);

    int videoRtpPort() const { return m_videoRtpPort; }
    void setVideoRtpPort(int port);

    // 媒体加密
    QString mediaEncryption() const { return m_mediaEncryption; }
    void setMediaEncryption(const QString& encryption);

    bool encryptionMandatory() const { return m_encryptionMandatory; }
    void setEncryptionMandatory(bool mandatory);

    // 持久化
    Q_INVOKABLE void save();
    Q_INVOKABLE void load();

    // 批量保存（避免连续设置多个属性时重复写磁盘）
    Q_INVOKABLE void beginBatchSave();
    Q_INVOKABLE void endBatchSave();

signals:
    void sipServerChanged();
    void sipUsernameChanged();
    void sipDisplayNameChanged();
    void sipPasswordChanged();
    void transportChanged();
    void autoAnswerEnabledChanged();
    void autoAnswerDelayChanged();
    void recordingEnabledChanged();
    void recordingStereoChanged();
    void recordingKeepDaysChanged();
    void audioCaptureDeviceChanged();
    void audioPlaybackDeviceChanged();
    void ringToneFileChanged();
    void videoCaptureDeviceChanged();
    void enableG729Changed();
    void enableH264Changed();
    void dtmfMethodChanged();
    void allowIPv6Changed();
    void downloadBandwidthChanged();
    void uploadBandwidthChanged();
    void adaptiveRateControlChanged();
    void presenceRlsUriChanged();
    void sipUdpPortChanged();
    void sipTcpPortChanged();
    void audioRtpPortChanged();
    void videoRtpPortChanged();
    void mediaEncryptionChanged();
    void encryptionMandatoryChanged();

private:
    QString configFilePath() const;
    void saveIfNotBatching();

    bool m_batchSaving = false;

    // 多账号
    QList<SipAccountEntry> m_sipAccounts;
    QString m_defaultAccountId;

    // SIP（旧单账号字段，仅用于旧配置迁移与兼容读取）
    QString m_sipServer;
    QString m_sipUsername;
    QString m_sipDisplayName;
    QString m_sipPassword;
    QString m_transport = "TCP";

    // 自动应答
    bool m_autoAnswerEnabled = false;
    int m_autoAnswerDelay = 3; // 秒

    bool m_recordingEnabled = true;
    bool m_recordingStereo = false; // 默认单声道（麦克风 + 对方混音）
    int m_recordingKeepDays = 30; // 0 = 不限制

    // 音频
    int m_audioCaptureDevice = 0;
    int m_audioPlaybackDevice = 0;
    QString m_ringToneFile = "ring.wav";  // 默认铃声（resources/sounds/ 下）

    // 视频
    int m_videoCaptureDevice = 0;
    QString m_videoCaptureDeviceName;

    // 编解码器
    bool m_enableG729 = true;
    bool m_enableH264 = true;

    // 网络
    QString m_dtmfMethod = "RFC2833";       // "RFC2833" 或 "SIP_INFO"
    bool    m_allowIPv6 = false;
    int     m_downloadBandwidth = 0;         // kbps, 0=不限制
    int     m_uploadBandwidth = 0;           // kbps, 0=不限制
    bool    m_adaptiveRateControl = true;
    QString m_presenceRlsUri;                // RLS URI
    int     m_sipUdpPort = 0;                // 0=自动
    int     m_sipTcpPort = 0;                // 0=自动
    int     m_audioRtpPort = 0;              // 0=自动
    int     m_videoRtpPort = 0;              // 0=自动
    
    // 媒体加密
    QString m_mediaEncryption = "None";      // "None", "SRTP", "ZRTP", "DTLS"
    bool    m_encryptionMandatory = false;   // 是否强制加密
};
