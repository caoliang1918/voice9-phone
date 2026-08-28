#include "MediaController.h"
#include "sip/CallManager.h"
#include "utils/Logger.h"

MediaController::MediaController(QObject* parent)
    : QObject(parent)
{
}

MediaController::~MediaController() = default;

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
    if (m_onHold != hold) {
        m_onHold = hold;
        if (hold) {
            CallManager::instance().holdCall();
        } else {
            CallManager::instance().resumeCall();
        }
        emit onHoldChanged();
    }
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
    setOnHold(!m_onHold);
}
