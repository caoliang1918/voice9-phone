#include "AudioDeviceManager.h"
#include "sip/SipEndpoint.h"
#include "utils/Logger.h"
#include "sip/pjsua2_compat.h"

#include <pjsua-lib/pjsua.h>

#ifdef Q_OS_MACOS
#include <CoreAudio/CoreAudio.h>
#include <AudioToolbox/AudioServices.h>
#endif

#include <QFile>
#include <QTemporaryFile>
#include <QThread>
#include <vector>
#include <memory>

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
        LOG_INFO("Current PJSIP devices - Capture: " + QString::number(m_currentCaptureDevice)
                 + ", Playback: " + QString::number(m_currentPlaybackDevice));
        
        // 打印过滤后的设备列表及其索引映射
        for (int i = 0; i < m_captureDevices.size(); ++i) {
            int pjsipIdx = comboIndexToDeviceIndex(i, true);
            LOG_INFO("  Capture combo[" + QString::number(i) + "] -> PJSIP[" + QString::number(pjsipIdx) + "]: " + m_captureDevices[i]);
        }
        for (int i = 0; i < m_playbackDevices.size(); ++i) {
            int pjsipIdx = comboIndexToDeviceIndex(i, false);
            LOG_INFO("  Playback combo[" + QString::number(i) + "] -> PJSIP[" + QString::number(pjsipIdx) + "]: " + m_playbackDevices[i]);
        }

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

#ifdef Q_OS_MACOS
/**
 * @brief 通过 CoreAudio API 设置系统默认输出设备
 * @param deviceName PJSIP AudioDevInfo 中的设备名称
 */
static void setMacOSDefaultOutputDevice(const QString& deviceName)
{
    // 枚举所有音频设备（不仅仅是默认输出设备）
    AudioObjectPropertyAddress addr = {
        kAudioHardwarePropertyDevices,
        kAudioObjectPropertyScopeGlobal,
        kAudioObjectPropertyElementMain
    };
    
    UInt32 size = 0;
    OSStatus status = AudioObjectGetPropertyDataSize(kAudioObjectSystemObject, &addr, 0, nullptr, &size);
    if (status != noErr) {
        LOG_WARNING("CoreAudio: failed to get devices size: " + QString::number(status));
        return;
    }
    
    int count = size / sizeof(AudioDeviceID);
    std::vector<AudioDeviceID> devices(count);
    status = AudioObjectGetPropertyData(kAudioObjectSystemObject, &addr, 0, nullptr, &size, devices.data());
    if (status != noErr) {
        LOG_WARNING("CoreAudio: failed to enumerate devices: " + QString::number(status));
        return;
    }
    
    LOG_INFO("CoreAudio: Enumerated " + QString::number(count) + " total audio devices");
    
    for (int i = 0; i < count; ++i) {
        // 检查设备是否有输出能力
        AudioObjectPropertyAddress streamsAddr = {
            kAudioDevicePropertyStreams,
            kAudioDevicePropertyScopeOutput,
            kAudioObjectPropertyElementMain
        };
        
        UInt32 streamsSize = 0;
        status = AudioObjectGetPropertyDataSize(devices[i], &streamsAddr, 0, nullptr, &streamsSize);
        if (status != noErr || streamsSize == 0) {
            continue; // 跳过没有输出流的设备
        }
        
        // 获取设备名称进行匹配
        CFStringRef nameRef = nullptr;
        UInt32 nameSize = sizeof(CFStringRef);
        AudioObjectPropertyAddress nameAddr = {
            kAudioDevicePropertyDeviceNameCFString,
            kAudioObjectPropertyScopeGlobal,
            kAudioObjectPropertyElementMain
        };
        status = AudioObjectGetPropertyData(devices[i], &nameAddr, 0, nullptr, &nameSize, &nameRef);
        if (status == noErr && nameRef) {
            QString currentName = QString::fromCFString(nameRef);
            CFRelease(nameRef);
            
            LOG_INFO("CoreAudio: Checking device [" + QString::number(i) + "]: '" + currentName + "' vs target '" + deviceName + "'");
            
            // 尝试多种匹配方式
            bool matched = false;
            if (currentName == deviceName) {
                matched = true; // 完全匹配
            } else if (currentName.contains(deviceName)) {
                matched = true; // CoreAudio 名称包含 PJSIP 名称
            } else if (deviceName.contains(currentName)) {
                matched = true; // PJSIP 名称包含 CoreAudio 名称
            } else {
                // 提取括号前的核心名称进行匹配
                int parenIdx = currentName.indexOf('(');
                if (parenIdx > 0) {
                    QString coreName = currentName.left(parenIdx).trimmed();
                    // 移除前缀如 "AudioUnit Unknown: "
                    int colonIdx = coreName.lastIndexOf(':');
                    if (colonIdx > 0) {
                        coreName = coreName.mid(colonIdx + 1).trimmed();
                    }
                    if (coreName == deviceName || coreName.contains(deviceName) || deviceName.contains(coreName)) {
                        matched = true;
                        LOG_INFO("CoreAudio: Matched via core name: '" + coreName + "'");
                    }
                }
            }
            
            if (matched) {
                // 设置为默认输出设备
                AudioObjectPropertyAddress defaultAddr = {
                    kAudioHardwarePropertyDefaultOutputDevice,
                    kAudioObjectPropertyScopeGlobal,
                    kAudioObjectPropertyElementMain
                };
                AudioDeviceID targetDevice = devices[i];
                status = AudioObjectSetPropertyData(kAudioObjectSystemObject, &defaultAddr, 0, nullptr, sizeof(AudioDeviceID), &targetDevice);
                if (status == noErr) {
                    LOG_INFO("CoreAudio: Set system default output device to: " + currentName);
                } else {
                    LOG_WARNING("CoreAudio: Failed to set default output device: " + QString::number(status));
                }
                return; // 找到后立即返回
            }
        }
    }
    
    LOG_WARNING("CoreAudio: No matching device found for: " + deviceName);
    
    // 打印所有可用设备名称用于调试
    LOG_INFO("CoreAudio: All available output devices:");
    for (int i = 0; i < count; ++i) {
        CFStringRef nameRef = nullptr;
        UInt32 nameSize = sizeof(CFStringRef);
        AudioObjectPropertyAddress nameAddr = {
            kAudioDevicePropertyDeviceNameCFString,
            kAudioObjectPropertyScopeGlobal,
            kAudioObjectPropertyElementMain
        };
        OSStatus getNameStatus = AudioObjectGetPropertyData(devices[i], &nameAddr, 0, nullptr, &nameSize, &nameRef);
        if (getNameStatus == noErr && nameRef) {
            QString devName = QString::fromCFString(nameRef);
            CFRelease(nameRef);
            
            // 检查是否有输出流
            AudioObjectPropertyAddress streamsAddr = {
                kAudioDevicePropertyStreams,
                kAudioDevicePropertyScopeOutput,
                kAudioObjectPropertyElementMain
            };
            UInt32 streamsSize = 0;
            OSStatus streamsStatus = AudioObjectGetPropertyDataSize(devices[i], &streamsAddr, 0, nullptr, &streamsSize);
            if (streamsStatus == noErr && streamsSize > 0) {
                LOG_INFO("  [" + QString::number(i) + "] '" + devName + "' (output)");
            }
        }
    }
}
#endif

void AudioDeviceManager::setCaptureDevice(int comboIndex)
{
    int pjsipIndex = comboIndexToDeviceIndex(comboIndex, true);
    try {
        pjsua2::AudDevManager& adm = pjsua2::Endpoint::instance().audDevManager();
        adm.setCaptureDev(pjsipIndex);
        m_currentCaptureDevice = pjsipIndex;

        // macOS CoreAudio 后端不会自动重新打开声卡，需要强制重启
        int pbIdx = adm.getPlaybackDev();
        pj_status_t status = pjsua_set_snd_dev(pjsipIndex, pbIdx);
        if (status != PJ_SUCCESS) {
            LOG_WARNING("pjsua_set_snd_dev after capture switch: " + QString::number(status));
        }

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
        
        // macOS: 先通过 CoreAudio API 设置系统默认输出设备
#ifdef Q_OS_MACOS
        pjsua2::AudioDevInfoVector2 devs = adm.enumDev2();
        LOG_INFO("setPlaybackDevice: pjsipIndex=" + QString::number(pjsipIndex) 
                 + ", devs.size()=" + QString::number(devs.size()));
        if (pjsipIndex >= 0 && static_cast<unsigned>(pjsipIndex) < devs.size()) {
            QString deviceName = QString::fromStdString(devs[pjsipIndex].name);
            LOG_INFO("setPlaybackDevice: Calling setMacOSDefaultOutputDevice with: " + deviceName);
            setMacOSDefaultOutputDevice(deviceName);
        } else {
            LOG_WARNING("setPlaybackDevice: Invalid pjsipIndex or out of range");
        }
#endif
        
        adm.setPlaybackDev(pjsipIndex);
        m_currentPlaybackDevice = pjsipIndex;

        // macOS CoreAudio 后端不会自动重新打开声卡，需要强制重启
        int capIdx = adm.getCaptureDev();
        pj_status_t status = pjsua_set_snd_dev(capIdx, pjsipIndex);
        if (status != PJ_SUCCESS) {
            LOG_WARNING("pjsua_set_snd_dev after playback switch: " + QString::number(status));
        }

        emit currentDeviceChanged();
        LOG_INFO("Playback device set to PJSIP index: " + QString::number(pjsipIndex));
    } catch (const pjsua2::Error& err) {
        LOG_ERROR("Failed to set playback device: " + QString::fromStdString(err.reason));
    }
}

void AudioDeviceManager::setRingerDevice(int comboIndex)
{
    m_currentRingerDevice = comboIndexToDeviceIndex(comboIndex, false);
    LOG_INFO("Ringer device set to PJSIP index: " + QString::number(m_currentRingerDevice));
}

void AudioDeviceManager::setSoundDevices(int captureComboIndex, int playbackComboIndex)
{
    int capPjsipIdx = comboIndexToDeviceIndex(captureComboIndex, true);
    int pbPjsipIdx = comboIndexToDeviceIndex(playbackComboIndex, false);
    try {
        pjsua2::AudDevManager& adm = pjsua2::Endpoint::instance().audDevManager();

        // macOS: 先通过 CoreAudio API 设置系统默认输出设备
#ifdef Q_OS_MACOS
        pjsua2::AudioDevInfoVector2 devs = adm.enumDev2();
        if (pbPjsipIdx >= 0 && static_cast<unsigned>(pbPjsipIdx) < devs.size()) {
            QString deviceName = QString::fromStdString(devs[pbPjsipIdx].name);
            setMacOSDefaultOutputDevice(deviceName);
        }
#endif

        // 更新内部状态
        m_currentCaptureDevice = capPjsipIdx;
        m_currentPlaybackDevice = pbPjsipIdx;

        // 单次调用同时设置采集+播放，避免声卡重复切换
        pj_status_t status = pjsua_set_snd_dev(capPjsipIdx, pbPjsipIdx);
        if (status != PJ_SUCCESS) {
            LOG_WARNING("pjsua_set_snd_dev: " + QString::number(status));
        }

        emit currentDeviceChanged();
        LOG_INFO("Sound devices set - Capture: " + QString::number(capPjsipIdx)
                 + ", Playback: " + QString::number(pbPjsipIdx));
    } catch (const pjsua2::Error& err) {
        LOG_ERROR("Failed to set sound devices: " + QString::fromStdString(err.reason));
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
        // 必须在 PJSIP 端点存活且运行中时才访问，
        // 静态单例析构顺序不确定：SipEndpoint 可能先于本对象析构，
        // 此时 libDestroy() 已释放所有内部对象，
        // getCaptureDevMedia()/getPlaybackDevMedia() 内部调用 pj_grp_lock_acquire
        // 会因 group lock 已被销毁而 SIGSEGV（无法被 try-catch 捕获）
        if (!SipEndpoint::instance().isInitialized()) {
            return;
        }
        if (pjsua_get_state() < PJSUA_STATE_RUNNING) {
            return;
        }

        // 只在声卡已激活时查询电平（通话中）
        // 不主动打开声卡，避免影响其他音频应用
        if (!pjsua_snd_is_active()) {
            return;
        }

        pjsua2::AudDevManager& adm = pjsua2::Endpoint::instance().audDevManager();

        // 查询 conference bridge 端口电平
        // PJSIP 2.17 CoreAudio 后端在设备瞬态切换时可能返回无效媒体对象，
        // getPortId() 内部 pj_grp_lock_acquire 访问空指针会 SIGSEGV，
        // 因此用 C API pjsua_conf_get_signal_level 直接查（它内部有槽位校验）
        try {
            pjsua2::AudioMedia& capMedia = adm.getCaptureDevMedia();
            int capSlot = capMedia.getPortId();
            if (capSlot >= 0) {
                pj_uint32_t capTx = 0, capRx = 0;
                pjsua_conf_get_signal_level(capSlot, &capTx, &capRx);
                captureLevel = qBound(0, int(capRx * 100 / 255), 100);
            }
        } catch (...) {}

        try {
            pjsua2::AudioMedia& pbMedia = adm.getPlaybackDevMedia();
            int pbSlot = pbMedia.getPortId();
            if (pbSlot >= 0) {
                pj_uint32_t pbTx = 0, pbRx = 0;
                pjsua_conf_get_signal_level(pbSlot, &pbTx, &pbRx);
                playbackLevel = qBound(0, int(pbTx * 100 / 255), 100);
            }
        } catch (...) {}

    } catch (const std::exception& e) {
        LOG_WARNING("updateLevels exception: " + QString(e.what()));
    } catch (...) {}

    if (m_captureLevel != captureLevel) {
        m_captureLevel = captureLevel;
        emit captureLevelChanged();
    }
    if (m_playbackLevel != playbackLevel) {
        m_playbackLevel = playbackLevel;
        emit playbackLevelChanged();
    }
}

// ─── 铃声预览（通过 PJSIP conference bridge 路由到选定设备）───────────────────

// 铃声预览状态（文件播放器 ID + 会议桥端口，用于停止时清理）
static pjsua_player_id s_ringPlayerId = PJSUA_INVALID_ID;
static pjsua_conf_port_id s_ringConfPort = -1;

bool AudioDeviceManager::previewRingTone(const QString& filePath)
{
    // 先停止之前的预览
    stopRingTonePreview();

    if (filePath.isEmpty()) {
        LOG_WARNING("previewRingTone: empty file path");
        return false;
    }

    try {
        // 解析文件路径：qrc: 资源需要写到临时文件，PJSIP file player 不支持 qrc:
        // file:// 前缀需要去掉，PJSIP 只接受普通文件路径
        QString actualPath = filePath;
        if (actualPath.startsWith("file://")) {
            actualPath = actualPath.mid(7);  // 去掉 "file://" 前缀
        }
        std::unique_ptr<QTemporaryFile> tmpFile;
        if (actualPath.startsWith("qrc:") || actualPath.startsWith(":/")) {
            QFile resFile(filePath);
            if (!resFile.open(QIODevice::ReadOnly)) {
                LOG_ERROR("previewRingTone: failed to open resource: " + filePath);
                return false;
            }
            tmpFile = std::make_unique<QTemporaryFile>();
            tmpFile->setAutoRemove(true);
            if (!tmpFile->open()) {
                LOG_ERROR("previewRingTone: failed to create temp file");
                return false;
            }
            tmpFile->write(resFile.readAll());
            tmpFile->flush();
            actualPath = tmpFile->fileName();
            // tmpFile 析构时自动删除
        }

        // 用 PJSIP C API 创建文件播放器
        // 注意：必须先保存 QByteArray，否则 toUtf8() 临时对象销毁后指针失效
        QByteArray pathBytes = actualPath.toUtf8();
        pj_str_t pjPath;
        pjPath.ptr = pathBytes.data();
        pjPath.slen = pathBytes.size();

        // 调试：检查文件是否存在
        if (!QFile::exists(actualPath)) {
            LOG_ERROR("previewRingTone: file does not exist: " + actualPath);
            return false;
        }
        LOG_INFO("previewRingTone: opening file: " + actualPath + " (" + QString::number(pathBytes.size()) + " bytes)");

        pjsua_player_id playerId = PJSUA_INVALID_ID;
        pj_status_t status = pjsua_player_create(&pjPath, 0, &playerId);
        if (status != PJ_SUCCESS) {
            LOG_ERROR("previewRingTone: pjsua_player_create failed: " + QString::number(status) + " for path: " + actualPath);
            return false;
        }

        // 获取文件播放器的会议桥端口
        pjsua_conf_port_id filePort = pjsua_player_get_conf_port(playerId);

        // 获取当前播放设备的会议桥端口
        // 注意：必须在 pjsua_set_snd_dev 之后重新获取，确保拿到新设备的端口
        pjsua2::AudDevManager& adm = pjsua2::Endpoint::instance().audDevManager();

        // 等待声卡活跃（设备切换是异步的）
        int retry = 0;
        while (!pjsua_snd_is_active() && retry < 20) {
            QThread::msleep(50);
            retry++;
        }

        pjsua_conf_port_id ringerPort = adm.getPlaybackDevMedia().getPortId();
        LOG_INFO("previewRingTone: ringer port=" + QString::number(ringerPort) +
                 ", snd_active=" + QString::number(pjsua_snd_is_active() ? 1 : 0));

        // 连接：file player → playback device（通过会议桥）
        status = pjsua_conf_connect(filePort, ringerPort);
        if (status != PJ_SUCCESS) {
            LOG_ERROR("previewRingTone: pjsua_conf_connect failed: " + QString::number(status));
            pjsua_player_destroy(playerId);
            return false;
        }

        s_ringPlayerId = playerId;
        s_ringConfPort = filePort;

        LOG_INFO("previewRingTone: playing through port=" + QString::number(ringerPort));
        return true;

    } catch (const pjsua2::Error& err) {
        LOG_ERROR("previewRingTone: " + QString::fromStdString(err.reason));
        return false;
    }
}

void AudioDeviceManager::stopRingTonePreview()
{
    if (s_ringPlayerId != PJSUA_INVALID_ID) {
        if (s_ringConfPort != -1) {
            // 断开会议桥连接
            pjsua_conf_disconnect(s_ringConfPort,
                                  pjsua2::Endpoint::instance().audDevManager()
                                      .getPlaybackDevMedia().getPortId());
        }
        pjsua_player_destroy(s_ringPlayerId);
        s_ringPlayerId = PJSUA_INVALID_ID;
        s_ringConfPort = -1;
        LOG_INFO("previewRingTone: stopped");
    }
}
