#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVector>

/**
 * @brief 视频设备管理
 *
 * 枚举和管理系统摄像头设备。
 * 管理本地视频预览和远端视频渲染。
 */
class VideoDeviceManager : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QStringList cameraDevices READ cameraDevices NOTIFY devicesChanged)
    Q_PROPERTY(int currentCameraDevice   READ currentCameraDevice NOTIFY currentDeviceChanged)
    Q_PROPERTY(bool videoEnabled         READ videoEnabled WRITE setVideoEnabled NOTIFY videoEnabledChanged)

public:
    explicit VideoDeviceManager(QObject* parent = nullptr);
    ~VideoDeviceManager() override;

    static VideoDeviceManager& instance();

    /**
     * @brief 初始化视频设备
     */
    void initialize();

    /**
     * @brief 刷新设备列表
     */
    void refreshDevices();

    /**
     * @brief 获取可用的摄像头设备列表
     */
    QStringList cameraDevices() const { return m_cameraDevices; }

    int currentCameraDevice() const { return m_currentCameraDevice; }

    /**
     * @brief 当前选中摄像头对应的 PJSIP 真实设备 ID（未找到设备时为默认采集设备 -1）
     */
    int currentCaptureDeviceId() const;

    /**
     * @brief 设置当前使用的摄像头
     */
    Q_INVOKABLE void setCameraDevice(int index);

    /**
     * @brief 启用/禁用视频
     */
    Q_INVOKABLE void setVideoEnabled(bool enabled);
    bool videoEnabled() const { return m_videoEnabled; }

    /**
     * @brief 获取本地视频窗口 ID（用于 QML 渲染）
     */
    Q_INVOKABLE int getLocalVideoWindowId() const;

    /**
     * @brief 获取远端视频窗口 ID
     */
    Q_INVOKABLE int getRemoteVideoWindowId() const;

signals:
    void devicesChanged();
    void currentDeviceChanged();
    void videoEnabledChanged();

private:
    QStringList m_cameraDevices;
    // 与 m_cameraDevices 按下标一一对应的 PJSIP 设备 ID（pjsua 枚举顺序可能含非采集设备）
    QVector<int> m_captureDeviceIds;
    int m_currentCameraDevice = 0;
    bool m_videoEnabled = true;
    int m_localVideoWinId = -1;
    int m_remoteVideoWinId = -1;
};
