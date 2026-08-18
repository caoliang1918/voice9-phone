#include "AudioDeviceManager.h"
#include "utils/Logger.h"
#include "sip/pjsua2_compat.h"

#include <pjsua-lib/pjsua.h>

AudioDeviceManager::AudioDeviceManager(QObject* parent)
    : QObject(parent)
{
}

AudioDeviceManager::~AudioDeviceManager()
{
    stopLevelMonitor();
}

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

void AudioDeviceManager::setEchoCancellation(bool enabled)
{
    if (m_echoCancellation != enabled) {
        m_echoCancellation = enabled;

        // 通过 pjsua API 设置回声消除
        // tail_ms=0 表示禁用，200ms 是默认值
        unsigned tail_ms = enabled ? 200 : 0;
        pj_status_t status = pjsua_set_ec(tail_ms, 0);
        if (status != PJ_SUCCESS) {
            LOG_ERROR("Failed to set echo cancellation: " + QString::number(status));
        } else {
            LOG_INFO(enabled ? "Echo cancellation enabled (200ms)" : "Echo cancellation disabled");
        }

        emit echoCancellationChanged();
    }
}

void AudioDeviceManager::startLevelMonitor()
{
    if (!m_levelTimer) {
        m_levelTimer = new QTimer(this);
        m_levelTimer->setInterval(100); // 100ms 更新一次
        connect(m_levelTimer, &QTimer::timeout, this, &AudioDeviceManager::updateCaptureLevel);
    }
    m_levelTimer->start();
    LOG_INFO("Capture level monitor started");
}

void AudioDeviceManager::stopLevelMonitor()
{
    if (m_levelTimer) {
        m_levelTimer->stop();
        LOG_INFO("Capture level monitor stopped");
    }
}

void AudioDeviceManager::updateCaptureLevel()
{
    try {
        pjsua2::AudDevManager& adm = pjsua2::Endpoint::instance().audDevManager();
        pjsua2::AudioMedia& capture = adm.getCaptureDevMedia();

        // 获取采集端口的信号电平
        // PJSIP 的 AudioMedia 没有直接提供电平查询接口，
        // 这里通过 adjustTxLevel 的副作用来间接判断
        // 实际项目中可以使用 pjsua_conf_get_signal_level

        // 简化实现：返回一个模拟值用于测试 UI
        // 真实实现需要接入 PJSIP 的 conf port 信号电平
        int level = 0;
        if (!m_microphoneMuted) {
            // 这里应该从 PJSIP 获取真实的电平值
            // 暂时返回 0，后续完善
        }

        if (m_captureLevel != level) {
            m_captureLevel = level;
            emit captureLevelChanged();
        }

    } catch (const pjsua2::Error& err) {
        // 静默处理，避免日志刷屏
    }
}
