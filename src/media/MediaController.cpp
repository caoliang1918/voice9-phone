#include "MediaController.h"
#include "sip/CallManager.h"
#include "utils/Logger.h"

MediaController::MediaController(QObject* parent)
    : QObject(parent)
{
    // SIP 通话状态变化时通知 QML 刷新 hold 按钮（onHold 读取 SipCall 真实状态）
    QObject::connect(&CallManager::instance(), &CallManager::callStateChanged,
                     this, &MediaController::onHoldChanged);
    // 活跃通话切换（新拨/新来电/挂断切空/转接切换）时同步静音标志，
    // 避免上一通的静音残留到下一通
    QObject::connect(&CallManager::instance(), &CallManager::activeCallChanged,
                     this, &MediaController::syncMuteStatesToActiveCall);
}

MediaController::~MediaController() = default;

bool MediaController::onHold() const
{
    // 直接读取 SipCall 的真实保持状态，避免与 SIP 信令不同步
    return CallManager::instance().isOnHold();
}

MediaController& MediaController::instance()
{
    static MediaController inst;
    return inst;
}

void MediaController::setAudioMuted(bool muted)
{
    if (m_audioMuted != muted) {
        m_audioMuted = muted;
        CallManager::instance().muteAudio(muted);
        emit audioMutedChanged();
    }
}

void MediaController::setSpeakerMuted(bool muted)
{
    if (m_speakerMuted != muted) {
        m_speakerMuted = muted;
        CallManager::instance().muteSpeaker(muted);
        emit speakerMutedChanged();
    }
}

void MediaController::setVideoMuted(bool muted)
{
    if (m_videoMuted != muted) {
        m_videoMuted = muted;
        CallManager::instance().muteVideo(muted);
        emit videoMutedChanged();
    }
}

void MediaController::setOnHold(bool hold)
{
    // 不再维护独立的 m_onHold 标志（会与 SIP 实际状态不同步），
    // 直接根据目标状态调用 hold/resume，UI 通过 callManager.isOnHold()
    // 读取 SipCall 的真实状态。
    if (hold) {
        CallManager::instance().holdCall();
    } else {
        CallManager::instance().resumeCall();
    }
    emit onHoldChanged();
}

void MediaController::toggleAudioMute()
{
    setAudioMuted(!m_audioMuted);
}

void MediaController::toggleSpeakerMute()
{
    setSpeakerMuted(!m_speakerMuted);
}

void MediaController::toggleVideoMute()
{
    setVideoMuted(!m_videoMuted);
}

void MediaController::toggleHold()
{
    setOnHold(!onHold());
}

void MediaController::syncMuteStatesToActiveCall()
{
    // 音频/视频静音读取新活跃 SipCall 的真实状态（新通话默认 false）；
    // 扬声器没有每通状态，新活跃通话一律视为未静音。
    // 只在值确实变化时更新并发信号，避免无谓的 QML 刷新。
    const bool audio = CallManager::instance().isAudioMuted();
    const bool video = CallManager::instance().isVideoMuted();
    const bool speaker = false;
    if (m_audioMuted != audio) {
        m_audioMuted = audio;
        emit audioMutedChanged();
    }
    if (m_videoMuted != video) {
        m_videoMuted = video;
        emit videoMutedChanged();
    }
    if (m_speakerMuted != speaker) {
        m_speakerMuted = speaker;
        emit speakerMutedChanged();
    }
}
