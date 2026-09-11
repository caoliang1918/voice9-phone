#include "AudioDeviceManager.h"
#include "utils/Logger.h"
#include "sip/pjsua2_compat.h"

#include <pjsua-lib/pjsua.h>

#include <vector>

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

int AudioDeviceManager::deviceIndexToComboIndex(int pjsipIndex, bool isCapture) const
{
    // PJSIP 用 -1 表示默认播放设备，-2 表示默认采集设备
    // 这些特殊值在我们的过滤列表中通常对应索引 0（第一个设备）
    if (pjsipIndex < 0) {
        return 0;
    }
    const QStringList& list = isCapture ? m_captureDevices : m_playbackDevices;
    // PJSIP 的设备索引是全局的，但我们的列表是过滤后的，需要找到对应的位置
    // 通过重新枚举来匹配设备名
    try {
        pjsua2::AudDevManager& adm = pjsua2::Endpoint::instance().audDevManager();
        pjsua2::AudioDevInfoVector2 devs = adm.enumDev2();
        if (pjsipIndex < static_cast<int>(devs.size())) {
            QString name = QString::fromStdString(devs[pjsipIndex].name);
            int idx = list.indexOf(name);
            if (idx >= 0) return idx;
        }
    } catch (...) {}
    return 0;
}

int AudioDeviceManager::comboIndexToDeviceIndex(int comboIndex, bool isCapture) const
{
    const QStringList& list = isCapture ? m_captureDevices : m_playbackDevices;
    if (comboIndex < 0 || comboIndex >= list.size()) {
        return isCapture ? -2 : -1;  // 默认设备
    }
    // 通过设备名反查 PJSIP 全局索引
    try {
        pjsua2::AudDevManager& adm = pjsua2::Endpoint::instance().audDevManager();
        pjsua2::AudioDevInfoVector2 devs = adm.enumDev2();
        QString targetName = list[comboIndex];
        for (unsigned i = 0; i < devs.size(); ++i) {
            if (QString::fromStdString(devs[i].name) == targetName) {
                return static_cast<int>(i);
            }
        }
    } catch (...) {}
    return isCapture ? -2 : -1;
}

void AudioDeviceManager::setCaptureDevice(int comboIndex)
{
    int pjsipIndex = comboIndexToDeviceIndex(comboIndex, true);
    try {
        pjsua2::AudDevManager& adm = pjsua2::Endpoint::instance().audDevManager();
        adm.setCaptureDev(pjsipIndex);
        m_currentCaptureDevice = pjsipIndex;
        emit currentDeviceChanged();
        LOG_INFO("Capture device set to PJSIP index: " + QString::number(pjsipIndex));
    } catch (const pjsua2::Error& err) {
        LOG_ERROR("Failed to set capture device: " + QString::fromStdString(err.reason));
    }
}

void AudioDeviceManager::setPlaybackDevice(int comboIndex)
{
    int pjsipIndex = comboIndexToDeviceIndex(comboIndex, false);
    try {
        pjsua2::AudDevManager& adm = pjsua2::Endpoint::instance().audDevManager();
        adm.setPlaybackDev(pjsipIndex);
        m_currentPlaybackDevice = pjsipIndex;
        emit currentDeviceChanged();
        LOG_INFO("Playback device set to PJSIP index: " + QString::number(pjsipIndex));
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
        connect(m_levelTimer, &QTimer::timeout, this, &AudioDeviceManager::updateLevels);
    }
    m_levelTimer->start();
    LOG_INFO("Audio level monitor started");
}

void AudioDeviceManager::stopLevelMonitor()
{
    if (m_levelTimer) {
        m_levelTimer->stop();
        LOG_INFO("Audio level monitor stopped");
    }
}

void AudioDeviceManager::updateLevels()
{
    int captureLevel = 0;
    int playbackLevel = 0;

    try {
        pjsua2::AudDevManager& adm = pjsua2::Endpoint::instance().audDevManager();

        // 注意：getCaptureDev()/getPlaybackDev() 返回的是声音设备索引（默认设备为 -1/-2），
        // 不是会议桥端口；会议桥端口要从 XxxDevMedia().getPortId() 拿。
        // pjsua_conf_get_signal_level 对无效端口是 C 断言（直接 abort，无法被 C++ 捕获），
        // 且有两层校验：槽位号 < max_ports，以及槽位实际已连接（非 INVALID_SLOT）。
        // 声卡预热/设备切换的瞬态会出现“槽位号在范围内但未连接”的半开状态，
        // 仅靠范围校验防不住（实际崩溃过：启动后 1 秒内 abort），
        // 必须先枚举出会议桥上真实存在的端口再查询；
        // 声卡未激活时 getCaptureDevMedia() 会抛异常，由下方 catch 兑底归零。
        // 另：mainThreadOnly 模式下 PJSIP 调用只能在主线程（本定时器即主线程），安全。
        unsigned maxPorts = pjsua_conf_get_max_ports();
        if (pjsua_get_state() >= PJSUA_STATE_RUNNING && pjsua_snd_is_active()) {
            std::vector<pjsua_conf_port_id> confPorts(maxPorts);
            unsigned confCount = maxPorts;
            pjsua_enum_conf_ports(confPorts.data(), &confCount);
            auto portValid = [&confPorts, confCount](int slot) {
                for (unsigned i = 0; i < confCount; ++i) {
                    if (confPorts[i] == slot) {
                        return true;
                    }
                }
                return false;
            };

            // 会议桥信号电平（0-255）。方向定义（pjmedia 文档）：
            //   tx_level = bridge → port：送到端口的声音（声卡端口即送往扬声器的混音）
            //   rx_level = port → bridge：端口送入桥的声音（声卡端口即麦克风输入）
            pj_uint32_t capTx = 0, capRx = 0;
            int capSlot = adm.getCaptureDevMedia().getPortId();
            if (capSlot >= 0 && portValid(capSlot)) {
                pjsua_conf_get_signal_level(capSlot, &capTx, &capRx);
                captureLevel = qBound(0, int(capRx * 100 / 255), 100);
            }

            pj_uint32_t pbTx = 0, pbRx = 0;
            int pbSlot = adm.getPlaybackDevMedia().getPortId();
            if (pbSlot >= 0 && portValid(pbSlot)) {
                pjsua_conf_get_signal_level(pbSlot, &pbTx, &pbRx);
                playbackLevel = qBound(0, int(pbTx * 100 / 255), 100);
            }
        }

    } catch (...) {
        // 静默归零，避免日志刷屏（如端点未初始化、声卡未激活时抛异常）
    }

    if (m_captureLevel != captureLevel) {
        m_captureLevel = captureLevel;
        emit captureLevelChanged();
    }
    if (m_playbackLevel != playbackLevel) {
        m_playbackLevel = playbackLevel;
        emit playbackLevelChanged();
    }
}
