import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQuick.Dialogs
import QtMultimedia

Item {
    id: settingsView

    // ─── 全局样式常量（与主窗口保持一致的设计语言）─────────────────────
    readonly property color primaryColor: "#14B8A6"       // 主色（青绿）
    readonly property color successColor: "#2ECC71"       // 成功/在线（绿）
    readonly property color errorColor: "#E74C3C"         // 错误/挂断（红）
    readonly property color warningColor: "#F39C12"       // 警告（橙）
    readonly property color textPrimary: "#2C3E50"        // 主文字
    readonly property color textSecondary: "#78848D"      // 次级文字
    readonly property color bgLight: "#F7F9FB"            // 浅背景
    readonly property color cardBg: "#FFFFFF"             // 卡片背景
    readonly property color borderColor: "#E8ECF0"        // 边框线
    readonly property color dividerColor: "#DDE2E6"       // 分割线

    // 当前正在编辑的账号 ID，空字符串表示新增
    property string editingAccountId: ""

    // SIP 注册状态常量（对应 SipAccount::RegState 枚举值）
    readonly property int regStateUnregistered: 0
    readonly property int regStateRegistering: 1
    readonly property int regStateRegistered: 2
    readonly property int regStateFailed: 3

    // 当前选中的 Tab 索引
    property int currentTabIndex: 0

    // ─── Audio Tab 本地属性（OK 按钮统一保存）────────────────────
    property int audioPlaybackDeviceIndex: audioDeviceManager.playbackDeviceComboIndex
    property int audioCaptureDeviceIndex: audioDeviceManager.captureDeviceComboIndex
    property int audioRingerDeviceIndex: audioDeviceManager.ringerDeviceComboIndex
    property string audioRingToneFile: appConfig.ringToneFile
    property bool audioEchoCancellation: audioDeviceManager.echoCancellation

    // ─── Video Tab 本地属性 ─────────────────────────────────────
    property int videoCameraDeviceIndex: videoDeviceManager.currentCameraDevice

    // ─── Network Tab 本地属性 ───────────────────────────────────
    property string networkDtmfMethod: appConfig.dtmfMethod
    property bool networkAllowIPv6: appConfig.allowIPv6
    property int networkDownloadBandwidth: appConfig.downloadBandwidth
    property int networkUploadBandwidth: appConfig.uploadBandwidth
    property bool networkAdaptiveRateControl: appConfig.adaptiveRateControl
    property bool networkEncryptionMandatory: appConfig.encryptionMandatory
    property int networkSipUdpPort: appConfig.sipUdpPort
    property int networkSipTcpPort: appConfig.sipTcpPort
    property int networkAudioRtpPort: appConfig.audioRtpPort
    property string networkMediaEncryption: appConfig.mediaEncryption
    property string networkPresenceRlsUri: appConfig.presenceRlsUri
    property int networkVideoRtpPort: appConfig.videoRtpPort
    property bool networkEnableG729: appConfig.enableG729
    property bool networkEnableH264: appConfig.enableH264

    // ─── General Tab 本地属性 ───────────────────────────────────
    property bool generalAutoAnswerEnabled: appConfig.autoAnswerEnabled
    property int generalAutoAnswerDelay: appConfig.autoAnswerDelay

    // ─── 铃声文件路径解析 ─────────────────────────────────────────
    // 内置资源（如 "ring.wav"）→ qrc:/sounds/ring.wav
    // 绝对路径（如 "/Users/xxx/custom.wav"）→ file:///Users/xxx/custom.wav
    function resolveRingToneSource(fileName) {
        if (fileName === "" || fileName === undefined) return ""
        // 绝对路径
        if (fileName.startsWith("/") || fileName.startsWith("file://")
            || fileName.match(/^[A-Z]:\\/i)) {
            return fileName.startsWith("file://") ? fileName : "file://" + fileName
        }
        // 内置资源
        return "qrc:/sounds/" + fileName
    }

    // 从当前配置重新加载本地属性（切换 Tab 时调用）
    function reloadSettings() {
        audioPlaybackDeviceIndex = audioDeviceManager.playbackDeviceComboIndex
        audioCaptureDeviceIndex = audioDeviceManager.captureDeviceComboIndex
        audioRingerDeviceIndex = audioDeviceManager.ringerDeviceComboIndex
        audioRingToneFile = appConfig.ringToneFile
        audioEchoCancellation = audioDeviceManager.echoCancellation
        videoCameraDeviceIndex = videoDeviceManager.currentCameraDevice
        networkDtmfMethod = appConfig.dtmfMethod
        networkAllowIPv6 = appConfig.allowIPv6
        networkDownloadBandwidth = appConfig.downloadBandwidth
        networkUploadBandwidth = appConfig.uploadBandwidth
        networkAdaptiveRateControl = appConfig.adaptiveRateControl
        networkEncryptionMandatory = appConfig.encryptionMandatory
        networkSipUdpPort = appConfig.sipUdpPort
        networkSipTcpPort = appConfig.sipTcpPort
        networkAudioRtpPort = appConfig.audioRtpPort
        networkMediaEncryption = appConfig.mediaEncryption
        networkPresenceRlsUri = appConfig.presenceRlsUri
        networkVideoRtpPort = appConfig.videoRtpPort
        networkEnableG729 = appConfig.enableG729
        networkEnableH264 = appConfig.enableH264
        generalAutoAnswerEnabled = appConfig.autoAnswerEnabled
        generalAutoAnswerDelay = appConfig.autoAnswerDelay
    }

    // 应用所有待保存的设置
    function applySettings() {
        // Audio
        console.log("Applying audio settings:");
        console.log("  Playback device index:", audioPlaybackDeviceIndex);
        console.log("  Capture device index:", audioCaptureDeviceIndex);
        console.log("  Ringer device index:", audioRingerDeviceIndex);
        
        console.log("Calling audioDeviceManager.setPlaybackDevice(", audioPlaybackDeviceIndex, ")");
        audioDeviceManager.setPlaybackDevice(audioPlaybackDeviceIndex)
        console.log("Called setPlaybackDevice");
        console.log("Calling audioDeviceManager.setCaptureDevice(", audioCaptureDeviceIndex, ")");
        audioDeviceManager.setCaptureDevice(audioCaptureDeviceIndex)
        console.log("Called setCaptureDevice");
        console.log("Calling audioDeviceManager.setRingerDevice(", audioRingerDeviceIndex, ")");
        audioDeviceManager.setRingerDevice(audioRingerDeviceIndex)
        console.log("Called setRingerDevice");
        appConfig.ringToneFile = audioRingToneFile
        audioDeviceManager.setEchoCancellation(audioEchoCancellation)
        // Video
        videoDeviceManager.setCameraDevice(videoCameraDeviceIndex)
        // Network
        appConfig.dtmfMethod = networkDtmfMethod
        appConfig.allowIPv6 = networkAllowIPv6
        appConfig.downloadBandwidth = networkDownloadBandwidth
        appConfig.uploadBandwidth = networkUploadBandwidth
        appConfig.adaptiveRateControl = networkAdaptiveRateControl
        appConfig.encryptionMandatory = networkEncryptionMandatory
        appConfig.sipUdpPort = networkSipUdpPort
        appConfig.sipTcpPort = networkSipTcpPort
        appConfig.audioRtpPort = networkAudioRtpPort
        appConfig.mediaEncryption = networkMediaEncryption
        appConfig.presenceRlsUri = networkPresenceRlsUri
        appConfig.videoRtpPort = networkVideoRtpPort
        appConfig.enableG729 = networkEnableG729
        appConfig.enableH264 = networkEnableH264
        // General
        appConfig.autoAnswerEnabled = generalAutoAnswerEnabled
        appConfig.autoAnswerDelay = generalAutoAnswerDelay
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // ─── Tab 导航栏（参考 Linphone 橙色顶栏）─────────────────────
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 48
            color: primaryColor

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 8
                anchors.rightMargin: 8
                spacing: 0

                Repeater {
                    model: [
                        { label: "SIP Accounts", icon: "\u260E" },
                        { label: "Audio",        icon: "\uD83D\uDD0A" },
                        { label: "Video",        icon: "\uD83C\uDFA5" },
                        { label: "Network",      icon: "\uD83C\uDF10" },
                        { label: "General",      icon: "\u2699" }
                    ]

                    Item {
                        Layout.fillWidth: true
                        Layout.fillHeight: true

                        Rectangle {
                            anchors.fill: parent
                            color: settingsView.currentTabIndex === index
                                   ? Qt.rgba(1, 1, 1, 0.2)
                                   : "transparent"

                            Behavior on color { ColorAnimation { duration: 150 } }

                            RowLayout {
                                anchors.centerIn: parent
                                spacing: 6

                                Label {
                                    text: modelData.icon
                                    font.pixelSize: 16
                                    color: "#FFFFFF"
                                }

                                Label {
                                    text: modelData.label
                                    font.pixelSize: 13
                                    font.weight: Font.DemiBold
                                    color: "#FFFFFF"
                                }
                            }
                        }

                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: settingsView.currentTabIndex = index
                        }
                    }
                }
            }

            // 底部细线
            Rectangle {
                anchors.bottom: parent.bottom
                width: parent.width
                height: 1
                color: Qt.rgba(1, 1, 1, 0.15)
            }
        }

        // ─── 内容区（StackLayout 切换 Tab）───────────────────────────
        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: settingsView.currentTabIndex

            // ═══════════════════════════════════════════════════════
            // Tab 0: SIP Accounts
            // ════════════════════════════════════════════════════════
            Flickable {
                contentHeight: sipContent.height + 32
                clip: true

                ColumnLayout {
                    id: sipContent
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 24
                    spacing: 24

                    // ── Section Header ──────────────────────────────
                    Label {
                        text: "SIP Accounts"
                        font.pixelSize: 22
                        font.bold: true
                        color: textPrimary
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        height: 1
                        color: dividerColor
                    }

                    // ── 账号列表 ────────────────────────────────────
                    ListView {
                        Layout.fillWidth: true
                        implicitHeight: {
                            var n = Math.min(accountManager.count, 8)
                            return n * 52 + Math.max(0, n - 1) * 8
                        }
                        clip: true
                        spacing: 8
                        model: accountManager

                        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                        delegate: Rectangle {
                            width: ListView.view.width
                            height: 52
                            radius: 10
                            color: "#F5F7FA"
                            border.color: borderColor
                            border.width: 1

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 16
                                anchors.rightMargin: 16
                                spacing: 12

                                // 注册状态指示点
                                Rectangle {
                                    id: regDot
                                    width: 10
                                    height: 10
                                    radius: 5
                                    color: {
                                        if (regState === regStateRegistered) return successColor
                                        if (regState === regStateFailed) return errorColor
                                        return textSecondary
                                    }

                                    // Windows 上 color 绑定变化不触发立即重绘，用 Behavior 强制刷新
                                    Behavior on color {
                                        ColorAnimation { duration: 0 }
                                    }
                                }

                                // 账号名
                                Label {
                                    Layout.maximumWidth: 140
                                    text: displayName !== "" ? displayName : username
                                    font.bold: true
                                    font.pixelSize: 14
                                    color: textPrimary
                                    elide: Text.ElideRight
                                }

                                Item { Layout.fillWidth: true }

                                // 服务器地址
                                Label {
                                    Layout.maximumWidth: 260
                                    text: "sip:" + username + "@" + server
                                          + "(" + transport.toLowerCase() + ")"
                                    font.pixelSize: 12
                                    color: textSecondary
                                    elide: Text.ElideRight
                                }

                                // 注册开关
                                Switch {
                                    id: regSwitch
                                    checked: regState === regStateRegistered
                                             || regState === regStateRegistering
                                    onClicked: {
                                        if (checked) {
                                            accountManager.reRegister(accountId)
                                        } else {
                                            accountManager.unregisterAccount(accountId)
                                        }
                                    }

                                    indicator: Rectangle {
                                        implicitWidth: 40
                                        implicitHeight: 22
                                        x: regSwitch.leftPadding
                                        y: parent.height / 2 - height / 2
                                        radius: 11
                                        color: regSwitch.checked ? successColor : "#E0E5E9"
                                        border.color: regSwitch.checked ? successColor : "#BDC3C7"

                                        Rectangle {
                                            x: regSwitch.checked ? parent.width - width - 2 : 2
                                            anchors.verticalCenter: parent.verticalCenter
                                            width: 18
                                            height: 18
                                            radius: 9
                                            color: "white"
                                            Behavior on x { PropertyAnimation { duration: 150; easing.type: Easing.InOutQuad } }
                                        }
                                        Behavior on color { ColorAnimation { duration: 150 } }
                                        Behavior on border.color { ColorAnimation { duration: 150 } }
                                    }
                                }

                                // 编辑按钮
                                ToolButton {
                                    icon.source: "qrc:/icons/edit.svg"
                                    icon.width: 18
                                    icon.height: 18
                                    flat: true
                                    onClicked: {
                                        editingAccountId = accountId
                                        newServer.text = server
                                        newUsername.text = username
                                        newPassword.text = password
                                        newDisplayName.text = displayName
                                        newTransport.currentIndex = newTransport.find(transport)
                                        addForm.visible = true
                                    }
                                }

                                // 删除按钮
                                ToolButton {
                                    icon.source: "qrc:/icons/delete.svg"
                                    icon.width: 18
                                    icon.height: 18
                                    flat: true
                                    onClicked: accountManager.removeAccount(accountId)
                                }
                            }
                        }
                    }

                    Label {
                        visible: accountManager.count === 0
                        text: "No accounts configured. Click \"Add Account\" below."
                        color: textSecondary
                        font.pixelSize: 13
                    }

                    // ── 添加账号表单 ────────────────────────────────
                    ToolButton {
                        icon.source: "qrc:/icons/add.svg"
                        icon.width: 20
                        icon.height: 20
                        flat: true
                        onClicked: {
                            if (addForm.visible) {
                                addForm.visible = false
                            } else {
                                editingAccountId = ""
                                newServer.text = ""
                                newUsername.text = ""
                                newPassword.text = ""
                                newDisplayName.text = ""
                                newTransport.currentIndex = 1
                                addForm.visible = true
                            }
                        }
                    }

                    ColumnLayout {
                        id: addForm
                        visible: false
                        spacing: 12
                        Layout.fillWidth: true

                        GridLayout {
                            columns: 2
                            columnSpacing: 16
                            rowSpacing: 12
                            Layout.fillWidth: true

                            Label { text: "Registration Address:"; color: textPrimary; font.pixelSize: 13 }
                            TextField {
                                id: newServer
                                Layout.fillWidth: true
                                placeholderText: "sip.example.com:5060"
                                maximumLength: 32
                            }

                            Label { text: "Username:"; color: textPrimary; font.pixelSize: 13 }
                            TextField {
                                id: newUsername
                                Layout.fillWidth: true
                                placeholderText: "username"
                                maximumLength: 18
                            }

                            Label { text: "Password:"; color: textPrimary; font.pixelSize: 13 }
                            TextField {
                                id: newPassword
                                Layout.fillWidth: true
                                placeholderText: "password"
                                echoMode: TextInput.Password
                            }

                            Label { text: "Display Name (optional):"; color: textPrimary; font.pixelSize: 13 }
                            TextField {
                                id: newDisplayName
                                Layout.fillWidth: true
                                placeholderText: "display name"
                                maximumLength: 18
                            }

                            Label { text: "Transport:"; color: textPrimary; font.pixelSize: 13 }
                            ComboBox {
                                id: newTransport
                                Layout.fillWidth: true
                                model: ["TCP", "UDP", "TLS"]
                                currentIndex: 0
                            }
                        }

                        RowLayout {
                            Layout.alignment: Qt.AlignRight
                            spacing: 10

                            Button {
                                text: "Cancel"
                                flat: true
                                onClicked: addForm.visible = false
                            }
                            Button {
                                text: editingAccountId !== "" ? "Save Changes" : "Add & Register"
                                Material.background: successColor
                                Material.foreground: "white"
                                enabled: newServer.text !== "" && newUsername.text !== ""
                                         && newPassword.text !== ""
                                         && (editingAccountId !== "" || accountManager.count < accountManager.maxAccounts)
                                onClicked: {
                                    if (editingAccountId !== "") {
                                        accountManager.editAccount(editingAccountId,
                                                                 newServer.text, newUsername.text,
                                                                 newPassword.text,
                                                                 newTransport.currentText,
                                                                 newDisplayName.text)
                                        editingAccountId = ""
                                    } else {
                                        accountManager.addAccount(newServer.text, newUsername.text,
                                                                  newPassword.text,
                                                                  newTransport.currentText,
                                                                  newDisplayName.text)
                                    }
                                    newServer.text = ""
                                    newUsername.text = ""
                                    newPassword.text = ""
                                    newDisplayName.text = ""
                                    newTransport.currentIndex = 1
                                    addForm.visible = false
                                }
                            }
                        }
                    }

                    Item { Layout.preferredHeight: 20 }
                }
            }

            // ════════════════════════════════════════════════════════
            // Tab 1: Audio（参考 Linphone Audio parameters 两栏表单布局）
            // ════════════════════════════════════════════════════════
            Flickable {
                contentHeight: audioContent.height + 32
                clip: true

                ColumnLayout {
                    id: audioContent
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 16
                    spacing: 18

                    Label {
                        text: "Audio parameters"
                        font.pixelSize: 16
                        font.bold: true
                        color: primaryColor
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        height: 2
                        color: primaryColor
                    }

                    readonly property int labelWidth: 150
                    readonly property int controlWidth: 500

                    // ── Playback device ──
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12
                        Label {
                            text: "Playback device"
                            color: textPrimary
                            font.pixelSize: 13
                            horizontalAlignment: Text.AlignRight
                            Layout.preferredWidth: audioContent.labelWidth
                        }
                        ComboBox {
                            id: playbackDeviceCombo
                            Layout.preferredWidth: audioContent.controlWidth
                            implicitHeight: 34
                            model: audioDeviceManager.playbackDevices
                            currentIndex: audioPlaybackDeviceIndex
                            onActivated: audioPlaybackDeviceIndex = index
                            Component.onCompleted: {
                                console.log("Playback devices count:", model.length);
                                for (var i = 0; i < model.length; ++i) {
                                    console.log("  [" + i + "]", model[i]);
                                }
                            }
                            Connections {
                                target: audioDeviceManager
                                function onDevicesChanged() {
                                    console.log("Playback devices updated, count:", audioDeviceManager.playbackDevices.length);
                                }
                            }
                            // Workaround: Force refresh display text when model changes
                            Connections {
                                target: audioDeviceManager
                                function onDevicesChanged() {
                                    playbackDeviceCombo.currentIndex = playbackDeviceCombo.currentIndex;
                                }
                            }
                            // Custom delegate to ensure proper rendering
                            delegate: ItemDelegate {
                                width: parent.width
                                contentItem: Text {
                                    text: modelData
                                    font.pixelSize: 13
                                    color: "#2C3E50"
                                    verticalAlignment: Text.AlignVCenter
                                    elide: Text.ElideRight
                                }
                            }
                        }
                    }

                    // ── Playback gain ──
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12
                        Label {
                            text: "Playback gain"
                            color: textPrimary
                            font.pixelSize: 13
                            horizontalAlignment: Text.AlignRight
                            Layout.preferredWidth: audioContent.labelWidth
                        }
                        Slider {
                            Layout.preferredWidth: audioContent.controlWidth
                            implicitHeight: 20
                            from: 0; to: 100; value: 80
                        }
                    }

                    // ── Capture device ──
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12
                        Label {
                            text: "Capture device"
                            color: textPrimary
                            font.pixelSize: 13
                            horizontalAlignment: Text.AlignRight
                            Layout.preferredWidth: audioContent.labelWidth
                        }
                        ComboBox {
                            Layout.preferredWidth: audioContent.controlWidth
                            implicitHeight: 34
                            model: audioDeviceManager.captureDevices
                            currentIndex: audioCaptureDeviceIndex
                            onActivated: audioCaptureDeviceIndex = index
                        }
                    }

                    // ─ Capture gain ──
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12
                        Label {
                            text: "Capture gain"
                            color: textPrimary
                            font.pixelSize: 13
                            horizontalAlignment: Text.AlignRight
                            Layout.preferredWidth: audioContent.labelWidth
                        }
                        Slider {
                            Layout.preferredWidth: audioContent.controlWidth
                            implicitHeight: 20
                            from: 0; to: 100; value: 80
                        }
                    }

                    // ─ Capture level ──
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12
                        Label {
                            text: "Capture level"
                            color: textPrimary
                            font.pixelSize: 13
                            horizontalAlignment: Text.AlignRight
                            Layout.preferredWidth: audioContent.labelWidth
                        }
                        Rectangle {
                            Layout.preferredWidth: audioContent.controlWidth
                            Layout.preferredHeight: 14
                            radius: 7
                            color: "#E0E0E0"

                            Rectangle {
                                anchors.left: parent.left
                                anchors.top: parent.top
                                anchors.bottom: parent.bottom
                                width: parent.width * (audioDeviceManager.captureLevel / 100)
                                radius: 7
                                color: audioDeviceManager.captureLevel > 80 ? errorColor :
                                       audioDeviceManager.captureLevel > 50 ? warningColor : successColor
                                Behavior on width { NumberAnimation { duration: 100 } }
                            }
                        }
                    }

                    // ── Ringer device ──
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12
                        Label {
                            text: "Ringer device"
                            color: textPrimary
                            font.pixelSize: 13
                            horizontalAlignment: Text.AlignRight
                            Layout.preferredWidth: audioContent.labelWidth
                        }
                        ComboBox {
                            Layout.preferredWidth: audioContent.controlWidth
                            implicitHeight: 34
                            model: audioDeviceManager.playbackDevices
                            currentIndex: audioRingerDeviceIndex
                            onActivated: audioRingerDeviceIndex = index
                        }
                    }

                    // ─ Ring（文件路径 + 浏览 + 圆形播放按钮） ──
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12
                        Label {
                            text: "Ring"
                            color: textPrimary
                            font.pixelSize: 13
                            horizontalAlignment: Text.AlignRight
                            Layout.preferredWidth: audioContent.labelWidth
                        }
                        TextField {
                            Layout.preferredWidth: audioContent.controlWidth - 40
                            implicitHeight: 34
                            readOnly: true
                            text: audioRingToneFile
                        }
                        ToolButton {
                            implicitWidth: 34
                            implicitHeight: 34
                            flat: true
                            text: "\uD83D\uDCC1"
                            font.pixelSize: 14
                            onClicked: ringToneFileDialog.open()
                        }
                        Rectangle {
                            implicitWidth: 38
                            implicitHeight: 38
                            radius: 19
                            color: ringToneEffect.playing ? "#78909C" : "#90A4AE"

                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    if (ringToneEffect.playing) {
                                        ringToneEffect.stop()
                                    } else {
                                        ringToneEffect.source = resolveRingToneSource(audioRingToneFile)
                                        ringToneEffect.play()
                                    }
                                }
                            }

                            Label {
                                anchors.centerIn: parent
                                text: ringToneEffect.playing ? "\u23F8" : "\u25B6"
                                font.pixelSize: 16
                                color: "white"
                                x: text === "\u25B6" ? 2 : 0
                            }
                        }

                        // 铃声预览播放器（本地 WAV 文件，SoundEffect 加载到内存瞬间播放）
                        SoundEffect {
                            id: ringToneEffect
                            volume: 0.8
                            loops: 1
                            onPlayingChanged: {
                                // 播放结束后清空 source，避免残留状态
                                if (!playing) {
                                    source = ""
                                }
                            }
                        }
                    }

                    FileDialog {
                        id: ringToneFileDialog
                        title: "Select Ring Tone"
                        nameFilters: ["Audio files (*.wav *.mp3 *.ogg *.flac *.aac)", "All files (*)"]
                        onAccepted: {
                            var filePath = selectedFile.toString()
                            if (filePath.startsWith("file://")) {
                                filePath = filePath.substring(7)
                            }
                            audioRingToneFile = filePath
                        }
                    }

                    // ── Enable echo cancellation + Calibration ──
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12
                        Label {
                            text: "Enable echo cancellation"
                            color: textPrimary
                            font.pixelSize: 13
                            horizontalAlignment: Text.AlignRight
                            Layout.preferredWidth: audioContent.labelWidth
                        }
                        Switch {
                            checked: audioEchoCancellation
                            onToggled: audioEchoCancellation = checked
                        }
                        Button {
                            text: "Calibration"
                            font.pixelSize: 13
                            font.bold: true
                            implicitHeight: 36
                            implicitWidth: 110
                            Material.background: primaryColor
                            Material.foreground: "white"
                            onClicked: console.log("Start echo calibration")
                        }
                    }

                    Item { Layout.preferredHeight: 20 }
                }
            }

            // ═══════════════════════════════════════════════════════
            // Tab 2: Video
            // ════════════════════════════════════════════════════════
            Flickable {
                contentHeight: videoContent.height + 32
                clip: true

                ColumnLayout {
                    id: videoContent
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 16
                    spacing: 18

                    Label {
                        text: "Video Settings"
                        font.pixelSize: 16
                        font.bold: true
                        color: primaryColor
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        height: 2
                        color: primaryColor
                    }

                    readonly property int labelWidth: 150
                    readonly property int controlWidth: 500

                    Label {
                        text: "Camera"
                        font.pixelSize: 14
                        font.bold: true
                        color: primaryColor
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12
                        Label {
                            text: "Device:"
                            color: textPrimary
                            font.pixelSize: 13
                            horizontalAlignment: Text.AlignRight
                            Layout.preferredWidth: videoContent.labelWidth
                        }
                        ComboBox {
                            Layout.preferredWidth: videoContent.controlWidth
                            implicitHeight: 34
                            model: videoDeviceManager.cameraDevices
                            currentIndex: videoCameraDeviceIndex
                            onActivated: videoCameraDeviceIndex = index
                        }
                    }

                    Item { Layout.preferredHeight: 20 }
                }
            }

            // ════════════════════════════════════════════════════════
            // Tab 3: Network
            // ════════════════════════════════════════════════════════
            Flickable {
                contentHeight: networkContent.height + 32
                clip: true

                ColumnLayout {
                    id: networkContent
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 16
                    spacing: 18

                    Label {
                        text: "Network Settings"
                        font.pixelSize: 16
                        font.bold: true
                        color: primaryColor
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        height: 2
                        color: primaryColor
                    }

                    readonly property int labelWidth: 150
                    readonly property int controlWidth: 500

                    // ── Section: DTMF ──────────────────────────────
                    Label {
                        text: "DTMF"
                        font.pixelSize: 14
                        font.bold: true
                        color: primaryColor
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "Send method:"; color: textPrimary; Layout.preferredWidth: 140; font.pixelSize: 13 }
                        Item { Layout.fillWidth: true }
                        Button {
                            id: btnSipInfo
                            text: "SIP INFO"
                            checkable: true
                            checked: networkDtmfMethod === "SIP_INFO"
                            Material.background: checked ? primaryColor : "transparent"
                            flat: !checked
                            onClicked: networkDtmfMethod = "SIP_INFO"

                            contentItem: Label {
                                text: parent.text
                                font.pixelSize: 13
                                color: parent.checked ? "white" : textPrimary
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }
                        }
                        Button {
                            id: btnRfc2833
                            text: "RFC 2833"
                            checkable: true
                            checked: networkDtmfMethod === "RFC2833"
                            Material.background: checked ? primaryColor : "transparent"
                            flat: !checked
                            onClicked: networkDtmfMethod = "RFC2833"

                            contentItem: Label {
                                text: parent.text
                                font.pixelSize: 13
                                color: parent.checked ? "white" : textPrimary
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }
                        }
                    }

                    // ── Section: Encryption ───────────────────────
                    Label {
                        text: "Media Encryption"
                        font.pixelSize: 14
                        font.bold: true
                        color: primaryColor
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "Encryption:"; color: textPrimary; Layout.preferredWidth: 140; font.pixelSize: 13 }
                        ComboBox {
                            implicitHeight: 34
                            model: ["None", "SRTP", "ZRTP", "DTLS"]
                            currentIndex: model.indexOf(networkMediaEncryption)
                            onCurrentTextChanged: networkMediaEncryption = currentText
                            Layout.preferredWidth: 150
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "Encryption is mandatory"; color: textPrimary; Layout.fillWidth: true; font.pixelSize: 13 }
                        Switch {
                            checked: networkEncryptionMandatory
                            onToggled: networkEncryptionMandatory = checked
                        }
                    }

                    // ── Section: IPv6 ──────────────────────────────
                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "Allow IPv6"; color: textPrimary; Layout.fillWidth: true; font.pixelSize: 13 }
                        Switch {
                            checked: networkAllowIPv6
                            onToggled: networkAllowIPv6 = checked
                        }
                    }

                    // ── Section: Bandwidth Control ─────────────────
                    Label {
                        text: "Bandwidth Control"
                        font.pixelSize: 14
                        font.bold: true
                        color: primaryColor
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "Download limit (Kbit/s):"; color: textPrimary; Layout.preferredWidth: 180; font.pixelSize: 13 }
                        SpinBox {
                            implicitHeight: 34
                            from: 0; to: 10000; stepSize: 64
                            value: networkDownloadBandwidth
                            onValueModified: networkDownloadBandwidth = value
                            editable: true
                        }
                        Label { text: "0 = unlimited"; color: textSecondary; font.pixelSize: 11 }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "Upload limit (Kbit/s):"; color: textPrimary; Layout.preferredWidth: 180; font.pixelSize: 13 }
                        SpinBox {
                            implicitHeight: 34
                            from: 0; to: 10000; stepSize: 64
                            value: networkUploadBandwidth
                            onValueModified: networkUploadBandwidth = value
                            editable: true
                        }
                        Label { text: "0 = unlimited"; color: textSecondary; font.pixelSize: 11 }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "Enable adaptive rate control"; color: textPrimary; Layout.fillWidth: true; font.pixelSize: 13 }
                        Switch {
                            checked: networkAdaptiveRateControl
                            onToggled: networkAdaptiveRateControl = checked
                        }
                    }

                    // ── Section: Presence ──────────────────────────
                    Label {
                        text: "Presence"
                        font.pixelSize: 14
                        font.bold: true
                        color: primaryColor
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "RLS URI:"; color: textPrimary; Layout.preferredWidth: 140; font.pixelSize: 13 }
                        TextField {
                            Layout.fillWidth: true
                            implicitHeight: 34
                            text: networkPresenceRlsUri
                            placeholderText: "sips:rls@sip.example.com"
                            onTextChanged: networkPresenceRlsUri = text
                        }
                    }

                    // ── Section: Network protocol and Ports ────────
                    Label {
                        text: "Network Protocol and Ports"
                        font.pixelSize: 14
                        font.bold: true
                        color: primaryColor
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "SIP/UDP port:"; color: textPrimary; Layout.preferredWidth: 140; font.pixelSize: 13 }
                        Switch {
                            id: sipUdpSwitch
                            checked: networkSipUdpPort > 0
                            onToggled: {
                                if (checked) {
                                    networkSipUdpPort = 5060;
                                } else {
                                    networkSipUdpPort = 0;
                                }
                            }
                        }
                        TextField {
                            id: sipUdpPortField
                            visible: sipUdpSwitch.checked
                            implicitHeight: 34
                            text: networkSipUdpPort > 0 ? String(networkSipUdpPort) : "5060"
                            placeholderText: "5060"
                            Layout.preferredWidth: 120
                            validator: IntValidator { bottom: 1024; top: 65535 }
                            
                            Connections {
                                target: settingsView
                                function onNetworkSipUdpPortChanged() {
                                    if (!sipUdpPortField.activeFocus) {
                                        sipUdpPortField.text = networkSipUdpPort > 0 ? String(networkSipUdpPort) : "5060";
                                    }
                                }
                            }
                            
                            onAccepted: {
                                var port = parseInt(text);
                                if (port >= 1024 && port <= 65535) {
                                    networkSipUdpPort = port;
                                }
                            }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "SIP/TCP port:"; color: textPrimary; Layout.preferredWidth: 140; font.pixelSize: 13 }
                        Switch {
                            id: sipTcpSwitch
                            checked: networkSipTcpPort > 0
                            onToggled: {
                                if (checked) {
                                    networkSipTcpPort = 5060;
                                } else {
                                    networkSipTcpPort = 0;
                                }
                            }
                        }
                        TextField {
                            id: sipTcpPortField
                            visible: sipTcpSwitch.checked
                            implicitHeight: 34
                            text: networkSipTcpPort > 0 ? String(networkSipTcpPort) : "5060"
                            placeholderText: "5060"
                            Layout.preferredWidth: 120
                            validator: IntValidator { bottom: 1024; top: 65535 }
                            
                            Connections {
                                target: settingsView
                                function onNetworkSipTcpPortChanged() {
                                    if (!sipTcpPortField.activeFocus) {
                                        sipTcpPortField.text = networkSipTcpPort > 0 ? String(networkSipTcpPort) : "5060";
                                    }
                                }
                            }
                            
                            onAccepted: {
                                var port = parseInt(text);
                                if (port >= 1024 && port <= 65535) {
                                    networkSipTcpPort = port;
                                }
                            }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "Audio RTP port:"; color: textPrimary; Layout.preferredWidth: 140; font.pixelSize: 13 }
                        Switch {
                            id: audioRtpSwitch
                            checked: networkAudioRtpPort > 0
                            onToggled: {
                                if (checked) {
                                    networkAudioRtpPort = 7078;
                                } else {
                                    networkAudioRtpPort = 0;
                                }
                            }
                        }
                        TextField {
                            id: audioRtpPortField
                            visible: audioRtpSwitch.checked
                            implicitHeight: 34
                            text: networkAudioRtpPort > 0 ? String(networkAudioRtpPort) : "7078"
                            placeholderText: "7078"
                            Layout.preferredWidth: 120
                            validator: IntValidator { bottom: 1024; top: 65535 }
                            
                            Connections {
                                target: settingsView
                                function onNetworkAudioRtpPortChanged() {
                                    if (!audioRtpPortField.activeFocus) {
                                        audioRtpPortField.text = networkAudioRtpPort > 0 ? String(networkAudioRtpPort) : "7078";
                                    }
                                }
                            }
                            
                            onAccepted: {
                                var port = parseInt(text);
                                if (port >= 1024 && port <= 65535) {
                                    networkAudioRtpPort = port;
                                }
                            }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "Video RTP port:"; color: textPrimary; Layout.preferredWidth: 140; font.pixelSize: 13 }
                        Switch {
                            id: videoRtpSwitch
                            checked: networkVideoRtpPort > 0
                            onToggled: {
                                if (checked) {
                                    networkVideoRtpPort = 9078;
                                } else {
                                    networkVideoRtpPort = 0;
                                }
                            }
                        }
                        TextField {
                            id: videoRtpPortField
                            visible: videoRtpSwitch.checked
                            implicitHeight: 34
                            text: networkVideoRtpPort > 0 ? String(networkVideoRtpPort) : "9078"
                            placeholderText: "9078"
                            Layout.preferredWidth: 120
                            validator: IntValidator { bottom: 1024; top: 65535 }
                            
                            Connections {
                                target: settingsView
                                function onNetworkVideoRtpPortChanged() {
                                    if (!videoRtpPortField.activeFocus) {
                                        videoRtpPortField.text = networkVideoRtpPort > 0 ? String(networkVideoRtpPort) : "9078";
                                    }
                                }
                            }
                            
                            onAccepted: {
                                var port = parseInt(text);
                                if (port >= 1024 && port <= 65535) {
                                    networkVideoRtpPort = port;
                                }
                            }
                        }
                    }

                    // ── Section: Codecs ────────────────────────────
                    Label {
                        text: "Codecs"
                        font.pixelSize: 14
                        font.bold: true
                        color: primaryColor
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "G.729 (Audio)"; color: textPrimary; Layout.fillWidth: true; font.pixelSize: 13 }
                        Switch {
                            checked: networkEnableG729
                            onToggled: networkEnableG729 = checked
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "H.264 (Video)"; color: textPrimary; Layout.fillWidth: true; font.pixelSize: 13 }
                        Switch {
                            checked: networkEnableH264
                            onToggled: networkEnableH264 = checked
                        }
                    }
                }
            }

            // ═══════════════════════════════════════════════════════
            // Tab 4: General
            // ════════════════════════════════════════════════════════
            Flickable {
                contentHeight: generalContent.height + 32
                clip: true

                ColumnLayout {
                    id: generalContent
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 16
                    spacing: 18

                    Label {
                        text: "General Settings"
                        font.pixelSize: 16
                        font.bold: true
                        color: primaryColor
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        height: 2
                        color: primaryColor
                    }

                    Label {
                        text: "Auto Answer"
                        font.pixelSize: 14
                        font.bold: true
                        color: primaryColor
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "Enable Auto Answer"; color: textPrimary; Layout.fillWidth: true; font.pixelSize: 13 }
                        Switch {
                            checked: generalAutoAnswerEnabled
                            onToggled: generalAutoAnswerEnabled = checked
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        enabled: generalAutoAnswerEnabled
                        Label { text: "Delay (seconds):"; color: textPrimary; Layout.fillWidth: true; font.pixelSize: 13 }
                        SpinBox {
                            implicitHeight: 34
                            from: 1; to: 30
                            value: generalAutoAnswerDelay
                            onValueModified: generalAutoAnswerDelay = value
                        }
                    }

                    Item { Layout.preferredHeight: 20 }
                }
            }
        }

        // ─── 底部统一 OK 按钮（参考 Linphone）────────────────────────
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 60
            color: "#F7F9FB"
            border.color: borderColor
            border.width: 1

            Button {
                anchors.centerIn: parent
                text: "OK"
                implicitWidth: 180
                implicitHeight: 44
                Material.background: primaryColor
                Material.foreground: "white"
                font.pixelSize: 14
                font.bold: true
                onClicked: {
                    console.log("=== OK BUTTON CLICKED ===");
                    applySettings()
                    appConfig.save()
                    console.log("=== Settings saved ===");
                }
            }
        }
    }

    Component.onCompleted: {
        audioDeviceManager.startLevelMonitor()
    }

    Component.onDestruction: {
        audioDeviceManager.stopLevelMonitor()
    }
}
