import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtMultimedia
import Voice9Phone

// 通话界面覆盖层（关闭时释放，通话相关的全局状态由 callManager 维护）
// 参考 Linphone 深色通话界面风格：顶部计时、中间头像/联系人、底部圆钮操作区
Rectangle {
    id: callView

    // 通话界面存在期间持续采集麦克风/扬声器电平，驱动音量柱实时波动；
    // 设置页也会启停同一监测（单例共享定时器，互不影响）
    Component.onCompleted: {
        audioDeviceManager.startLevelMonitor()
        syncVideoSurfaces()
    }
    Component.onDestruction: audioDeviceManager.stopLevelMonitor()

    property bool isIncoming: callManager.isIncoming
    property string remoteNumber: callManager.remoteNumber
    property string remoteName: callManager.remoteName
    property int duration: callManager.callDuration
    property string stateText: callManager.callStateText

    // 视频通话状态（驱动视频舞台与本地预览占位）
    property bool isVideoCall: callManager.isVideoCall
    property bool hasRemoteVideo: callManager.hasRemoteVideo
    property bool hasLocalVideo: callManager.hasLocalVideo

    // 原生视频层始终浮在 QML 之上：窗口尺寸/可见性/遮挡面板变化时重新同步
    onWidthChanged: syncVideoSurfaces()
    onHeightChanged: syncVideoSurfaces()
    onVisibleChanged: syncVideoSurfaces()
    onShowKeypadChanged: syncVideoSurfaces()
    onShowStatsChanged: syncVideoSurfaces()
    onIsVideoCallChanged: syncVideoSurfaces()
    onHasRemoteVideoChanged: syncVideoSurfaces()
    onHasLocalVideoChanged: syncVideoSurfaces()

    // 把远端视频舞台与本地预览占位的 QML 坐标换算为窗口逻辑坐标，下发给原生桥
    function syncVideoSurfaces() {
        if (!videoBridge)
            return
        var allowed = callView.visible && callManager.hasActiveCall
                      && !callManager.isRinging && !callView.showKeypad
                      && !callView.showStats && !transferDialog.opened
                      && !videoRequestDialog.opened
        var showRemote = allowed && callView.isVideoCall && callView.hasRemoteVideo
        if (showRemote) {
            var rp = videoStage.mapToItem(callView, 0, 0)
            videoBridge.setRemoteGeometry(Math.round(rp.x), Math.round(rp.y),
                                          Math.round(videoStage.width), Math.round(videoStage.height))
            videoBridge.setRemoteCornerRadius(16)
        }
        // 即使隐藏也每次下发几何/可见性：PJSIP 新挂载的 MTKView 需要重新适配
        videoBridge.setRemoteVisible(showRemote)
        var showLocal = allowed && callView.isVideoCall && callView.hasLocalVideo
        if (showLocal) {
            var lp = localPreviewBox.mapToItem(callView, 0, 0)
            videoBridge.setLocalGeometry(Math.round(lp.x), Math.round(lp.y),
                                         Math.round(localPreviewBox.width), Math.round(localPreviewBox.height))
            videoBridge.setLocalCornerRadius(12)
        }
        videoBridge.setLocalVisible(showLocal)
    }

    // 内联 DTMF 键盘是否展开（点击左上角九宫格按钮切换）
    property bool showKeypad: false

    // 通话中按键输入的 DTMF 内容（在拨号盘内显示）
    property string dtmfInput: ""

    // DTMF 按键音：每键一个 SoundEffect 预载，按键即播（参考 Linphone）
    Repeater {
        id: dtmfTones
        model: ["0", "1", "2", "3", "4", "5", "6", "7", "8", "9",
                "A", "B", "C", "D", "*", "#"]

        // Qt 6 的 Repeater 代理必须是 Item 类型，SoundEffect 不是 Item，
        // 需用 Item 包裹，否则代理创建失败、count=0 导致按键时异常
        Item {
            property string key: modelData

            function play() {
                effect.play()
            }

            SoundEffect {
                id: effect
                volume: 0.6
            }

            // source 不能在绑定中直接拼 key：绑定求值时 key 可能尚未初始化
            // （会解析成 dtmf_undefined.wav），在完成构造后命令式设置更可靠
            Component.onCompleted: {
                var k = key
                effect.source = "qrc:/sounds/dtmf/dtmf_" + (k === "*" ? "star"
                                                 : (k === "#" ? "hash" : k)) + ".wav"
            }
        }
    }

    function playDtmfTone(key) {
        for (var i = 0; i < dtmfTones.count; i++) {
            var item = dtmfTones.itemAt(i)
            if (item.key === key) {
                item.play()
                break
            }
        }
    }

    // 音频统计面板是否展开（点击左上角柱状图按钮切换，参考 Linphone）
    property bool showStats: false
    property var audioStats: ({})

    // 来电铃声已移至 IncomingCallPopup（右下角弹窗）统一播放

    gradient: Gradient {
        orientation: Qt.Vertical
        GradientStop { position: 0.0; color: Theme.callGradientTop }
        GradientStop { position: 0.35; color: Theme.callGradientMid }
        GradientStop { position: 1.0; color: Theme.callGradientBottom }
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

            // 左侧辅助按钮
            Row {
                anchors.left: parent.left
                anchors.top: parent.top
                anchors.leftMargin: 16
                anchors.topMargin: 14
                spacing: 10

                // 键盘 (DTMF)
                Item {
                    width: 44
                    height: 44

                    Rectangle {
                        anchors.fill: parent
                        radius: 22
                        color: callView.showKeypad ? "#40FFFFFF" : "#1AFFFFFF"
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
                        onClicked: callView.showKeypad = !callView.showKeypad
                    }
                }

                // 转接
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
                            ctx.strokeStyle = "#FFFFFF"
                            ctx.lineWidth = 2
                            ctx.lineCap = "round"
                            ctx.lineJoin = "round"
                            // 两个相对的对向箭头，表示转接
                            ctx.beginPath()
                            ctx.moveTo(2, 7); ctx.lineTo(14, 7)
                            ctx.moveTo(11, 4); ctx.lineTo(14, 7); ctx.lineTo(11, 10)
                            ctx.stroke()
                            ctx.beginPath()
                            ctx.moveTo(18, 13); ctx.lineTo(6, 13)
                            ctx.moveTo(9, 10); ctx.lineTo(6, 13); ctx.lineTo(9, 16)
                            ctx.stroke()
                        }
                    }

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: transferDialog.open()
                    }
                }

                // 音频统计（码率/丢包/抖动等，参考 Linphone 柱状图按钮）
                Item {
                    width: 44
                    height: 44

                    Rectangle {
                        anchors.fill: parent
                        radius: 22
                        color: callView.showStats ? "#40FFFFFF" : "#1AFFFFFF"
                    }

                    Canvas {
                        anchors.centerIn: parent
                        width: 20
                        height: 20
                        onPaint: {
                            var ctx = getContext("2d")
                            ctx.reset()
                            ctx.fillStyle = "#FFFFFF"
                            // 三根柱状图
                            ctx.fillRect(2, 10, 4, 8)
                            ctx.fillRect(8, 6, 4, 12)
                            ctx.fillRect(14, 2, 4, 16)
                        }
                    }

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: callView.showStats = !callView.showStats
                    }
                }

                // 切换摄像头（视频通话且存在多个摄像头时显示）
                Item {
                    width: 44
                    height: 44
                    visible: callManager.isVideoCall && videoDeviceManager.cameraDevices.length > 1

                    Rectangle {
                        anchors.fill: parent
                        radius: 22
                        color: "#1AFFFFFF"
                    }

                    Image {
                        anchors.centerIn: parent
                        width: 22
                        height: 22
                        source: "qrc:/icons/video_white.svg"
                        sourceSize: Qt.size(44, 44)
                        fillMode: Image.PreserveAspectFit
                    }

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            var count = videoDeviceManager.cameraDevices.length
                            if (count > 1)
                                videoDeviceManager.setCameraDevice((videoDeviceManager.currentCameraDevice + 1) % count)
                        }
                    }
                }
            }
        }

        // ── 中间：视频舞台 / 头像 + 联系人信息 ──────────────────────────
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            ColumnLayout {
                anchors.centerIn: parent
                spacing: 14
                // 视频通话隐藏头像（振铃时保留头像展示来电信息）
                visible: !callView.isVideoCall || callManager.isRinging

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
                            color: Theme.textSecondary
                        }
                        Rectangle {
                            anchors.horizontalCenter: parent.horizontalCenter
                            anchors.bottom: parent.bottom
                            width: parent.width * 0.6
                            height: parent.height * 0.34
                            radius: width / 2
                            color: Theme.textSecondary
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
                        // 从通话所属账号 ID（username@server:port）中提取 server:port；
                        // 多账号下来电可能落在非默认账号，不能用默认账号拼接
                        var accId = callManager.activeCallAccountId
                        if (accId === "") accId = accountManager.defaultAccountId
                        var server = accId.indexOf('@') >= 0
                                   ? accId.substring(accId.indexOf('@') + 1)
                                   : ""
                        return "sip:" + num + "@" + server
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
                    color: callManager.hasActiveCall && !callManager.isRinging ? Theme.success : Theme.warning
                    Layout.alignment: Qt.AlignHCenter
                    visible: text !== "" && text !== "Idle"
                }
            }

            // 视频舞台：原生远端视频层叠在此矩形之上（坐标由 syncVideoSurfaces 下发）
            Rectangle {
                id: videoStage
                anchors.fill: parent
                anchors.margins: 16
                radius: 16
                color: "#0B0F14"
                clip: true
                visible: callView.isVideoCall && !callManager.isRinging
                onXChanged: callView.syncVideoSurfaces()
                onYChanged: callView.syncVideoSurfaces()
                onWidthChanged: callView.syncVideoSurfaces()
                onHeightChanged: callView.syncVideoSurfaces()
                onVisibleChanged: callView.syncVideoSurfaces()

                // 未收到远端视频时显示联系人信息
                ColumnLayout {
                    anchors.centerIn: parent
                    spacing: 12
                    visible: !callView.hasRemoteVideo

                    Label {
                        text: callManager.remoteName !== "" ? callManager.remoteName
                                                            : (callManager.remoteNumber !== "" ? callManager.remoteNumber : "Unknown")
                        font.pixelSize: 24
                        font.weight: Font.Medium
                        color: "#FFFFFF"
                        Layout.alignment: Qt.AlignHCenter
                    }

                    Label {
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
                        font.pixelSize: 13
                        color: "#9AA4AF"
                        Layout.alignment: Qt.AlignHCenter
                    }

                    Label {
                        text: callView.stateText
                        font.pixelSize: 13
                        font.weight: Font.DemiBold
                        color: Theme.success
                        Layout.alignment: Qt.AlignHCenter
                        visible: text !== "" && text !== "Idle"
                    }
                }

                // 本地预览小窗（原生摄像头预览层叠在其上）
                Item {
                    id: localPreviewBox
                    anchors.top: parent.top
                    anchors.right: parent.right
                    anchors.topMargin: 14
                    anchors.rightMargin: 14
                    width: 176
                    height: 132
                    visible: callView.hasLocalVideo
                    onXChanged: callView.syncVideoSurfaces()
                    onYChanged: callView.syncVideoSurfaces()
                    onWidthChanged: callView.syncVideoSurfaces()
                    onHeightChanged: callView.syncVideoSurfaces()
                    onVisibleChanged: callView.syncVideoSurfaces()

                    Rectangle {
                        anchors.fill: parent
                        radius: 12
                        color: "#0B0F14"
                        border.width: 1
                        border.color: "#33FFFFFF"
                    }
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
                            color: Theme.success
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
                            color: Theme.danger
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
                    spacing: 18

                    // 麦克风组：电平柱紧贴按钮（组内间距远小于组间距）
                    Row {
                        spacing: 3

                        // 麦克风采集电平柱（实时波动，参考 Linphone；静音时归零）
                        AudioLevelBar {
                            level: mediaController.audioMuted ? 0 : audioDeviceManager.captureLevel
                        }

                        // 麦克风
                        Column {
                        spacing: 8
                        Item {
                            width: 56
                            height: 56
                            Rectangle {
                                anchors.fill: parent
                                radius: 28
                                color: mediaController.audioMuted ? Theme.danger : Theme.callButtonBg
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
                                }
                            }
                            // 静音斜线用覆盖层实现：状态切换即时刷新（Canvas 不监听外部属性）
                            Rectangle {
                                visible: mediaController.audioMuted
                                anchors.centerIn: parent
                                width: 28
                                height: 2
                                rotation: 45
                                color: "#FFFFFF"
                            }
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: mediaController.toggleAudioMute()
                            }
                        }
                    }
                    } // 麦克风组结束

                    // 扬声器组：电平柱紧贴按钮
                    Row {
                        spacing: 3

                        // 扬声器播放电平柱（实时波动，参考 Linphone；静音时归零）
                        AudioLevelBar {
                            level: mediaController.speakerMuted ? 0 : audioDeviceManager.playbackLevel
                        }

                        // 扬声器（点击静音对端声音：本端听不到对方，对方仍能听到本端）
                        Column {
                        spacing: 8
                        Item {
                            width: 56
                            height: 56
                            Rectangle {
                                anchors.fill: parent
                                radius: 28
                                color: mediaController.speakerMuted ? Theme.danger : Theme.callButtonBg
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
                            // 静音斜线用覆盖层实现：状态切换即时刷新
                            Rectangle {
                                visible: mediaController.speakerMuted
                                anchors.centerIn: parent
                                width: 28
                                height: 2
                                rotation: 45
                                color: "#FFFFFF"
                            }
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: mediaController.toggleSpeakerMute()
                            }
                        }
                    }
                    } // 扬声器组结束

                    // 视频
                    Column {
                        spacing: 8
                        Item {
                            width: 56
                            height: 56
                            Rectangle {
                                anchors.fill: parent
                                radius: 28
                                color: mediaController.videoMuted ? Theme.danger : Theme.callButtonBg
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
                                }
                            }
                            // 关闭斜线用覆盖层实现：状态切换即时刷新
                            Rectangle {
                                visible: mediaController.videoMuted
                                anchors.centerIn: parent
                                width: 28
                                height: 2
                                rotation: 45
                                color: "#FFFFFF"
                            }
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: mediaController.toggleVideoMute()
                            }
                        }
                    }

                    // 保持（参考 Linphone：正常=深色底+暂停图标，保持中=浅色底+播放图标）
                    Column {
                        spacing: 8
                        Item {
                            width: 56
                            height: 56
                            Rectangle {
                                anchors.fill: parent
                                radius: 28
                                color: mediaController.onHold ? Theme.accent : Theme.callButtonBg
                            }
                            Canvas {
                                id: holdIconCanvas
                                anchors.centerIn: parent
                                width: 24
                                height: 24
                                onPaint: {
                                    var ctx = getContext("2d")
                                    ctx.reset()
                                    ctx.fillStyle = "#FFFFFF"
                                    if (mediaController.onHold) {
                                        // 播放三角 ▶（表示恢复通话）
                                        ctx.beginPath()
                                        ctx.moveTo(8, 5)
                                        ctx.lineTo(8, 19)
                                        ctx.lineTo(19, 12)
                                        ctx.closePath()
                                        ctx.fill()
                                    } else {
                                        // 暂停双竖线 ||
                                        ctx.fillRect(7, 5, 3, 14)
                                        ctx.fillRect(14, 5, 3, 14)
                                    }
                                }
                                // Canvas 不会自动响应属性变化，需手动触发重绘
                                Connections {
                                    target: mediaController
                                    function onOnHoldChanged() {
                                        holdIconCanvas.requestPaint()
                                    }
                                }
                            }
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: mediaController.toggleHold()
                            }
                        }
                    }

                    // 挂断（Linphone 样式：红色圆形，与其它按钮同行）
                    Item {
                        width: 56
                        height: 56
                        Rectangle {
                            anchors.fill: parent
                            radius: 28
                            color: Theme.danger
                        }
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
    }

    // 通话切换（挂断/新呼叫）时清空键盘输入并收起面板，避免残留上一通的按键信息
    Connections {
        target: callManager
        function onActiveCallChanged() {
            callView.dtmfInput = ""
            callView.showKeypad = false
            callView.showStats = false
            callView.syncVideoSurfaces()
        }
        function onCallStateChanged() {
            callView.syncVideoSurfaces()
        }
    }

    // ── 内联 DTMF 键盘（参考 Linphone：点击九宫格按钮展开，按键即发 DTMF）──
    Rectangle {
        id: keypadPanel
        anchors.left: parent.left
        anchors.top: parent.top
        // 贴近窗口左侧边框
        anchors.leftMargin: 8
        // 面板顶部对齐顶部栏底部（红线位置 y≈79）
        anchors.topMargin: 76
        width: 316
        // Rectangle 不会被子项撑高，需显式指定：内容高度 + 上下内边距
        height: keypadContent.implicitHeight + 28
        radius: 16
        color: Theme.callPanelBg
        border.width: 1
        border.color: "#22FFFFFF"
        visible: callView.showKeypad && !callManager.isRinging

        Column {
            id: keypadContent
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: 14
            spacing: 10

            // 已输入数字显示（居中）
            Label {
                id: dtmfDisplay
                width: parent.width
                height: 24
                verticalAlignment: Text.AlignVCenter
                horizontalAlignment: Text.AlignHCenter
                elide: Text.ElideLeft
                font.pixelSize: 16
                font.family: "Menlo"
                color: "#FFFFFF"
                text: callView.dtmfInput
            }

            // 数字键盘：1-9 * 0 # + A-D（4×4，RFC 2833 支持 A-D）
            Grid {
                columns: 4
                spacing: 8
                anchors.horizontalCenter: parent.horizontalCenter

                Repeater {
                    model: ["1", "2", "3", "A", "4", "5", "6", "B",
                            "7", "8", "9", "C", "*", "0", "#", "D"]

                    Rectangle {
                        width: 66
                        height: 44
                        radius: 8
                        color: keyArea.containsMouse ? "#40FFFFFF" : "#26FFFFFF"

                        Label {
                            anchors.centerIn: parent
                            text: modelData
                            font.pixelSize: 18
                            font.weight: Font.Medium
                            color: "#FFFFFF"
                        }

                        MouseArea {
                            id: keyArea
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                callView.dtmfInput += modelData
                                callManager.sendDtmf(modelData)
                                callView.playDtmfTone(modelData)
                            }
                        }
                    }
                }
            }
        }
    }

    // ── 音频统计弹层（参考 Linphone：暗色遮罩 + 居中面板，每秒刷新）──
    Rectangle {
        id: statsOverlay
        anchors.fill: parent
        color: Theme.overlayDim
        visible: callView.showStats && callManager.hasActiveCall

        // 点击遮罩关闭面板
        MouseArea {
            anchors.fill: parent
            onClicked: callView.showStats = false
        }

        Rectangle {
            id: statsPanel
            anchors.centerIn: parent
            width: 300
            // Rectangle 不会被子项撑高，需显式指定：内容高度 + 上下内边距
            height: statsContent.implicitHeight + 28
            radius: 16
            color: Theme.callPanelBg
            border.width: 1
            border.color: "#22FFFFFF"

            // 拦住遮罩的点击，避免点面板也关闭
            MouseArea {
                anchors.fill: parent
            }

            // 面板展开期间每秒拉取一次实时统计
            Timer {
                interval: 1000
                repeat: true
                running: statsOverlay.visible
                triggeredOnStart: true
                onTriggered: callView.audioStats = callManager.audioStats()
            }

        Column {
            id: statsContent
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: 14
            spacing: 8

            Label {
                text: "Audio"
                color: "#FFFFFF"
                font.pixelSize: 14
                font.weight: Font.DemiBold
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
            }

            Repeater {
                model: [
                    { label: "Codec", key: "codec",   unit: "" },
                    { label: "Upload",   key: "txBitrate", unit: " kbits/s" },
                    { label: "Download",   key: "rxBitrate", unit: " kbits/s" },
                    { label: "ICE",   key: "iceState",  unit: "" },
                    { label: "IP version",     key: "ipVersion", unit: "" },
                    { label: "Sender loss", key: "txLoss",  unit: " %" },
                    { label: "Receiver loss", key: "rxLoss",  unit: " %" },
                    { label: "Jitter buffer",  key: "jitter",   unit: " ms" }
                ]

                Row {
                    width: parent.width
                    spacing: 8

                    Label {
                        text: modelData.label
                        color: "#B3FFFFFF"
                        font.pixelSize: 13
                        width: 120
                    }

                    Label {
                        text: (callView.audioStats[modelData.key] !== undefined
                               ? callView.audioStats[modelData.key] : "-") + modelData.unit
                        color: "#FFFFFF"
                        font.pixelSize: 13
                    }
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
        Material.background: Theme.card
        width: 350
        // Dialog 子项用 Layout.fillWidth 时隐式宽度会反过来撑大弹窗导致出界，
        // 显式限定内容区宽度
        contentWidth: 350 - leftPadding - rightPadding
        onOpenedChanged: callView.syncVideoSurfaces()

        // 不用 standardButtons: Dialog.Close，其文案跟随系统语言（中文环境显示"关闭"），
        // 自定义英文 Close 保持界面语言一致
        footer: Item {
            implicitWidth: 350 - transferDialog.leftPadding - transferDialog.rightPadding
            implicitHeight: closeLabel.implicitHeight + 14

            Label {
                id: closeLabel
                anchors.right: parent.right
                anchors.rightMargin: 4
                anchors.verticalCenter: parent.verticalCenter
                text: "Close"
                color: Theme.accent
                font.pixelSize: 13

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: transferDialog.close()
                }
            }
        }

        ColumnLayout {
            anchors.fill: parent
            spacing: 10

            TextField {
                id: transferField
                Layout.fillWidth: true
                placeholderText: "Enter target number"
                inputMethodHints: Qt.ImhDigitsOnly
            }

            RowLayout {
                Layout.alignment: Qt.AlignHCenter
                spacing: 16

                // 转接：REFER 后本端保持在线
                Rectangle {
                    width: 120
                    height: 40
                    radius: 20
                    color: transferArea.pressed ? Theme.successPressed : Theme.success

                    Label {
                        anchors.centerIn: parent
                        text: "Transfer"
                        color: "#FFFFFF"
                        font.pixelSize: 15
                    }

                    MouseArea {
                        id: transferArea
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            if (transferField.text.length > 0) {
                                callManager.transferCall(transferField.text)
                                transferField.text = ""
                                transferDialog.close()
                            }
                        }
                    }
                }

                // 忙转：REFER 后本端立即挂断
                Rectangle {
                    width: 120
                    height: 40
                    radius: 20
                    color: deflectArea.pressed ? Theme.dangerPressed : Theme.danger

                    Label {
                        anchors.centerIn: parent
                        text: "Deflect"
                        color: "#FFFFFF"
                        font.pixelSize: 15
                    }

                    MouseArea {
                        id: deflectArea
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            if (transferField.text.length > 0) {
                                callManager.deflectCall(transferField.text)
                                transferField.text = ""
                                transferDialog.close()
                            }
                        }
                    }
                }
            }

            Label {
                text: "Transfer: dial the target first, bridge after they answer; Deflect: blind redirect and hang up immediately"
                color: "#99FFFFFF"
                font.pixelSize: 12
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
            }
        }
    }

    // ── 远端视频协商确认弹窗（隐私）────────────────────────────────────
    // 服务器端（如 FreeSWITCH uuid_media_reneg）在通话中发来带视频的 re-INVITE 时弹出，
    // 参考 Linphone：由用户决定是否允许开启视频；拒绝或无响应时保持仅音频
    Dialog {
        id: videoRequestDialog
        title: "Video Request"
        anchors.centerIn: parent
        modal: true
        // 不能点外部/按 Esc 关闭：必须明确选择允许或拒绝（两者均会应答挂起的 re-INVITE）
        closePolicy: Popup.NoAutoClose
        Material.background: Theme.card
        width: 380
        // 显式限定内容区宽度，避免内部 Layout.fillWidth 反向撑大弹窗
        contentWidth: 380 - leftPadding - rightPadding
        onOpenedChanged: callView.syncVideoSurfaces()

        Connections {
            target: callManager
            function onVideoRequestPendingChanged() {
                if (callManager.videoRequestPending) {
                    videoRequestDialog.open()
                } else {
                    videoRequestDialog.close()
                }
            }
        }

        Component.onCompleted: {
            if (callManager.videoRequestPending) {
                videoRequestDialog.open()
            }
        }

        ColumnLayout {
            anchors.fill: parent
            spacing: 12

            Label {
                Layout.fillWidth: true
                text: "The remote side wants to turn on video for this call."
                color: Theme.textPrimary
                font.pixelSize: 14
                wrapMode: Text.WordWrap
            }

            Label {
                Layout.fillWidth: true
                text: "Video uses your camera and involves privacy. You can allow video, or keep this call audio-only. If you do not respond, video will be declined automatically."
                color: Theme.textSecondary
                font.pixelSize: 12
                wrapMode: Text.WordWrap
            }

            RowLayout {
                Layout.alignment: Qt.AlignHCenter
                spacing: 16

                // 拒绝视频：仅音频应答，通话继续
                Rectangle {
                    width: 120
                    height: 40
                    radius: 20
                    color: declineVideoArea.pressed ? Theme.dangerPressed : Theme.danger

                    Label {
                        anchors.centerIn: parent
                        text: "Audio Only"
                        color: "#FFFFFF"
                        font.pixelSize: 14
                    }

                    MouseArea {
                        id: declineVideoArea
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: callManager.declineVideoRequest()
                    }
                }

                // 允许视频：先音频应答保证不断线，再发起视频升级 re-INVITE
                Rectangle {
                    width: 120
                    height: 40
                    radius: 20
                    color: allowVideoArea.pressed ? Theme.successPressed : Theme.success

                    Label {
                        anchors.centerIn: parent
                        text: "Allow Video"
                        color: "#FFFFFF"
                        font.pixelSize: 14
                    }

                    MouseArea {
                        id: allowVideoArea
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: callManager.acceptVideoRequest()
                    }
                }
            }
        }
    }

    function formatDuration(seconds) {
        var hours = Math.floor(seconds / 3600)
        var mins = Math.floor(seconds / 60) % 60
        var secs = seconds % 60
        var mm = (mins < 10 ? "0" : "") + mins
        var ss = (secs < 10 ? "0" : "") + secs
        // 超过 1 小时时进位显示 H:MM:SS，避免分钟数无限累加（如 329:04）
        if (hours > 0) {
            return hours + ":" + mm + ":" + ss
        }
        return mm + ":" + ss
    }
}
