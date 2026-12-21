import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Window
import QtQuick.Layouts
import QtMultimedia
import Voice9Phone

// 来电弹窗：屏幕右下角置顶小窗，振铃时自动弹出，提供接听/挂断按钮。
// 样式：深色卡片 + 左上角绿色三角 + 圆形头像 + 大号操作按钮。
// 独立于主窗口，主窗口最小化或未打开时也能提示来电。
Window {
    id: popupWindow
    // Qt.Window + FramelessWindowHint 组合使 macOS 正确渲染圆角；
    // WindowStaysOnTopHint 保证弹窗始终在最上层
    flags: Qt.Window | Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint
    color: "transparent"
    width: 360
    height: 180
    x: Screen.desktopAvailableWidth - width - 16
    y: Screen.desktopAvailableHeight - height + 16

    // 铃声文件路径解析（与 SettingsView 中一致）
    function resolveRingToneSource(fileName) {
        if (fileName === "" || fileName === undefined) return "qrc:/sounds/ring.wav"
        if (fileName.startsWith("/") || fileName.startsWith("file://")
            || fileName.match(/^[A-Z]:\\/i)) {
            return fileName.startsWith("file://") ? fileName : "file://" + fileName
        }
        return "qrc:/sounds/" + fileName
    }

    // 来电铃声：振铃时循环播放，接听/挂断/对方取消后立即停止
    SoundEffect {
        id: ringSound
        source: resolveRingToneSource(appConfig.ringToneFile)
        loops: SoundEffect.Infinite
        volume: 0.8
    }

    // 铃声文件配置变更时更新 SoundEffect 源
    Connections {
        target: appConfig
        function onRingToneFileChanged() {
            ringSound.source = resolveRingToneSource(appConfig.ringToneFile)
        }
    }

    Connections {
        target: callManager

        function onIsRingingChanged() {
            if (callManager.isRinging) {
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
        if (callManager.isRinging) {
            popupWindow.show()
            popupWindow.requestActivate()
            ringSound.play()
        }
    }

    // 主卡片（无边框窗口在桌面上需要一圈细边界定轮廓）
    Rectangle {
        anchors.fill: parent
        radius: 14
        color: Theme.card
        border.width: 1
        border.color: Theme.border

        // 左上角绿色三角（左上角改为圆弧，与卡片 radius 匹配）
        Canvas {
            anchors.left: parent.left
            anchors.top: parent.top
            width: 36
            height: 36

            onPaint: {
                var ctx = getContext("2d")
                ctx.reset()
                ctx.fillStyle = String(Theme.success)
                ctx.beginPath()
                // 从顶部 (14,0) 开始，沿圆弧到左侧 (0,14)，再到右下角 (0,36)、(36,0)
                ctx.moveTo(14, 0)
                ctx.lineTo(36, 0)
                ctx.lineTo(0, 36)
                ctx.lineTo(0, 14)
                // 左上角圆弧：圆心(14,14)，半径14，从 180° 到 270°
                ctx.arc(14, 14, 14, Math.PI, 1.5 * Math.PI)
                ctx.closePath()
                ctx.fill()

                // 白色箭头 ↙
                ctx.strokeStyle = "#FFFFFF"
                ctx.lineWidth = 2
                ctx.lineCap = "round"
                ctx.lineJoin = "round"
                ctx.beginPath()
                ctx.moveTo(22, 8)
                ctx.lineTo(10, 20)
                ctx.moveTo(10, 20)
                ctx.lineTo(10, 12)
                ctx.moveTo(10, 20)
                ctx.lineTo(18, 20)
                ctx.stroke()
            }
        }

        RowLayout {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.bottom: buttonsRow.top
            anchors.margins: 16
            spacing: 14

            // 头像：深色圆形 + 人物剪影
            Rectangle {
                Layout.preferredWidth: 48
                Layout.preferredHeight: 48
                Layout.alignment: Qt.AlignVCenter
                radius: 24
                color: Theme.callButtonBg

                // 人物剪影（头 + 肩）
                Item {
                    anchors.centerIn: parent
                    width: 28
                    height: 28

                    // 头
                    Rectangle {
                        anchors.horizontalCenter: parent.horizontalCenter
                        y: 2
                        width: 14
                        height: 14
                        radius: 7
                        color: Theme.textPrimary
                    }
                    // 肩
                    Rectangle {
                        anchors.horizontalCenter: parent.horizontalCenter
                        anchors.bottom: parent.bottom
                        width: 24
                        height: 12
                        radius: 12
                        color: Theme.textPrimary
                    }
                }
            }

            // 来电信息
            ColumnLayout {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignVCenter
                spacing: 2

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Label {
                        Layout.fillWidth: true
                        text: callManager.remoteName !== ""
                              ? callManager.remoteName
                              : callManager.remoteNumber
                        color: Theme.textPrimary
                        font.pixelSize: 20
                        font.bold: true
                        elide: Text.ElideRight
                    }

                    // 视频来电标识
                    Rectangle {
                        visible: callManager.isVideoCall
                        Layout.alignment: Qt.AlignVCenter
                        implicitWidth: videoBadgeRow.implicitWidth + 16
                        implicitHeight: 22
                        radius: 11
                        color: Theme.accent

                        Row {
                            id: videoBadgeRow
                            anchors.centerIn: parent
                            spacing: 4

                            Image {
                                anchors.verticalCenter: parent.verticalCenter
                                width: 12
                                height: 12
                                sourceSize: Qt.size(12, 12)
                                source: "qrc:/icons/video_white.svg"
                                fillMode: Image.PreserveAspectFit
                            }
                            Label {
                                anchors.verticalCenter: parent.verticalCenter
                                text: "Video"
                                font.pixelSize: 11
                                font.weight: Font.DemiBold
                                color: "#FFFFFF"
                            }
                        }
                    }
                }

                Label {
                    Layout.fillWidth: true
                    text: {
                        var num = callManager.remoteNumber
                        if (num === "") return ""
                        // 从通话所属账号 ID（username@server:port）中提取 server:port；
                        // 多账号下来电可能落在非默认账号，不能用默认账号拼接
                        var accId = callManager.activeCallAccountId
                        if (accId === "") accId = accountManager.defaultAccountId
                        var server = accId.indexOf('@') >= 0
                                   ? accId.substring(accId.indexOf('@') + 1)
                                   : ""
                        return "sip:" + num + "@" + server
                    }
                    color: Theme.textSecondary
                    font.pixelSize: 13
                    elide: Text.ElideRight
                    visible: text !== ""
                    Layout.preferredHeight: visible ? implicitHeight : 0
                }
            }
        }

        // 接听 / 挂断按钮
        Row {
            id: buttonsRow
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 20
            spacing: 48

            // 接听按钮（绿色圆形 + 电话图标）
            Item {
                width: 60
                height: 60

                // 外发光
                Rectangle {
                    anchors.centerIn: parent
                    width: 60
                    height: 60
                    radius: 30
                    color: Theme.success
                    opacity: 0.22
                }

                // 按钮主体
                Rectangle {
                    id: answerBtn
                    anchors.centerIn: parent
                    width: 56
                    height: 56
                    radius: 28
                    color: Theme.success

                    Behavior on scale {
                        NumberAnimation { duration: 150; easing.type: Easing.OutQuad }
                    }

                    // 接听图标
                    Image {
                        anchors.centerIn: parent
                        source: "qrc:/icons/icon_answer.png"
                        width: 32
                        height: 32
                        fillMode: Image.PreserveAspectFit
                    }
                }

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    hoverEnabled: true
                    onEntered: answerBtn.scale = 1.08
                    onExited: answerBtn.scale = 1.0
                    onPressed: answerBtn.scale = 0.92
                    onReleased: answerBtn.scale = hoverEnabled ? 1.08 : 1.0
                    onClicked: {
                        ringSound.stop()
                        callManager.answerCall()
                    }
                }
            }

            // 挂断按钮（红色圆形 + 电话+下箭头图标）
            Item {
                width: 60
                height: 60

                // 外发光
                Rectangle {
                    anchors.centerIn: parent
                    width: 60
                    height: 60
                    radius: 30
                    color: Theme.danger
                    opacity: 0.22
                }

                // 按钮主体
                Rectangle {
                    id: hangupBtn
                    anchors.centerIn: parent
                    width: 56
                    height: 56
                    radius: 28
                    color: Theme.danger

                    Behavior on scale {
                        NumberAnimation { duration: 150; easing.type: Easing.OutQuad }
                    }

                    // 挂断图标
                    Image {
                        anchors.centerIn: parent
                        source: "qrc:/icons/icon_hangup.png"
                        width: 32
                        height: 32
                        fillMode: Image.PreserveAspectFit
                    }
                }

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    hoverEnabled: true
                    onEntered: hangupBtn.scale = 1.08
                    onExited: hangupBtn.scale = 1.0
                    onPressed: hangupBtn.scale = 0.92
                    onReleased: hangupBtn.scale = hoverEnabled ? 1.08 : 1.0
                    onClicked: {
                        ringSound.stop()
                        callManager.hangupCall()
                    }
                }
            }
        }
    }
}
