#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QList>
#include <QTimer>

/**
 * @brief 音频设备管理
 *
 * 枚举和管理系统音频输入/输出设备。
 * 提供设备切换、静音控制和麦克风电平监测。
 */
class AudioDeviceManager : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QStringList captureDevices  READ captureDevices  NOTIFY devicesChanged)
    Q_PROPERTY(QStringList playbackDevices READ playbackDevices NOTIFY devicesChanged)
    Q_PROPERTY(int currentCaptureDevice    READ currentCaptureDevice    NOTIFY currentDeviceChanged)
    Q_PROPERTY(int currentPlaybackDevice   READ currentPlaybackDevice   NOTIFY currentDeviceChanged)
    // ComboBox 使用的 0-based 索引（自动处理 PJSIP -1/-2 默认设备映射）
    Q_PROPERTY(int captureDeviceComboIndex    READ captureDeviceComboIndex    NOTIFY devicesChanged)
    Q_PROPERTY(int playbackDeviceComboIndex   READ playbackDeviceComboIndex   NOTIFY devicesChanged)
    Q_PROPERTY(int ringerDeviceComboIndex     READ ringerDeviceComboIndex     NOTIFY devicesChanged)
    Q_PROPERTY(int captureLevel            READ captureLevel            NOTIFY captureLevelChanged)
    Q_PROPERTY(int playbackLevel           READ playbackLevel           NOTIFY playbackLevelChanged)
    Q_PROPERTY(bool echoCancellation       READ echoCancellation WRITE setEchoCancellation NOTIFY echoCancellationChanged)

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

    // ComboBox 使用的 0-based 索引（自动处理 PJSIP -1/-2 默认设备映射）
    int captureDeviceComboIndex() const  { return deviceIndexToComboIndex(m_currentCaptureDevice, true); }
    int playbackDeviceComboIndex() const { return deviceIndexToComboIndex(m_currentPlaybackDevice, false); }
    int ringerDeviceComboIndex() const   { return deviceIndexToComboIndex(m_currentRingerDevice, false); }

    /**
     * @brief 将 PJSIP 设备索引转换为 ComboBox 列表索引
     * @param pjsipIndex PJSIP 返回的设备索引（-1/-2 表示默认设备）
     * @param isCapture true=采集设备，false=播放设备
     * @return ComboBox 中的 0-based 索引，找不到返回 0
     */
    Q_INVOKABLE int deviceIndexToComboIndex(int pjsipIndex, bool isCapture) const;

    /**
     * @brief 将 ComboBox 列表索引转换为 PJSIP 设备索引
     * @param comboIndex ComboBox 中的 0-based 索引
     * @param isCapture true=采集设备，false=播放设备
     * @return PJSIP 设备索引（用于 setCaptureDev/setPlaybackDev）
     */
    Q_INVOKABLE int comboIndexToDeviceIndex(int comboIndex, bool isCapture) const;

    // 麦克风采集/扬声器播放实时电平（0-100，供 UI 音量柱展示）
    int captureLevel() const { return m_captureLevel; }
    int playbackLevel() const { return m_playbackLevel; }

    bool echoCancellation() const { return m_echoCancellation; }
    Q_INVOKABLE void setEchoCancellation(bool enabled);

    /**
     * @brief 设置当前使用的音频采集设备
     */
    Q_INVOKABLE void setCaptureDevice(int index);

    /**
     * @brief 设置当前使用的音频播放设备
     */
    Q_INVOKABLE void setPlaybackDevice(int index);

    /**
     * @brief 设置铃声播放设备
     */
    Q_INVOKABLE void setRingerDevice(int index);

    /**
     * @brief 同时设置采集和播放设备（单次 pjsua_set_snd_dev 调用，避免声卡重复切换）
     * @param captureComboIndex 采集设备 ComboBox 索引
     * @param playbackComboIndex 播放设备 ComboBox 索引
     */
    Q_INVOKABLE void setSoundDevices(int captureComboIndex, int playbackComboIndex);

    /**
     * @brief 设置扬声器静音
     */
    Q_INVOKABLE void setSpeakerMute(bool mute);

    /**
     * @brief 设置麦克风静音
     */
    Q_INVOKABLE void setMicrophoneMute(bool mute);

    /**
     * @brief 预览铃声（通过选定设备播放，返回是否成功）
     * @param filePath 铃声文件路径（绝对路径或 qrc: 资源路径）
     */
    Q_INVOKABLE bool previewRingTone(const QString& filePath);

    /**
     * @brief 停止铃声预览
     */
    Q_INVOKABLE void stopRingTonePreview();

    /**
     * @brief 启动/停止音频电平监测（麦克风采集 + 扬声器播放）
     */
    Q_INVOKABLE void startLevelMonitor();
    Q_INVOKABLE void stopLevelMonitor();

    bool isSpeakerMuted() const { return m_speakerMuted; }
    bool isMicrophoneMuted() const { return m_microphoneMuted; }

signals:
    void devicesChanged();
    void currentDeviceChanged();
    void captureLevelChanged();
    void playbackLevelChanged();
    void echoCancellationChanged();

private:
    void updateLevels();

    QStringList m_captureDevices;
    QStringList m_playbackDevices;
    int m_currentCaptureDevice = 0;
    int m_currentPlaybackDevice = 0;
    int m_currentRingerDevice = 0;  // 铃声播放设备索引
    int m_captureLevel = 0;
    int m_playbackLevel = 0;
    bool m_speakerMuted = false;
    bool m_microphoneMuted = false;
    bool m_echoCancellation = true;
    QTimer* m_levelTimer = nullptr;
};
