#include "AudioDeviceManager.h"
#include "sip/SipEndpoint.h"
#include "sip/CallManager.h"
#include "utils/Logger.h"
#include "sip/pjsua2_compat.h"

#include <pjsua-lib/pjsua.h>

#ifdef Q_OS_MACOS
#include <CoreAudio/CoreAudio.h>
#endif

#include <QAudioDevice>
#include <QAudioFormat>
#include <QAudioSource>
#include <QMediaDevices>
#include <QtEndian>
#include <cmath>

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
    stopMicTest();
}

AudioDeviceManager& AudioDeviceManager::instance()
{
    static AudioDeviceManager inst;
    return inst;
}

void AudioDeviceManager::initialize()
{
    refreshDevices();

    // PJSIP 默认设备（-1/-2）取的是列表里第一个"同时有输入和输出"的设备，
    // 本机上常是 Microsoft Teams Audio 等虚拟声卡。启动时显式改为系统默认设备
    const int cap = systemDefaultDeviceIndex(true);
    const int pb = systemDefaultDeviceIndex(false);
    if (cap >= 0 || pb >= 0) {
        applySoundDevices(cap >= 0 ? cap : m_currentCaptureDevice,
                          pb >= 0 ? pb : m_currentPlaybackDevice);
        m_currentRingerDevice = m_currentPlaybackDevice;
        m_ringerDeviceName = m_playbackDeviceName;
        emit devicesChanged();
    }

    // 监听系统声卡热插拔（耳机插拔/蓝牙断开/休眠唤醒）：
    // PJSIP 的设备列表是初始化时的快照，不跟着刷新的话所选设备索引会失效，
    // 下一次通话打开声卡就会失败（Core audio error），只能靠重启恢复
    if (!m_mediaDevices) {   // 防重复初始化时挂上两套监听
        m_deviceChangeTimer = new QTimer(this);
        m_deviceChangeTimer->setSingleShot(true);
        m_deviceChangeTimer->setInterval(500);  // 一次插拔会连发多个通知，合并处理
        connect(m_deviceChangeTimer, &QTimer::timeout, this, [this]() {
            LOG_INFO("System audio devices changed, refreshing PJSIP device list");
            recoverSoundDevices();
        });
        m_mediaDevices = new QMediaDevices(this);
        connect(m_mediaDevices, &QMediaDevices::audioInputsChanged,
                m_deviceChangeTimer, qOverload<>(&QTimer::start));
        connect(m_mediaDevices, &QMediaDevices::audioOutputsChanged,
                m_deviceChangeTimer, qOverload<>(&QTimer::start));
    }

    // 通话开始时释放测试用的麦克风（交给 PJSIP），结束后按需恢复
    connect(&CallManager::instance(), &CallManager::activeCallChanged, this, [this]() {
        if (CallManager::instance().hasActiveCall()) {
            if (m_micSource) {
                const bool wanted = m_micTestWanted;
                stopMicTest();
                m_micTestWanted = wanted;
            }
        } else if (m_micTestWanted && !m_micSource) {
            startMicTest();
        }
    });

    LOG_INFO("Audio device manager initialized");
}

int AudioDeviceManager::systemDefaultDeviceIndex(bool isCapture) const
{
#ifdef Q_OS_MACOS
    AudioObjectPropertyAddress addr = {
        isCapture ? kAudioHardwarePropertyDefaultInputDevice
                  : kAudioHardwarePropertyDefaultOutputDevice,
        kAudioObjectPropertyScopeGlobal,
        kAudioObjectPropertyElementMain
    };
    AudioDeviceID devId = kAudioObjectUnknown;
    UInt32 size = sizeof(devId);
    if (AudioObjectGetPropertyData(kAudioObjectSystemObject, &addr, 0, nullptr, &size, &devId) != noErr
        || devId == kAudioObjectUnknown) {
        return -1;
    }

    CFStringRef nameRef = nullptr;
    size = sizeof(nameRef);
    AudioObjectPropertyAddress nameAddr = {
        kAudioObjectPropertyName, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain
    };
    if (AudioObjectGetPropertyData(devId, &nameAddr, 0, nullptr, &size, &nameRef) != noErr || !nameRef) {
        return -1;
    }
    const QString name = QString::fromCFString(nameRef);
    CFRelease(nameRef);

    // 按名称 + 方向匹配（同一 USB 设备在 PJSIP 中会拆成输入/输出两项，同名）
    try {
        pjsua2::AudioDevInfoVector2 devs = pjsua2::Endpoint::instance().audDevManager().enumDev2();
        for (unsigned i = 0; i < devs.size(); ++i) {
            const bool dirOk = isCapture ? devs[i].inputCount > 0 : devs[i].outputCount > 0;
            if (dirOk && QString::fromStdString(devs[i].name) == name)
                return static_cast<int>(i);
        }
    } catch (...) {}
#else
    Q_UNUSED(isCapture)
#endif
    return -1;
}

void AudioDeviceManager::applySoundDevices(int capturePjsipIdx, int playbackPjsipIdx)
{
    m_currentCaptureDevice = capturePjsipIdx;
    m_currentPlaybackDevice = playbackPjsipIdx;
    // 同时记下设备名：设备列表变化后索引会错位，恢复时按名称重新解析
    m_captureDeviceName = deviceNameAt(capturePjsipIdx);
    m_playbackDeviceName = deviceNameAt(playbackPjsipIdx);

    pjsua_snd_dev_param param;
    pjsua_snd_dev_param_default(&param);
    param.capture_dev = capturePjsipIdx;
    param.playback_dev = playbackPjsipIdx;
    // 声卡未打开（无通话）时只记录设备，不立即打开：避免空闲时占用麦克风/扬声器
    param.mode = pjsua_snd_is_active() ? 0 : PJSUA_SND_DEV_NO_IMMEDIATE_OPEN;

    pj_status_t status = pjsua_set_snd_dev2(&param);
    if (status != PJ_SUCCESS) {
        LOG_WARNING("pjsua_set_snd_dev2 failed: " + QString::number(status));
    }
    LOG_INFO("Sound devices set - Capture: " + QString::number(capturePjsipIdx)
             + ", Playback: " + QString::number(playbackPjsipIdx)
             + (param.mode ? " (deferred until next call)" : ""));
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

        for (unsigned i = 0; i < captureDevs.size(); ++i) {
            LOG_INFO("  PJSIP[" + QString::number(i) + "] " + QString::fromStdString(captureDevs[i].name)
                     + " in=" + QString::number(captureDevs[i].inputCount)
                     + " out=" + QString::number(captureDevs[i].outputCount));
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

QString AudioDeviceManager::deviceNameAt(int pjsipIndex) const
{
    if (pjsipIndex < 0) {
        return QString();  // -1/-2 是 PJSIP 的"默认设备"占位，本身没有名字
    }
    try {
        pjsua2::AudioDevInfoVector2 devs =
            pjsua2::Endpoint::instance().audDevManager().enumDev2();
        if (pjsipIndex < static_cast<int>(devs.size())) {
            return QString::fromStdString(devs[pjsipIndex].name);
        }
    } catch (...) {}
    return QString();
}

int AudioDeviceManager::deviceIndexForName(const QString& name, bool isCapture) const
{
    if (name.isEmpty()) {
        return -1;
    }
    try {
        pjsua2::AudioDevInfoVector2 devs =
            pjsua2::Endpoint::instance().audDevManager().enumDev2();
        for (unsigned i = 0; i < devs.size(); ++i) {
            // 同一物理设备在 PJSIP 中会拆成同名的输入项和输出项，必须按方向区分
            const bool dirOk = isCapture ? devs[i].inputCount > 0 : devs[i].outputCount > 0;
            if (dirOk && QString::fromStdString(devs[i].name) == name) {
                return static_cast<int>(i);
            }
        }
    } catch (...) {}
    return -1;
}

bool AudioDeviceManager::recoverSoundDevices(bool force)
{
    if (!SipEndpoint::instance().isInitialized() || pjsua_get_state() < PJSUA_STATE_RUNNING) {
        return false;
    }

    const QString prevCaptureName = m_captureDeviceName;
    const QString prevPlaybackName = m_playbackDeviceName;
    const QString prevRingerName = m_ringerDeviceName;

    try {
        // 让 PJSIP 重新枚举系统声卡（不影响正在进行的音频流）
        pjsua2::Endpoint::instance().audDevManager().refreshDevs();
    } catch (const pjsua2::Error& err) {
        LOG_ERROR("Failed to refresh audio devices: " + QString::fromStdString(err.reason));
        return false;
    }

    refreshDevices();  // 重建 UI 设备列表（内部会 emit devicesChanged）

    // 依次回退：用户原先选的设备（按名称） -> 系统默认设备 -> PJSIP 默认设备
    int cap = deviceIndexForName(prevCaptureName, true);
    if (cap < 0) {
        cap = systemDefaultDeviceIndex(true);
    }
    int pb = deviceIndexForName(prevPlaybackName, false);
    if (pb < 0) {
        pb = systemDefaultDeviceIndex(false);
    }
    if (cap < 0) {
        cap = PJMEDIA_AUD_DEFAULT_CAPTURE_DEV;
    }
    if (pb < 0) {
        pb = PJMEDIA_AUD_DEFAULT_PLAYBACK_DEV;
    }

    // 设备没变就不要重新下发：通话中重开声卡会造成一次声音中断
    const bool unchanged = (cap == m_currentCaptureDevice && pb == m_currentPlaybackDevice
                            && deviceNameAt(cap) == prevCaptureName
                            && deviceNameAt(pb) == prevPlaybackName);
    if (unchanged && !force) {
        LOG_INFO("Audio devices unchanged after refresh, keeping current selection");
        return true;
    }

    applySoundDevices(cap, pb);

    // 铃声设备同样按名称还原，原设备已消失则跟随播放设备
    int ringer = deviceIndexForName(prevRingerName, false);
    if (ringer < 0) {
        ringer = pb;
    }
    m_currentRingerDevice = ringer;
    m_ringerDeviceName = deviceNameAt(ringer);

    LOG_INFO("Sound devices recovered - Capture: " + QString::number(cap)
             + " (" + m_captureDeviceName + "), Playback: " + QString::number(pb)
             + " (" + m_playbackDeviceName + ")");

    emit currentDeviceChanged();
    emit devicesChanged();
    return true;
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
    const int pjsipIndex = comboIndexToDeviceIndex(comboIndex, true);
    applySoundDevices(pjsipIndex, m_currentPlaybackDevice);
    emit currentDeviceChanged();

    // 麦克风测试进行中：切到新麦克风
    if (m_micSource) {
        stopMicTest();
        startMicTest();
    }
}

void AudioDeviceManager::setPlaybackDevice(int comboIndex)
{
    // 只切换本应用的播放设备，不改动 macOS 系统默认输出设备（否则会连带切换其他应用）
    const int pjsipIndex = comboIndexToDeviceIndex(comboIndex, false);
    applySoundDevices(m_currentCaptureDevice, pjsipIndex);
    emit currentDeviceChanged();
}

void AudioDeviceManager::setRingerDevice(int comboIndex)
{
    m_currentRingerDevice = comboIndexToDeviceIndex(comboIndex, false);
    m_ringerDeviceName = deviceNameAt(m_currentRingerDevice);
    LOG_INFO("Ringer device set to PJSIP index: " + QString::number(m_currentRingerDevice));
}

void AudioDeviceManager::setSoundDevices(int captureComboIndex, int playbackComboIndex)
{
    applySoundDevices(comboIndexToDeviceIndex(captureComboIndex, true),
                      comboIndexToDeviceIndex(playbackComboIndex, false));
    emit currentDeviceChanged();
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
        // 必须带 PJMEDIA_ECHO_USE_SW_ECHO：options 为 0 时 macOS 会改用系统 VoiceProcessingIO，
        // 导致其他应用音量被压低（与 SipEndpoint 初始化时的 ecOptions 保持一致）
        unsigned tail_ms = enabled ? 200 : 0;
        pj_status_t status = pjsua_set_ec(tail_ms, PJMEDIA_ECHO_USE_SW_ECHO
                                                 | PJMEDIA_ECHO_USE_NOISE_SUPPRESSOR
                                                 | PJMEDIA_ECHO_USE_GAIN_CONTROLLER);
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
        // 不主动打开声卡，避免影响其他音频应用；空闲时采集电平由麦克风测试提供
        if (!pjsua_snd_is_active()) {
            if (!m_micSource)
                setCaptureLevel(0);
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

    setCaptureLevel(captureLevel);
    if (m_playbackLevel != playbackLevel) {
        m_playbackLevel = playbackLevel;
        emit playbackLevelChanged();
    }
}

void AudioDeviceManager::setCaptureLevel(int level)
{
    if (m_captureLevel != level) {
        m_captureLevel = level;
        emit captureLevelChanged();
    }
}

// ─── 麦克风测试（未通话时用 Qt Multimedia 直接采集所选麦克风）──────────────────
// 不经过 PJSIP：只打开输入设备、不打开扬声器，也不涉及 VoiceProcessingIO，
// 因此不会压低其他应用的音量

void AudioDeviceManager::startMicTest()
{
    m_micTestWanted = true;
    if (m_micSource || CallManager::instance().hasActiveCall())
        return;  // 已在测试 / 通话中由 PJSIP 提供电平

    // 按设备名找到对应的 Qt 输入设备，找不到则用系统默认输入
    QString targetName;
    try {
        pjsua2::AudioDevInfoVector2 devs = pjsua2::Endpoint::instance().audDevManager().enumDev2();
        if (m_currentCaptureDevice >= 0 && m_currentCaptureDevice < static_cast<int>(devs.size()))
            targetName = QString::fromStdString(devs[m_currentCaptureDevice].name);
    } catch (...) {}

    QAudioDevice device = QMediaDevices::defaultAudioInput();
    for (const QAudioDevice& d : QMediaDevices::audioInputs()) {
        if (d.description() == targetName) {
            device = d;
            break;
        }
    }
    if (device.isNull()) {
        LOG_WARNING("Mic test: no audio input device");
        return;
    }

    QAudioFormat format;
    format.setSampleRate(16000);
    format.setChannelCount(1);
    format.setSampleFormat(QAudioFormat::Int16);
    if (!device.isFormatSupported(format))
        format = device.preferredFormat();

    m_micSource = new QAudioSource(device, format, this);
    m_micSource->setBufferSize(format.bytesForDuration(100 * 1000));
    m_micIO = m_micSource->start();
    if (!m_micIO) {
        LOG_WARNING("Mic test: failed to start capture on " + device.description());
        delete m_micSource;
        m_micSource = nullptr;
        return;
    }
    connect(m_micIO, &QIODevice::readyRead, this, &AudioDeviceManager::onMicDataReady);
    LOG_INFO("Mic test started on: " + device.description());
}

void AudioDeviceManager::stopMicTest()
{
    m_micTestWanted = false;
    if (!m_micSource)
        return;
    m_micSource->stop();
    m_micSource->deleteLater();
    m_micSource = nullptr;
    m_micIO = nullptr;
    setCaptureLevel(0);
    LOG_INFO("Mic test stopped");
}

void AudioDeviceManager::onMicDataReady()
{
    if (!m_micIO || !m_micSource)
        return;
    const QByteArray data = m_micIO->readAll();
    const QAudioFormat fmt = m_micSource->format();
    const int bytesPerSample = fmt.bytesPerSample();
    if (data.isEmpty() || bytesPerSample <= 0)
        return;

    // 取本批数据的峰值（归一化到 0~1）
    float peak = 0.0f;
    const int count = data.size() / bytesPerSample;
    const char* ptr = data.constData();
    for (int i = 0; i < count; ++i, ptr += bytesPerSample) {
        float v = 0.0f;
        switch (fmt.sampleFormat()) {
        case QAudioFormat::Int16: v = qFromLittleEndian<qint16>(ptr) / 32768.0f; break;
        case QAudioFormat::Int32: v = qFromLittleEndian<qint32>(ptr) / 2147483648.0f; break;
        case QAudioFormat::Float: v = qFromLittleEndian<float>(ptr); break;
        case QAudioFormat::UInt8: v = (static_cast<quint8>(*ptr) - 128) / 128.0f; break;
        default: break;
        }
        peak = qMax(peak, std::fabs(v));
    }

    // 按分贝映射到 0-100（-60dB → 0，0dB → 100），说话时电平变化更直观
    const float db = peak > 0.0f ? 20.0f * std::log10(peak) : -60.0f;
    const int level = qBound(0, int((db + 60.0f) / 60.0f * 100.0f), 100);
    // 快起慢落，避免电平表闪烁
    setCaptureLevel(level >= m_captureLevel ? level : qMax(level, m_captureLevel - 6));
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
