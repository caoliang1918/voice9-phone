#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QList>

/**
 * @brief 音频设备管理
 *
 * 枚举和管理系统音频输入/输出设备。
 * 提供设备切换和静音控制。
 */
class AudioDeviceManager : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QStringList captureDevices  READ captureDevices  NOTIFY devicesChanged)
    Q_PROPERTY(QStringList playbackDevices READ playbackDevices NOTIFY devicesChanged)
    Q_PROPERTY(int currentCaptureDevice    READ currentCaptureDevice    NOTIFY currentDeviceChanged)
    Q_PROPERTY(int currentPlaybackDevice   READ currentPlaybackDevice   NOTIFY currentDeviceChanged)

public:
    explicit AudioDeviceManager(QObject* parent = nullptr);
    ~AudioDeviceManager() override;

    static AudioDeviceManager& instance();

    /**
     * @brief 初始化音频设备，枚举可用设备
     */
    void initialize();

    /**
     * @brief 刷新设备列表
     */
    void refreshDevices();

    /**
     * @brief 获取可用的音频采集设备列表
     */
    QStringList captureDevices() const { return m_captureDevices; }

    /**
     * @brief 获取可用的音频播放设备列表
     */
    QStringList playbackDevices() const { return m_playbackDevices; }

    int currentCaptureDevice() const { return m_currentCaptureDevice; }
    int currentPlaybackDevice() const { return m_currentPlaybackDevice; }

    /**
     * @brief 设置当前使用的音频采集设备
     */
    Q_INVOKABLE void setCaptureDevice(int index);

    /**
     * @brief 设置当前使用的音频播放设备
     */
    Q_INVOKABLE void setPlaybackDevice(int index);

    /**
     * @brief 设置扬声器静音
     */
    Q_INVOKABLE void setSpeakerMute(bool mute);

    /**
     * @brief 设置麦克风静音
     */
    Q_INVOKABLE void setMicrophoneMute(bool mute);

    bool isSpeakerMuted() const { return m_speakerMuted; }
    bool isMicrophoneMuted() const { return m_microphoneMuted; }

signals:
    void devicesChanged();
    void currentDeviceChanged();

private:
    QStringList m_captureDevices;
    QStringList m_playbackDevices;
    int m_currentCaptureDevice = 0;
    int m_currentPlaybackDevice = 0;
    bool m_speakerMuted = false;
    bool m_microphoneMuted = false;
};
