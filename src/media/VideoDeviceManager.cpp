#include "VideoDeviceManager.h"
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

        for (const auto& devInfo : devInfos) {
            // 只添加有采集能力的设备
            if (devInfo.dir & PJMEDIA_DIR_ENCODING) {
                m_cameraDevices.append(QString::fromStdString(devInfo.name));
            }
        }

        LOG_INFO("Found " + QString::number(m_cameraDevices.size()) + " camera devices");
        emit devicesChanged();

    } catch (const pjsua2::Error& err) {
        LOG_ERROR("Failed to enumerate video devices: " + QString::fromStdString(err.reason));
    }
}

void VideoDeviceManager::setCameraDevice(int index)
{
    try {
        pjsua2::VideoDevInfoVector2 devInfos = pjsua2::Endpoint::instance().vidDevManager().enumDev2();

        int captureIndex = 0;
        for (const auto& devInfo : devInfos) {
            if (devInfo.dir & PJMEDIA_DIR_ENCODING) {
                if (captureIndex == index) {
                    // 记录当前选择的采集设备
                    m_currentCameraDevice = index;
                    emit currentDeviceChanged();
                    LOG_INFO("Camera device set to: " + QString::fromStdString(devInfo.name));
                    return;
                }
                captureIndex++;
            }
        }

        LOG_WARNING("Camera device index out of range: " + QString::number(index));

    } catch (const pjsua2::Error& err) {
        LOG_ERROR("Failed to set camera device: " + QString::fromStdString(err.reason));
    }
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
