import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Voice9Phone

// 通话界面覆盖层
// 参考 Linphone 深色通话界面风格：顶部计时、中间头像/联系人、底部圆钮操作区
Rectangle {
    id: callView

    property bool isIncoming: callManager.isIncoming
    property string remoteNumber: callManager.remoteNumber
    property string remoteName: callManager.remoteName
    property int duration: callManager.callDuration
    property string stateText: callManager.callStateText

    // 来电铃声已移至 IncomingCallPopup（右下角弹窗）统一播放

    gradient: Gradient {
        orientation: Qt.Vertical
        GradientStop { position: 0.0; color: "#3A424A" }
        GradientStop { position: 0.35; color: "#2C3239" }
        GradientStop { position: 1.0; color: "#202429" }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // ── 顶部栏：计时徽标 + 辅助按钮 ────────────────────────────────
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: 76

            // 通话计时徽标（居中）
            Rectangle {
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.top: parent.top
                anchors.topMargin: 18
                width: timerText.implicitWidth + 32
                height: 34
                radius: 17
                color: "#26000000"
                visible: callManager.hasActiveCall && callView.duration > 0

                Label {
                    id: timerText
                    anchors.centerIn: parent
                    text: formatDuration(callView.duration)
                    font.pixelSize: 15
                    font.weight: Font.DemiBold
                    font.family: "Menlo"
                    color: "#FFFFFF"
                    font.letterSpacing: 1
                }
            }

            // 右侧辅助按钮
            Row {
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.rightMargin: 16
                anchors.topMargin: 14
                spacing: 10

                // 键盘 (DTMF)
                Item {
                    width: 44
                    height: 44

                    Rectangle {
                        anchors.fill: parent
                        radius: 22
                        color: "#1AFFFFFF"
                    }

                    Canvas {
                        anchors.centerIn: parent
                        width: 20
                        height: 20
                        onPaint: {
                            var ctx = getContext("2d")
                            ctx.reset()
                            ctx.fillStyle = "#FFFFFF"
                            for (var row = 0; row < 3; row++) {
                                for (var col = 0; col < 3; col++) {
                                    ctx.beginPath()
                                    ctx.arc(3 + col * 7, 3 + row * 7, 1.6, 0, Math.PI * 2)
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

                // 更多 (⋯)
                Item {
                    width: 44
                    height: 44

                    Rectangle {
                        anchors.fill: parent
                        radius: 22
                        color: "#1AFFFFFF"
                    }

                    Canvas {
                        anchors.centerIn: parent
                        width: 20
                        height: 20
                        onPaint: {
                            var ctx = getContext("2d")
                            ctx.reset()
                            ctx.fillStyle = "#FFFFFF"
                            ctx.beginPath(); ctx.arc(4, 10, 2, 0, Math.PI * 2); ctx.fill()
                            ctx.beginPath(); ctx.arc(10, 10, 2, 0, Math.PI * 2); ctx.fill()
                            ctx.beginPath(); ctx.arc(16, 10, 2, 0, Math.PI * 2); ctx.fill()
                        }
                    }

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: moreMenu.open()
                    }

                    Menu {
                        id: moreMenu
                        MenuItem {
                            text: "Transfer"
                            onClicked: transferDialog.open()
                        }
                        MenuItem {
                            text: "Send DTMF"
                            onClicked: dtmfDialog.open()
                        }
                    }
                }
            }
        }

        // ── 中间：头像 + 联系人信息 ────────────────────────────────────
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            ColumnLayout {
                anchors.centerIn: parent
                spacing: 14

                // 头像
                Item {
                    Layout.preferredWidth: 150
                    Layout.preferredHeight: 150
                    Layout.alignment: Qt.AlignHCenter

                    // 外圈光环
                    Rectangle {
                        anchors.fill: parent
                        radius: width / 2
                        color: "transparent"
                        border.width: 2
                        border.color: "#33FFFFFF"
                    }

                    // 头像底
                    Rectangle {
                        anchors.fill: parent
                        anchors.margins: 6
                        radius: width / 2
                        color: "#1FFFFFFF"
                    }

                    // 人物剪影
                    Item {
                        anchors.centerIn: parent
                        width: parent.width * 0.52
                        height: parent.height * 0.52

                        Rectangle {
                            anchors.horizontalCenter: parent.horizontalCenter
                            y: parent.height * 0.08
                            width: parent.width * 0.34
                            height: width
                            radius: width / 2
                            color: "#A8B1BA"
                        }
                        Rectangle {
                            anchors.horizontalCenter: parent.horizontalCenter
                            anchors.bottom: parent.bottom
                            width: parent.width * 0.6
                            height: parent.height * 0.34
                            radius: width / 2
                            color: "#A8B1BA"
                        }
                    }
                }

                // 联系人名称
                Label {
                    text: callManager.remoteName !== "" ? callManager.remoteName
                                                        : (callManager.remoteNumber !== "" ? callManager.remoteNumber : "Unknown")
                    font.pixelSize: 26
                    font.weight: Font.Medium
                    color: "#FFFFFF"
                    Layout.alignment: Qt.AlignHCenter
                }

                // 号码 / SIP URI
                Label {
                    text: {
                        var num = callManager.remoteNumber
                        if (num === "") return ""
                        return "sip:" + num + "@81.71.143.162"
                    }
                    font.pixelSize: 13
                    color: "#9AA4AF"
                    Layout.alignment: Qt.AlignHCenter
                }

                // 状态文本
                Label {
                    text: callView.stateText
                    font.pixelSize: 13
                    font.weight: Font.DemiBold
                    color: callManager.hasActiveCall && !callManager.isRinging ? "#4CD9A3" : "#F5C97B"
                    Layout.alignment: Qt.AlignHCenter
                    visible: text !== "" && text !== "Idle"
                }
            }
        }

        // ── 底部：操作区 ────────────────────────────────────────────────
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: 190

            // 来电：接听 / 拒绝
            Row {
                anchors.centerIn: parent
                spacing: 80
                visible: callManager.isRinging

                // 接听
                Column {
                    spacing: 10
                    Item {
                        width: 76
                        height: 76
                        Rectangle {
                            anchors.centerIn: parent
                            width: 72
                            height: 72
                            radius: 36
                            color: "#2ECC71"
                            Rectangle {
                                anchors.fill: parent
                                radius: parent.radius
                                color: "#00000000"
                                border.width: 2
                                border.color: "#33FFFFFF"
                            }
                        }
                        Image {
                            anchors.centerIn: parent
                            source: "qrc:/icons/icon_answer.png"
                            width: 38
                            height: 38
                            fillMode: Image.PreserveAspectFit
                        }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: callManager.answerCall()
                        }
                    }
                    Label {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: "Answer"
                        font.pixelSize: 12
                        color: "#CFD6DC"
                    }
                }

                // 拒绝
                Column {
                    spacing: 10
                    Item {
                        width: 76
                        height: 76
                        Rectangle {
                            anchors.centerIn: parent
                            width: 72
                            height: 72
                            radius: 36
                            color: "#E74C3C"
                            Rectangle {
                                anchors.fill: parent
                                radius: parent.radius
                                color: "#00000000"
                                border.width: 2
                                border.color: "#33FFFFFF"
                            }
                        }
                        Image {
                            anchors.centerIn: parent
                            source: "qrc:/icons/icon_hangup.png"
                            width: 38
                            height: 38
                            fillMode: Image.PreserveAspectFit
                        }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: callManager.hangupCall()
                        }
                    }
                    Label {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: "Decline"
                        font.pixelSize: 12
                        color: "#CFD6DC"
                    }
                }
            }

            // 通话中：麦克风 / 扬声器 / 视频 / 保持 / 挂断
            Column {
                anchors.centerIn: parent
                spacing: 16
                visible: !callManager.isRinging

                Row {
                    anchors.horizontalCenter: parent.horizontalCenter
                    spacing: 34

                    // 麦克风
                    Column {
                        spacing: 8
                        Item {
                            width: 56
                            height: 56
                            Rectangle {
                                anchors.fill: parent
                                radius: 28
                                color: mediaController.audioMuted ? "#E74C3C" : "#1FFFFFFF"
                                border.width: 1
                                border.color: "#22FFFFFF"
                            }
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
                                    ctx.beginPath()
                                    ctx.arc(12, 8, 5, Math.PI, 0, false)
                                    ctx.stroke()
                                    ctx.beginPath()
                                    ctx.moveTo(7, 8); ctx.lineTo(7, 13)
                                    ctx.quadraticCurveTo(7, 18, 12, 18)
                                    ctx.quadraticCurveTo(17, 18, 17, 13)
                                    ctx.lineTo(17, 8)
                                    ctx.stroke()
                                    ctx.beginPath()
                                    ctx.moveTo(12, 18); ctx.lineTo(12, 22)
                                    ctx.stroke()
                                    if (mediaController.audioMuted) {
                                        ctx.beginPath()
                                        ctx.moveTo(3, 3); ctx.lineTo(21, 21)
                                        ctx.stroke()
                                    }
                                }
                            }
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: mediaController.toggleAudioMute()
                            }
                        }
                        Label {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: "Mute"
                            font.pixelSize: 11
                            color: mediaController.audioMuted ? "#E74C3C" : "#A8B1BA"
                        }
                    }

                    // 扬声器
                    Column {
                        spacing: 8
                        Item {
                            width: 56
                            height: 56
                            Rectangle {
                                anchors.fill: parent
                                radius: 28
                                color: "#1FFFFFFF"
                                border.width: 1
                                border.color: "#22FFFFFF"
                            }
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
                                    ctx.beginPath()
                                    ctx.moveTo(6, 9); ctx.lineTo(10, 9)
                                    ctx.lineTo(15, 5); ctx.lineTo(15, 19)
                                    ctx.lineTo(10, 15); ctx.lineTo(6, 15)
                                    ctx.closePath()
                                    ctx.stroke()
                                    ctx.beginPath()
                                    ctx.arc(17, 12, 4, -Math.PI/3, Math.PI/3, false)
                                    ctx.stroke()
                                }
                            }
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: speakerMenu.open()
                            }
                            Menu {
                                id: speakerMenu
                                MenuItem { text: "Speaker" }
                                MenuItem { text: "Earpiece" }
                            }
                        }
                        Label {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: "Speaker"
                            font.pixelSize: 11
                            color: "#A8B1BA"
                        }
                    }

                    // 视频
                    Column {
                        spacing: 8
                        Item {
                            width: 56
                            height: 56
                            Rectangle {
                                anchors.fill: parent
                                radius: 28
                                color: mediaController.videoMuted ? "#E74C3C" : "#1FFFFFFF"
                                border.width: 1
                                border.color: "#22FFFFFF"
                            }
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
                                    ctx.beginPath()
                                    ctx.rect(4, 7, 12, 10)
                                    ctx.stroke()
                                    ctx.beginPath()
                                    ctx.moveTo(16, 9); ctx.lineTo(21, 6)
                                    ctx.lineTo(21, 18); ctx.lineTo(16, 15)
                                    ctx.closePath()
                                    ctx.stroke()
                                    if (mediaController.videoMuted) {
                                        ctx.beginPath()
                                        ctx.moveTo(4, 4); ctx.lineTo(20, 20)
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
                        Label {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: "Video"
                            font.pixelSize: 11
                            color: mediaController.videoMuted ? "#E74C3C" : "#A8B1BA"
                        }
                    }

                    // 保持
                    Column {
                        spacing: 8
                        Item {
                            width: 56
                            height: 56
                            Rectangle {
                                anchors.fill: parent
                                radius: 28
                                color: mediaController.onHold ? "#F39C12" : "#1FFFFFFF"
                                border.width: 1
                                border.color: "#22FFFFFF"
                            }
                            Canvas {
                                anchors.centerIn: parent
                                width: 24
                                height: 24
                                onPaint: {
                                    var ctx = getContext("2d")
                                    ctx.reset()
                                    ctx.fillStyle = "#FFFFFF"
                                    ctx.fillRect(7, 5, 3, 14)
                                    ctx.fillRect(14, 5, 3, 14)
                                }
                            }
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: mediaController.toggleHold()
                            }
                        }
                        Label {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: "Hold"
                            font.pixelSize: 11
                            color: mediaController.onHold ? "#F39C12" : "#A8B1BA"
                        }
                    }
                }

                // 挂断
                Column {
                    anchors.horizontalCenter: parent.horizontalCenter
                    spacing: 8
                    Item {
                        anchors.horizontalCenter: parent.horizontalCenter
                        width: 64
                        height: 64
                        Rectangle {
                            anchors.fill: parent
                            radius: 32
                            color: "#E74C3C"
                            Rectangle {
                                anchors.fill: parent
                                radius: parent.radius
                                color: "#00000000"
                                border.width: 2
                                border.color: "#33FFFFFF"
                            }
                        }
                        Image {
                            anchors.centerIn: parent
                            source: "qrc:/icons/icon_hangup.png"
                            width: 32
                            height: 32
                            fillMode: Image.PreserveAspectFit
                        }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: callManager.hangupCall()
                        }
                    }
                    Label {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: "Hang up"
                        font.pixelSize: 11
                        color: "#CFD6DC"
                    }
                }
            }
        }
    }

    // ── 转接对话框 ─────────────────────────────────────────────────────
    Dialog {
        id: transferDialog
        title: "Transfer to"
        anchors.centerIn: parent
        modal: true
        standardButtons: Dialog.Close
        width: 350

        ColumnLayout {
            anchors.fill: parent
            spacing: 10

            TextField {
                id: transferField
                Layout.fillWidth: true
                placeholderText: "Enter target number"
                inputMethodHints: Qt.ImhDigitsOnly
            }

            Button {
                text: "Transfer"
                Layout.alignment: Qt.AlignHCenter
                onClicked: {
                    if (transferField.text.length > 0) {
                        callManager.transferCall(transferField.text)
                        transferDialog.close()
                    }
                }
            }
        }
    }

    // ── DTMF 对话框 ────────────────────────────────────────────────────
    Dialog {
        id: dtmfDialog
        title: "Send DTMF"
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
                placeholderText: "Enter DTMF digits"
                inputMethodHints: Qt.ImhDigitsOnly
            }

            Button {
                text: "Send"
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
