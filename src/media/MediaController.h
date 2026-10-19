#pragma once

#include <QObject>
#include <QString>

/**
 * @brief 媒体控制器
 *
 * 通话中的媒体流控制，包括保持/恢复和静音。
 * 协调音频和视频设备的操作。
 */
class MediaController : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool audioMuted READ audioMuted WRITE setAudioMuted NOTIFY audioMutedChanged)
    Q_PROPERTY(bool speakerMuted READ speakerMuted WRITE setSpeakerMuted NOTIFY speakerMutedChanged)
    Q_PROPERTY(bool videoMuted READ videoMuted WRITE setVideoMuted NOTIFY videoMutedChanged)
    Q_PROPERTY(bool onHold     READ onHold     WRITE setOnHold     NOTIFY onHoldChanged)

public:
    explicit MediaController(QObject* parent = nullptr);
    ~MediaController() override;

    static MediaController& instance();

    bool audioMuted() const { return m_audioMuted; }
    void setAudioMuted(bool muted);

    bool speakerMuted() const { return m_speakerMuted; }
    void setSpeakerMuted(bool muted);

    bool videoMuted() const { return m_videoMuted; }
    void setVideoMuted(bool muted);

    bool onHold() const;
    void setOnHold(bool hold);

    /**
     * @brief 切换音频静音状态（麦克风：对端听不到本端）
     */
    Q_INVOKABLE void toggleAudioMute();

    /**
     * @brief 切换对端声音静音状态（扬声器：本端听不到对端）
     */
    Q_INVOKABLE void toggleSpeakerMute();

    /**
     * @brief 切换视频静音状态
     */
    Q_INVOKABLE void toggleVideoMute();

    /**
     * @brief 切换保持状态
     */
    Q_INVOKABLE void toggleHold();

signals:
    void audioMutedChanged();
    void speakerMutedChanged();
    void videoMutedChanged();
    void onHoldChanged();

private:
    /**
     * @brief 活跃通话切换时，把全局静音标志同步为新通话的真实状态
     *
     * 静音是“每通电话”的状态：新通话的 SipCall 默认未静音。若不同步，上一通
     * 的静音会残留在本单例里，导致下一通一接通按钮就显示静音（实际未静音）。
     */
    void syncMuteStatesToActiveCall();

    bool m_audioMuted = false;
    bool m_speakerMuted = false;
    bool m_videoMuted = false;
};
