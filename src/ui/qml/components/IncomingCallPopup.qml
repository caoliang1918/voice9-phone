import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Window
import QtMultimedia

// 来电弹窗：屏幕右下角置顶小窗，振铃时自动弹出，提供接听/挂断按钮。
// 独立于主窗口，主窗口最小化或未打开时也能提示来电。
Window {
    id: popupWindow
    flags: Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint
    color: "transparent"
    width: 320
    height: 148
    x: Screen.desktopAvailableWidth - width - 16
    y: Screen.desktopAvailableHeight - height - 16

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
            console.log("[IncomingCallPopup] isRinging changed:", callManager.isRinging)
            if (callManager.isRinging) {
                // macOS 上应用不在前台时窗口不会自动显示，需显式 show 并激活
                popupWindow.show()
                popupWindow.requestActivate()
                ringSound.play()
            } else {
                popupWindow.hide()
                ringSound.stop()
            }
        }
    }

    Component.onCompleted: {
        console.log("[IncomingCallPopup] created, ringing =", callManager.isRinging)
        if (callManager.isRinging) {
            popupWindow.show()
            popupWindow.requestActivate()
            ringSound.play()
        }
    }

    // 卡片背景（圆角）
    Rectangle {
        anchors.fill: parent
        radius: 12
        color: "#2C3E50"
        border.color: "#3D566E"
        border.width: 1

        Column {
            anchors.fill: parent
            anchors.margins: 16
            spacing: 12

            // 来电信息：图标 + 主叫名称/号码
            Row {
                spacing: 12

                Rectangle {
                    width: 44
                    height: 44
                    radius: 22
                    color: "#27AE60"

                    Label {
                        anchors.centerIn: parent
                        text: "\u260E"
                        font.pixelSize: 20
                        color: "white"
                    }
                }

                Column {
                    width: 232
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 2

                    Label {
                        text: "来电"
                        color: "#27AE60"
                        font.pixelSize: 12
                    }
                    Label {
                        text: callManager.remoteName !== ""
                              ? callManager.remoteName
                              : callManager.remoteNumber
                        color: "white"
                        font.pixelSize: 16
                        font.bold: true
                        elide: Text.ElideRight
                        width: parent.width
                    }
                    Label {
                        text: callManager.remoteName !== ""
                              ? callManager.remoteNumber
                              : ""
                        color: "#95A5A6"
                        font.pixelSize: 12
                        elide: Text.ElideRight
                        width: parent.width
                        visible: text !== ""
                        height: visible ? implicitHeight : 0
                    }
                }
            }

            // 接听 / 挂断按钮（横向排列）
            Row {
                spacing: 16
                anchors.horizontalCenter: parent.horizontalCenter

                RoundButton {
                    width: 44
                    height: 44
                    text: "\u2713"
                    font.pixelSize: 18
                    Material.background: "#27AE60"
                    Material.foreground: "white"
                    onClicked: {
                        ringSound.stop()
                        callManager.answerCall()
                    }
                }
                RoundButton {
                    width: 44
                    height: 44
                    text: "\u2715"
                    font.pixelSize: 18
                    Material.background: "#E74C3C"
                    Material.foreground: "white"
                    onClicked: {
                        ringSound.stop()
                        callManager.hangupCall()
                    }
                }
            }
        }
    }
}
