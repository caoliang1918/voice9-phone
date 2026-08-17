import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtMultimedia
import Voice9Phone

// 通话界面覆盖层
Rectangle {
    id: callView
    color: "#1A1A2E"

    property bool isIncoming: callManager.isIncoming
    property string remoteNumber: callManager.remoteNumber
    property string remoteName: callManager.remoteName
    property int duration: callManager.callDuration
    property string stateText: callManager.callStateText

    // 来电铃声：振铃时循环播放，接听/挂断/对方取消后立即停止
    SoundEffect {
        id: ringSound
        source: "qrc:/sounds/ring.wav"
        loops: SoundEffect.Infinite
        volume: 0.8
    }

    Connections {
        target: callManager

        function onIsRingingChanged() {
            if (callManager.isRinging) {
                ringSound.play()
            } else {
                ringSound.stop()
            }
        }
    }

    Component.onCompleted: {
        if (callManager.isRinging) {
            ringSound.play()
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 0

        // 顶部：通话状态
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: 60

            Label {
                anchors.centerIn: parent
                text: stateText
                font.pixelSize: 16
                color: "#BDC3C7"
            }
        }

        // 中间：来电/通话信息
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            ColumnLayout {
                anchors.centerIn: parent
                spacing: 16

                // 远端号码/名称
                Label {
                    text: remoteName !== "" ? remoteName : remoteNumber
                    font.pixelSize: 32
                    font.bold: true
                    color: "white"
                    Layout.alignment: Qt.AlignHCenter
                }

                // 号码
                Label {
                    text: remoteNumber
                    font.pixelSize: 18
                    color: "#95A5A6"
                    Layout.alignment: Qt.AlignHCenter
                    visible: remoteName !== "" && remoteName !== remoteNumber
                }

                // 通话时长
                Label {
                    text: formatDuration(duration)
                    font.pixelSize: 20
                    color: "#2ECC71"
                    Layout.alignment: Qt.AlignHCenter
                    visible: callManager.hasActiveCall && (!isIncoming || duration > 0)
                }

                // 自动应答倒计时
                Label {
                    text: "自动应答中... " + callManager.autoAnswerCountdown + "s"
                    font.pixelSize: 14
                    color: "#F39C12"
                    Layout.alignment: Qt.AlignHCenter
                    visible: callManager.autoAnswering
                }
            }
        }

        // 底部：操作按钮
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: 160

            // 来电时的按钮
            RowLayout {
                anchors.centerIn: parent
                spacing: 60
                visible: callManager.isRinging

                // 拒绝
                RoundButton {
                    Layout.preferredWidth: 72
                    Layout.preferredHeight: 72
                    text: "\u2715"
                    font.pixelSize: 28
                    Material.background: "#E74C3C"

                    onClicked: {
                        callManager.hangupCall()
                    }
                }

                // 接听
                RoundButton {
                    Layout.preferredWidth: 72
                    Layout.preferredHeight: 72
                    text: "\u260E"
                    font.pixelSize: 28
                    Material.background: "#2ECC71"

                    onClicked: {
                        callManager.answerCall()
                    }
                }
            }

            // 通话中的按钮
            ColumnLayout {
                anchors.centerIn: parent
                spacing: 20
                visible: !callManager.isRinging

                // 第一行按钮
                RowLayout {
                    Layout.alignment: Qt.AlignHCenter
                    spacing: 30

                    // 静音
                    CallActionButton {
                        iconText: mediaController.audioMuted ? "\u{1F507}" : "\u{1F50A}"
                        label: "静音"
                        active: mediaController.audioMuted
                        onClicked: mediaController.toggleAudioMute()
                    }

                    // 保持
                    CallActionButton {
                        iconText: "\u23F8"
                        label: mediaController.onHold ? "恢复" : "保持"
                        active: mediaController.onHold
                        onClicked: mediaController.toggleHold()
                    }

                    // 视频静音
                    CallActionButton {
                        iconText: "\u{1F4F9}"
                        label: "视频"
                        active: mediaController.videoMuted
                        onClicked: mediaController.toggleVideoMute()
                    }
                }

                // 第二行按钮
                RowLayout {
                    Layout.alignment: Qt.AlignHCenter
                    spacing: 30

                    // 转接
                    CallActionButton {
                        iconText: "\u2192"
                        label: "转接"
                        onClicked: transferDialog.open()
                    }

                    // DTMF 键盘
                    CallActionButton {
                        iconText: "\u260E"
                        label: "键盘"
                        onClicked: dtmfDialog.open()
                    }

                    // 挂断
                    RoundButton {
                        Layout.preferredWidth: 64
                        Layout.preferredHeight: 64
                        text: "\u2715"
                        font.pixelSize: 24
                        Material.background: "#E74C3C"

                        onClicked: {
                            callManager.hangupCall()
                        }
                    }
                }
            }
        }
    }

    // 转接对话框
    Dialog {
        id: transferDialog
        title: "通话转接"
        anchors.centerIn: parent
        modal: true
        standardButtons: Dialog.Ok | Dialog.Cancel

        width: 350

        TextField {
            id: transferNumber
            width: parent.width
            placeholderText: "输入转接号码"
            inputMethodHints: Qt.ImhDigitsOnly
        }

        onAccepted: {
            if (transferNumber.text.length > 0) {
                callManager.transferCall(transferNumber.text)
            }
        }
    }

    // DTMF 对话框
    Dialog {
        id: dtmfDialog
        title: "发送 DTMF"
        anchors.centerIn: parent
        modal: true
        standardButtons: Dialog.Close

        width: 350

        ColumnLayout {
            anchors.fill: parent
            spacing: 10

            TextField {
                id: dtmfField
                Layout.fillWidth: true
                placeholderText: "输入 DTMF 数字"
                inputMethodHints: Qt.ImhDigitsOnly
            }

            Button {
                text: "发送"
                Layout.alignment: Qt.AlignHCenter
                onClicked: {
                    if (dtmfField.text.length > 0) {
                        callManager.sendDtmf(dtmfField.text)
                        dtmfField.text = ""
                    }
                }
            }
        }
    }

    function formatDuration(seconds) {
        var mins = Math.floor(seconds / 60)
        var secs = seconds % 60
        return (mins < 10 ? "0" : "") + mins + ":" + (secs < 10 ? "0" : "") + secs
    }
}
