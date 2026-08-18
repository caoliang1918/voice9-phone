import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Voice9Phone

// 通话界面覆盖层
// 参考 linphone 通话中界面设计
Rectangle {
    id: callView
    color: "#7A8B99"

    property bool isIncoming: callManager.isIncoming
    property string remoteNumber: callManager.remoteNumber
    property string remoteName: callManager.remoteName
    property int duration: callManager.callDuration
    property string stateText: callManager.callStateText

    // 来电铃声已移至 IncomingCallPopup（右下角弹窗）统一播放

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // 顶部栏
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: 80

            // 左侧功能按钮
            Row {
                anchors.left: parent.left
                anchors.top: parent.top
                anchors.margins: 16
                spacing: 12

                // 通话信息
                Rectangle {
                    width: 44
                    height: 44
                    radius: 22
                    color: "#6B7D8B"

                    Canvas {
                        anchors.centerIn: parent
                        width: 22
                        height: 22

                        onPaint: {
                            var ctx = getContext("2d")
                            ctx.reset()
                            ctx.strokeStyle = "#FFFFFF"
                            ctx.lineWidth = 2
                            ctx.lineCap = "round"
                            ctx.lineJoin = "round"
                            // 听筒
                            ctx.beginPath()
                            ctx.moveTo(5, 16)
                            ctx.quadraticCurveTo(5, 5, 16, 5)
                            ctx.stroke()
                            ctx.beginPath()
                            ctx.moveTo(5, 16)
                            ctx.lineTo(3, 18)
                            ctx.stroke()
                            ctx.beginPath()
                            ctx.moveTo(16, 5)
                            ctx.lineTo(18, 3)
                            ctx.stroke()
                            // 三条横线
                            ctx.beginPath()
                            ctx.moveTo(14, 10)
                            ctx.lineTo(19, 10)
                            ctx.stroke()
                            ctx.beginPath()
                            ctx.moveTo(14, 14)
                            ctx.lineTo(19, 14)
                            ctx.stroke()
                            ctx.beginPath()
                            ctx.moveTo(14, 18)
                            ctx.lineTo(19, 18)
                            ctx.stroke()
                        }
                    }

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                    }
                }

                // 键盘
                Rectangle {
                    width: 44
                    height: 44
                    radius: 22
                    color: "#6B7D8B"

                    Canvas {
                        anchors.centerIn: parent
                        width: 22
                        height: 22

                        onPaint: {
                            var ctx = getContext("2d")
                            ctx.reset()
                            ctx.fillStyle = "#FFFFFF"
                            // 3x3 点阵
                            for (var row = 0; row < 3; row++) {
                                for (var col = 0; col < 3; col++) {
                                    ctx.beginPath()
                                    ctx.arc(5 + col * 6, 5 + row * 6, 1.5, 0, Math.PI * 2)
                                    ctx.fill()
                                }
                            }
                        }
                    }

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: dtmfDialog.open()
                    }
                }

                // 信号
                Rectangle {
                    width: 44
                    height: 44
                    radius: 22
                    color: "#6B7D8B"

                    Canvas {
                        anchors.centerIn: parent
                        width: 22
                        height: 22

                        onPaint: {
                            var ctx = getContext("2d")
                            ctx.reset()
                            ctx.fillStyle = "#FFFFFF"
                            // 信号柱
                            ctx.fillRect(3, 14, 3, 6)
                            ctx.fillRect(8, 10, 3, 10)
                            ctx.fillRect(13, 6, 3, 14)
                            ctx.fillRect(18, 2, 3, 18)
                        }
                    }

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                    }
                }
            }

            // 中间：时长 + SIP URI
            ColumnLayout {
                anchors.centerIn: parent
                spacing: 4

                Label {
                    text: formatDuration(duration)
                    font.pixelSize: 22
                    color: "#FFFFFF"
                    Layout.alignment: Qt.AlignHCenter
                    visible: callManager.hasActiveCall && (!isIncoming || duration > 0)
                }

                Label {
                    text: {
                        var num = callManager.remoteNumber
                        if (num === "") return ""
                        return "sip:" + num + "@81.71.143.162"
                    }
                    font.pixelSize: 14
                    color: "#E0E0E0"
                    Layout.alignment: Qt.AlignHCenter
                    visible: text !== ""
                }
            }
        }

        // 中间：头像区域
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            Rectangle {
                anchors.centerIn: parent
                width: parent.width - 40
                height: parent.height - 40
                radius: 16
                color: "#9BA5AD"

                // 头像圆圈
                Rectangle {
                    anchors.centerIn: parent
                    width: Math.min(parent.width, parent.height) * 0.5
                    height: width
                    radius: width / 2
                    color: "#7A8B99"

                    // 人物剪影
                    Item {
                        anchors.centerIn: parent
                        width: parent.width * 0.5
                        height: parent.height * 0.5

                        // 头
                        Rectangle {
                            anchors.horizontalCenter: parent.horizontalCenter
                            y: parent.height * 0.05
                            width: parent.width * 0.35
                            height: width
                            radius: width / 2
                            color: "#FFFFFF"
                        }
                        // 肩
                        Rectangle {
                            anchors.horizontalCenter: parent.horizontalCenter
                            anchors.bottom: parent.bottom
                            width: parent.width * 0.6
                            height: parent.height * 0.35
                            radius: width / 2
                            color: "#FFFFFF"
                        }
                    }
                }
            }
        }

        // 底部：操作按钮
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: 100

            // 来电时的按钮
            RowLayout {
                anchors.centerIn: parent
                spacing: 60
                visible: callManager.isRinging

                // 接听
                Item {
                    Layout.preferredWidth: 72
                    Layout.preferredHeight: 72

                    Rectangle {
                        anchors.centerIn: parent
                        width: 68
                        height: 68
                        radius: 34
                        color: "#2ECC71"
                    }

                    Image {
                        anchors.centerIn: parent
                        source: "qrc:/icons/icon_answer.png"
                        width: 36
                        height: 36
                        fillMode: Image.PreserveAspectFit
                    }

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: callManager.answerCall()
                    }
                }

                // 拒绝
                Item {
                    Layout.preferredWidth: 72
                    Layout.preferredHeight: 72

                    Rectangle {
                        anchors.centerIn: parent
                        width: 68
                        height: 68
                        radius: 34
                        color: "#E74C3C"
                    }

                    Image {
                        anchors.centerIn: parent
                        source: "qrc:/icons/icon_hangup.png"
                        width: 36
                        height: 36
                        fillMode: Image.PreserveAspectFit
                    }

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: callManager.hangupCall()
                    }
                }
            }

            // 通话中的按钮
            Row {
                anchors.centerIn: parent
                spacing: 16
                visible: !callManager.isRinging

                // 麦克风
                Rectangle {
                    width: 52
                    height: 52
                    radius: 26
                    color: mediaController.audioMuted ? "#E74C3C" : "#5A6B78"

                    Canvas {
                        anchors.centerIn: parent
                        width: 24
                        height: 24

                        onPaint: {
                            var ctx = getContext("2d")
                            ctx.reset()
                            ctx.strokeStyle = "#FFFFFF"
                            ctx.lineWidth = 2
                            ctx.lineCap = "round"
                            // 麦克风
                            ctx.beginPath()
                            ctx.arc(12, 8, 5, Math.PI, 0, false)
                            ctx.stroke()
                            ctx.beginPath()
                            ctx.moveTo(7, 8)
                            ctx.lineTo(7, 13)
                            ctx.quadraticCurveTo(7, 18, 12, 18)
                            ctx.quadraticCurveTo(17, 18, 17, 13)
                            ctx.lineTo(17, 8)
                            ctx.stroke()
                            ctx.beginPath()
                            ctx.moveTo(12, 18)
                            ctx.lineTo(12, 22)
                            ctx.stroke()
                        }
                    }

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: mediaController.toggleAudioMute()
                    }
                }

                // 分隔线
                Rectangle {
                    width: 3
                    height: 40
                    color: "#6B7D8B"
                    anchors.verticalCenter: parent.verticalCenter
                }

                // 扬声器
                Rectangle {
                    width: 52
                    height: 52
                    radius: 26
                    color: "#5A6B78"

                    Canvas {
                        anchors.centerIn: parent
                        width: 24
                        height: 24

                        onPaint: {
                            var ctx = getContext("2d")
                            ctx.reset()
                            ctx.strokeStyle = "#FFFFFF"
                            ctx.lineWidth = 2
                            ctx.lineCap = "round"
                            ctx.lineJoin = "round"
                            // 扬声器
                            ctx.beginPath()
                            ctx.moveTo(6, 9)
                            ctx.lineTo(10, 9)
                            ctx.lineTo(15, 5)
                            ctx.lineTo(15, 19)
                            ctx.lineTo(10, 15)
                            ctx.lineTo(6, 15)
                            ctx.closePath()
                            ctx.stroke()
                            // 声波
                            ctx.beginPath()
                            ctx.arc(17, 12, 4, -Math.PI/3, Math.PI/3, false)
                            ctx.stroke()
                        }
                    }

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                    }
                }

                // 视频
                Rectangle {
                    width: 52
                    height: 52
                    radius: 26
                    color: mediaController.videoMuted ? "#E74C3C" : "#5A6B78"

                    Canvas {
                        anchors.centerIn: parent
                        width: 24
                        height: 24

                        onPaint: {
                            var ctx = getContext("2d")
                            ctx.reset()
                            ctx.strokeStyle = "#FFFFFF"
                            ctx.lineWidth = 2
                            ctx.lineCap = "round"
                            ctx.lineJoin = "round"
                            // 摄像机
                            ctx.beginPath()
                            ctx.rect(4, 7, 12, 10)
                            ctx.stroke()
                            ctx.beginPath()
                            ctx.moveTo(16, 9)
                            ctx.lineTo(21, 6)
                            ctx.lineTo(21, 18)
                            ctx.lineTo(16, 15)
                            ctx.closePath()
                            ctx.stroke()
                            // 斜线（禁用）
                            if (mediaController.videoMuted) {
                                ctx.beginPath()
                                ctx.moveTo(4, 4)
                                ctx.lineTo(20, 20)
                                ctx.stroke()
                            }
                        }
                    }

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: mediaController.toggleVideoMute()
                    }
                }

                // 保持
                Rectangle {
                    width: 52
                    height: 52
                    radius: 26
                    color: mediaController.onHold ? "#F39C12" : "#5A6B78"

                    Canvas {
                        anchors.centerIn: parent
                        width: 24
                        height: 24

                        onPaint: {
                            var ctx = getContext("2d")
                            ctx.reset()
                            ctx.fillStyle = "#FFFFFF"
                            // 暂停符号
                            ctx.fillRect(7, 6, 3, 12)
                            ctx.fillRect(14, 6, 3, 12)
                        }
                    }

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: mediaController.toggleHold()
                    }
                }

                // 挂断
                Rectangle {
                    width: 52
                    height: 52
                    radius: 26
                    color: "#E74C3C"

                    Image {
                        anchors.centerIn: parent
                        source: "qrc:/icons/icon_hangup.png"
                        width: 28
                        height: 28
                        fillMode: Image.PreserveAspectFit
                    }

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: callManager.hangupCall()
                    }
                }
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
