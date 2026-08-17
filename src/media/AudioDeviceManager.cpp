#include "AudioDeviceManager.h"
#include "utils/Logger.h"
#include "sip/pjsua2_compat.h"

AudioDeviceManager::AudioDeviceManager(QObject* parent)
    : QObject(parent)
{
}

AudioDeviceManager::~AudioDeviceManager() = default;

AudioDeviceManager& AudioDeviceManager::instance()
{
    static AudioDeviceManager inst;
    return inst;
}

void AudioDeviceManager::initialize()
{
    refreshDevices();
    LOG_INFO("Audio device manager initialized");
}

void AudioDeviceManager::refreshDevices()
{
    try {
        pjsua2::AudDevManager& adm = pjsua2::Endpoint::instance().audDevManager();

        m_captureDevices.clear();
        m_playbackDevices.clear();

        // 枚举采集设备
        pjsua2::AudioDevInfoVector2 captureDevs = adm.enumDev2();
        for (const auto& devInfo : captureDevs) {
            if (devInfo.inputCount > 0) {
                m_captureDevices.append(QString::fromStdString(devInfo.name));
            }
        }

        // 枚举播放设备
        for (const auto& devInfo : captureDevs) {
            if (devInfo.outputCount > 0) {
                m_playbackDevices.append(QString::fromStdString(devInfo.name));
            }
        }

        // 获取当前设备
        m_currentCaptureDevice = adm.getCaptureDev();
        m_currentPlaybackDevice = adm.getPlaybackDev();

        LOG_INFO("Found " + QString::number(m_captureDevices.size()) + " capture devices, "
                 + QString::number(m_playbackDevices.size()) + " playback devices");

        emit devicesChanged();

    } catch (const pjsua2::Error& err) {
        LOG_ERROR("Failed to enumerate audio devices: " + QString::fromStdString(err.reason));
    }
}

void AudioDeviceManager::setCaptureDevice(int index)
{
    try {
        pjsua2::AudDevManager& adm = pjsua2::Endpoint::instance().audDevManager();
        adm.setCaptureDev(index);
        m_currentCaptureDevice = index;
        emit currentDeviceChanged();
        LOG_INFO("Capture device set to: " + QString::number(index));
    } catch (const pjsua2::Error& err) {
        LOG_ERROR("Failed to set capture device: " + QString::fromStdString(err.reason));
    }
}

void AudioDeviceManager::setPlaybackDevice(int index)
{
    try {
        pjsua2::AudDevManager& adm = pjsua2::Endpoint::instance().audDevManager();
        adm.setPlaybackDev(index);
        m_currentPlaybackDevice = index;
        emit currentDeviceChanged();
        LOG_INFO("Playback device set to: " + QString::number(index));
    } catch (const pjsua2::Error& err) {
        LOG_ERROR("Failed to set playback device: " + QString::fromStdString(err.reason));
    }
}

void AudioDeviceManager::setSpeakerMute(bool mute)
{
    try {
        pjsua2::AudDevManager& adm = pjsua2::Endpoint::instance().audDevManager();
        pjsua2::AudioMedia& playback = adm.getPlaybackDevMedia();

        if (mute) {
            playback.adjustRxLevel(0);
        } else {
            playback.adjustRxLevel(1.0);
        }

        m_speakerMuted = mute;
        LOG_INFO(mute ? "Speaker muted" : "Speaker unmuted");

    } catch (const pjsua2::Error& err) {
        LOG_ERROR("Failed to mute speaker: " + QString::fromStdString(err.reason));
    }
}

void AudioDeviceManager::setMicrophoneMute(bool mute)
{
    try {
        pjsua2::AudDevManager& adm = pjsua2::Endpoint::instance().audDevManager();
        pjsua2::AudioMedia& capture = adm.getCaptureDevMedia();

        if (mute) {
            capture.adjustTxLevel(0);
        } else {
            capture.adjustTxLevel(1.0);
        }

        m_microphoneMuted = mute;
        LOG_INFO(mute ? "Microphone muted" : "Microphone unmuted");

    } catch (const pjsua2::Error& err) {
        LOG_ERROR("Failed to mute microphone: " + QString::fromStdString(err.reason));
    }
}
