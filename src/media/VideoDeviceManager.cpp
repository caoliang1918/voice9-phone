#include "VideoDeviceManager.h"
#include "config/AppConfig.h"
#include "sip/CallManager.h"
#include "utils/Logger.h"
#include "sip/pjsua2_compat.h"

VideoDeviceManager::VideoDeviceManager(QObject* parent)
    : QObject(parent)
{
}

VideoDeviceManager::~VideoDeviceManager() = default;

VideoDeviceManager& VideoDeviceManager::instance()
{
    static VideoDeviceManager inst;
    return inst;
}

void VideoDeviceManager::initialize()
{
    refreshDevices();
    LOG_INFO("Video device manager initialized");
}

void VideoDeviceManager::refreshDevices()
{
    try {
        pjsua2::VideoDevInfoVector2 devInfos = pjsua2::Endpoint::instance().vidDevManager().enumDev2();

        m_cameraDevices.clear();
        m_captureDeviceIds.clear();

        for (const auto& devInfo : devInfos) {
            // 只添加有采集能力的设备
            if (devInfo.dir & PJMEDIA_DIR_ENCODING) {
                const QString name = QString::fromStdString(devInfo.name);
                m_cameraDevices.append(name);
                m_captureDeviceIds.append(static_cast<int>(devInfo.id));
                LOG_INFO(QString("Camera[%1]: devId=%2 name=%3")
                         .arg(m_cameraDevices.size() - 1)
                         .arg(static_cast<int>(devInfo.id))
                         .arg(name));
            }
        }

        // 恢复持久化的摄像头选择：优先按设备名（序号会随 iPhone 连续互通相机等
        // 设备增减错位），旧配置只有序号时按序号，都失效则回退第一路
        int saved = -1;
        const QString savedName = AppConfig::instance().videoCaptureDeviceName();
        if (!savedName.isEmpty()) {
            saved = m_cameraDevices.indexOf(savedName);
            if (saved < 0) {
                LOG_WARNING("Saved camera not found, falling back to default: " + savedName);
            }
        } else {
            saved = AppConfig::instance().videoCaptureDevice();
        }
        if (saved < 0 || saved >= m_cameraDevices.size()) {
            saved = 0;
        }
        if (m_currentCameraDevice != saved) {
            m_currentCameraDevice = saved;
            emit currentDeviceChanged();
        }

        LOG_INFO("Found " + QString::number(m_cameraDevices.size()) +
                 " camera devices, current=" + QString::number(m_currentCameraDevice) +
                 " (devId=" + QString::number(currentCaptureDeviceId()) + ")");
        emit devicesChanged();

    } catch (const pjsua2::Error& err) {
        LOG_ERROR("Failed to enumerate video devices: " + QString::fromStdString(err.reason));
    }
}

int VideoDeviceManager::currentCaptureDeviceId() const
{
    if (m_currentCameraDevice < 0 || m_currentCameraDevice >= m_captureDeviceIds.size()) {
        return PJMEDIA_VID_DEFAULT_CAPTURE_DEV;
    }
    return m_captureDeviceIds.at(m_currentCameraDevice);
}

void VideoDeviceManager::setCameraDevice(int index)
{
    if (index < 0 || index >= m_cameraDevices.size()) {
        LOG_WARNING("Camera device index out of range: " + QString::number(index));
        return;
    }

    const bool sameIndex = (index == m_currentCameraDevice);
    m_currentCameraDevice = index;
    AppConfig::instance().setVideoCaptureDevice(index);
    AppConfig::instance().setVideoCaptureDeviceName(m_cameraDevices.at(index));
    if (!sameIndex) {
        emit currentDeviceChanged();
    }

    const int devId = currentCaptureDeviceId();
    LOG_INFO("Camera device set to: " + m_cameraDevices.at(index) +
             " (devId=" + QString::number(devId) + ")");

    // 通话中切换摄像头：通知当前活跃通话热切换采集设备（无通话时为空操作）
    CallManager::instance().switchCameraDevice(devId);
}

void VideoDeviceManager::setVideoEnabled(bool enabled)
{
    if (m_videoEnabled != enabled) {
        m_videoEnabled = enabled;
        emit videoEnabledChanged();
        LOG_INFO(enabled ? "Video enabled" : "Video disabled");
    }
}

int VideoDeviceManager::getLocalVideoWindowId() const
{
    return m_localVideoWinId;
}

int VideoDeviceManager::getRemoteVideoWindowId() const
{
    return m_remoteVideoWinId;
}
