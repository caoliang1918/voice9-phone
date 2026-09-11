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
            // Tab 1: Audio
            // ════════════════════════════════════════════════════════
            Flickable {
                contentHeight: audioContent.height + 32
                clip: true

                ColumnLayout {
                    id: audioContent
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 24
                    spacing: 24

                    Label {
                        text: "Audio Settings"
                        font.pixelSize: 22
                        font.bold: true
                        color: textPrimary
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        height: 1
                        color: dividerColor
                    }

                    // ── Section: Playback ──────────────────────────
                    Label {
                        text: "Playback"
                        font.pixelSize: 16
                        font.bold: true
                        color: primaryColor
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "Device:"; color: textPrimary; Layout.preferredWidth: 140; font.pixelSize: 13 }
                        ComboBox {
                            id: playbackDeviceCombo
                            Layout.fillWidth: true
                            model: audioDeviceManager.playbackDevices
                            currentIndex: audioDeviceManager.playbackDeviceComboIndex
                            onActivated: audioDeviceManager.setPlaybackDevice(index)
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "Volume:"; color: textPrimary; Layout.preferredWidth: 140; font.pixelSize: 13 }
                        Slider {
                            Layout.fillWidth: true
                            from: 0; to: 100; value: 80
                        }
                        Label {
                            text: "80%"
                            color: textSecondary
                            font.pixelSize: 12
                            Layout.preferredWidth: 40
                        }
                    }

                    // ── Section: Capture ────────────────────────────
                    Label {
                        text: "Capture"
                        font.pixelSize: 16
                        font.bold: true
                        color: primaryColor
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "Device:"; color: textPrimary; Layout.preferredWidth: 140; font.pixelSize: 13 }
                        ComboBox {
                            id: captureDeviceCombo
                            Layout.fillWidth: true
                            model: audioDeviceManager.captureDevices
                            currentIndex: audioDeviceManager.captureDeviceComboIndex
                            onActivated: audioDeviceManager.setCaptureDevice(index)
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "Gain:"; color: textPrimary; Layout.preferredWidth: 140; font.pixelSize: 13 }
                        Slider {
                            Layout.fillWidth: true
                            from: 0; to: 100; value: 80
                        }
                        Label {
                            text: "80%"
                            color: textSecondary
                            font.pixelSize: 12
                            Layout.preferredWidth: 40
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "Level:"; color: textPrimary; Layout.preferredWidth: 140; font.pixelSize: 13 }
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 12
                            radius: 6
                            color: "#E0E0E0"

                            Rectangle {
                                anchors.left: parent.left
                                anchors.top: parent.top
                                anchors.bottom: parent.bottom
                                width: parent.width * (audioDeviceManager.captureLevel / 100)
                                radius: 6
                                color: audioDeviceManager.captureLevel > 80 ? errorColor :
                                       audioDeviceManager.captureLevel > 50 ? warningColor : successColor
                                Behavior on width { NumberAnimation { duration: 100 } }
                            }
                        }
                    }

                    // ── Section: Ring Tone ──────────────────────────
                    Label {
                        text: "Ring Tone"
                        font.pixelSize: 16
                        font.bold: true
                        color: primaryColor
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "File:"; color: textPrimary; Layout.preferredWidth: 140; font.pixelSize: 13 }
                        TextField {
                            id: ringToneField
                            Layout.fillWidth: true
                            readOnly: true
                            // 显示文件名（去掉路径）
                            text: {
                                var f = appConfig.ringToneFile
                                if (f === "") return ""
                                var idx = Math.max(f.lastIndexOf('/'), f.lastIndexOf('\\'))
                                return idx >= 0 ? f.substring(idx + 1) : f
                            }
                        }
                        // 浏览文件按钮
                        ToolButton {
                            implicitWidth: 40
                            implicitHeight: 40
                            flat: true
                            text: "\uD83D\uDCC1"
                            font.pixelSize: 18
                            onClicked: ringToneFileDialog.open()
                        }
                        // 播放/暂停按钮
                        Button {
                            id: ringTonePlayBtn
                            implicitWidth: 40
                            implicitHeight: 40
                            flat: true
                            onClicked: {
                                if (ringTonePlayer.playbackState === MediaPlayer.PlayingState) {
                                    ringTonePlayer.pause()
                                } else {
                                    ringTonePlayer.source = resolveRingToneSource(appConfig.ringToneFile)
                                    ringTonePlayer.play()
                                }
                            }

                            contentItem: Label {
                                text: ringTonePlayer.playbackState === MediaPlayer.PlayingState ? "\u23F8" : "\u25B6"
                                font.pixelSize: 20
                                color: primaryColor
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }
                        }
                    }

                    // 文件选择对话框
                    FileDialog {
                        id: ringToneFileDialog
                        title: "Select Ring Tone"
                        nameFilters: ["Audio files (*.wav *.mp3 *.ogg *.flac *.aac)", "All files (*)"]
                        onAccepted: {
                            var filePath = selectedFile.toString()
                            // 去掉 file:// 前缀
                            if (filePath.startsWith("file://")) {
                                filePath = filePath.substring(7)
                            }
                            appConfig.ringToneFile = filePath
                        }
                    }

                    // 隐藏的 MediaPlayer 用于播放铃声预览
                    MediaPlayer {
                        id: ringTonePlayer
                        audioOutput: AudioOutput {}
                    }

                    // ── Section: Echo Cancellation ─────────────────
                    Label {
                        text: "Echo Cancellation"
                        font.pixelSize: 16
                        font.bold: true
                        color: primaryColor
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "Enable:"; color: textPrimary; Layout.fillWidth: true; font.pixelSize: 13 }
                        Switch {
                            checked: audioDeviceManager.echoCancellation
                            onToggled: audioDeviceManager.setEchoCancellation(checked)
                        }
                        Button {
                            text: "Calibrate"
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
                    anchors.margins: 24
                    spacing: 24

                    Label {
                        text: "Video Settings"
                        font.pixelSize: 22
                        font.bold: true
                        color: textPrimary
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        height: 1
                        color: dividerColor
                    }

                    Label {
                        text: "Camera"
                        font.pixelSize: 16
                        font.bold: true
                        color: primaryColor
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "Device:"; color: textPrimary; Layout.preferredWidth: 140; font.pixelSize: 13 }
                        ComboBox {
                            Layout.fillWidth: true
                            model: videoDeviceManager.cameraDevices
                            currentIndex: videoDeviceManager.currentCameraDevice
                            onActivated: videoDeviceManager.setCameraDevice(index)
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
                    anchors.margins: 24
                    spacing: 24

                    Label {
                        text: "Network Settings"
                        font.pixelSize: 22
                        font.bold: true
                        color: textPrimary
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        height: 1
                        color: dividerColor
                    }

                    // ── Section: DTMF ──────────────────────────────
                    Label {
                        text: "DTMF"
                        font.pixelSize: 16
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
                            checked: appConfig.dtmfMethod === "SIP_INFO"
                            Material.background: checked ? primaryColor : "transparent"
                            flat: !checked
                            onClicked: appConfig.dtmfMethod = "SIP_INFO"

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
                            checked: appConfig.dtmfMethod === "RFC2833"
                            Material.background: checked ? primaryColor : "transparent"
                            flat: !checked
                            onClicked: appConfig.dtmfMethod = "RFC2833"

                            contentItem: Label {
                                text: parent.text
                                font.pixelSize: 13
                                color: parent.checked ? "white" : textPrimary
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }
                        }
                    }

                    // ── Section: Encryption ────────────────────────
                    Label {
                        text: "Media Encryption"
                        font.pixelSize: 16
                        font.bold: true
                        color: primaryColor
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "Encryption:"; color: textPrimary; Layout.preferredWidth: 140; font.pixelSize: 13 }
                        ComboBox {
                            model: ["None", "SRTP", "ZRTP", "DTLS"]
                            currentIndex: model.indexOf(appConfig.mediaEncryption)
                            onCurrentTextChanged: appConfig.mediaEncryption = currentText
                            Layout.preferredWidth: 150
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "Encryption is mandatory"; color: textPrimary; Layout.fillWidth: true; font.pixelSize: 13 }
                        Switch {
                            checked: appConfig.encryptionMandatory
                            onToggled: appConfig.encryptionMandatory = checked
                        }
                    }

                    // ── Section: IPv6 ──────────────────────────────
                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "Allow IPv6"; color: textPrimary; Layout.fillWidth: true; font.pixelSize: 13 }
                        Switch {
                            checked: appConfig.allowIPv6
                            onToggled: appConfig.allowIPv6 = checked
                        }
                    }

                    // ── Section: Bandwidth Control ─────────────────
                    Label {
                        text: "Bandwidth Control"
                        font.pixelSize: 16
                        font.bold: true
                        color: primaryColor
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "Download limit (Kbit/s):"; color: textPrimary; Layout.preferredWidth: 180; font.pixelSize: 13 }
                        SpinBox {
                            from: 0; to: 10000; stepSize: 64
                            value: appConfig.downloadBandwidth
                            onValueModified: appConfig.downloadBandwidth = value
                            editable: true
                        }
                        Label { text: "0 = unlimited"; color: textSecondary; font.pixelSize: 11 }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "Upload limit (Kbit/s):"; color: textPrimary; Layout.preferredWidth: 180; font.pixelSize: 13 }
                        SpinBox {
                            from: 0; to: 10000; stepSize: 64
                            value: appConfig.uploadBandwidth
                            onValueModified: appConfig.uploadBandwidth = value
                            editable: true
                        }
                        Label { text: "0 = unlimited"; color: textSecondary; font.pixelSize: 11 }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "Enable adaptive rate control"; color: textPrimary; Layout.fillWidth: true; font.pixelSize: 13 }
                        Switch {
                            checked: appConfig.adaptiveRateControl
                            onToggled: appConfig.adaptiveRateControl = checked
                        }
                    }

                    // ── Section: Presence ──────────────────────────
                    Label {
                        text: "Presence"
                        font.pixelSize: 16
                        font.bold: true
                        color: primaryColor
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "RLS URI:"; color: textPrimary; Layout.preferredWidth: 140; font.pixelSize: 13 }
                        TextField {
                            Layout.fillWidth: true
                            text: appConfig.presenceRlsUri
                            placeholderText: "sips:rls@sip.example.com"
                            onTextChanged: appConfig.presenceRlsUri = text
                        }
                    }

                    // ── Section: Network protocol and Ports ────────
                    Label {
                        text: "Network Protocol and Ports"
                        font.pixelSize: 16
                        font.bold: true
                        color: primaryColor
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "SIP/UDP port:"; color: textPrimary; Layout.preferredWidth: 140; font.pixelSize: 13 }
                        Switch {
                            id: sipUdpSwitch
                            checked: appConfig.sipUdpPort > 0
                            onToggled: {
                                if (checked) {
                                    appConfig.sipUdpPort = 5060;
                                } else {
                                    appConfig.sipUdpPort = 0;
                                }
                            }
                        }
                        TextField {
                            id: sipUdpPortField
                            visible: sipUdpSwitch.checked
                            text: appConfig.sipUdpPort > 0 ? String(appConfig.sipUdpPort) : "5060"
                            placeholderText: "5060"
                            Layout.preferredWidth: 120
                            validator: IntValidator { bottom: 1024; top: 65535 }
                            
                            Connections {
                                target: appConfig
                                function onSipUdpPortChanged() {
                                    if (!sipUdpPortField.activeFocus) {
                                        sipUdpPortField.text = appConfig.sipUdpPort > 0 ? String(appConfig.sipUdpPort) : "5060";
                                    }
                                }
                            }
                            
                            onAccepted: {
                                var port = parseInt(text);
                                if (port >= 1024 && port <= 65535) {
                                    appConfig.sipUdpPort = port;
                                }
                            }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "SIP/TCP port:"; color: textPrimary; Layout.preferredWidth: 140; font.pixelSize: 13 }
                        Switch {
                            id: sipTcpSwitch
                            checked: appConfig.sipTcpPort > 0
                            onToggled: {
                                if (checked) {
                                    appConfig.sipTcpPort = 5060;
                                } else {
                                    appConfig.sipTcpPort = 0;
                                }
                            }
                        }
                        TextField {
                            id: sipTcpPortField
                            visible: sipTcpSwitch.checked
                            text: appConfig.sipTcpPort > 0 ? String(appConfig.sipTcpPort) : "5060"
                            placeholderText: "5060"
                            Layout.preferredWidth: 120
                            validator: IntValidator { bottom: 1024; top: 65535 }
                            
                            Connections {
                                target: appConfig
                                function onSipTcpPortChanged() {
                                    if (!sipTcpPortField.activeFocus) {
                                        sipTcpPortField.text = appConfig.sipTcpPort > 0 ? String(appConfig.sipTcpPort) : "5060";
                                    }
                                }
                            }
                            
                            onAccepted: {
                                var port = parseInt(text);
                                if (port >= 1024 && port <= 65535) {
                                    appConfig.sipTcpPort = port;
                                }
                            }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "Audio RTP port:"; color: textPrimary; Layout.preferredWidth: 140; font.pixelSize: 13 }
                        Switch {
                            id: audioRtpSwitch
                            checked: appConfig.audioRtpPort > 0
                            onToggled: {
                                if (checked) {
                                    appConfig.audioRtpPort = 7078;
                                } else {
                                    appConfig.audioRtpPort = 0;
                                }
                            }
                        }
                        TextField {
                            id: audioRtpPortField
                            visible: audioRtpSwitch.checked
                            text: appConfig.audioRtpPort > 0 ? String(appConfig.audioRtpPort) : "7078"
                            placeholderText: "7078"
                            Layout.preferredWidth: 120
                            validator: IntValidator { bottom: 1024; top: 65535 }
                            
                            Connections {
                                target: appConfig
                                function onAudioRtpPortChanged() {
                                    if (!audioRtpPortField.activeFocus) {
                                        audioRtpPortField.text = appConfig.audioRtpPort > 0 ? String(appConfig.audioRtpPort) : "7078";
                                    }
                                }
                            }
                            
                            onAccepted: {
                                var port = parseInt(text);
                                if (port >= 1024 && port <= 65535) {
                                    appConfig.audioRtpPort = port;
                                }
                            }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "Video RTP port:"; color: textPrimary; Layout.preferredWidth: 140; font.pixelSize: 13 }
                        Switch {
                            id: videoRtpSwitch
                            checked: appConfig.videoRtpPort > 0
                            onToggled: {
                                if (checked) {
                                    appConfig.videoRtpPort = 9078;
                                } else {
                                    appConfig.videoRtpPort = 0;
                                }
                            }
                        }
                        TextField {
                            id: videoRtpPortField
                            visible: videoRtpSwitch.checked
                            text: appConfig.videoRtpPort > 0 ? String(appConfig.videoRtpPort) : "9078"
                            placeholderText: "9078"
                            Layout.preferredWidth: 120
                            validator: IntValidator { bottom: 1024; top: 65535 }
                            
                            Connections {
                                target: appConfig
                                function onVideoRtpPortChanged() {
                                    if (!videoRtpPortField.activeFocus) {
                                        videoRtpPortField.text = appConfig.videoRtpPort > 0 ? String(appConfig.videoRtpPort) : "9078";
                                    }
                                }
                            }
                            
                            onAccepted: {
                                var port = parseInt(text);
                                if (port >= 1024 && port <= 65535) {
                                    appConfig.videoRtpPort = port;
                                }
                            }
                        }
                    }

                    // ── Section: Codecs ────────────────────────────
                    Label {
                        text: "Codecs"
                        font.pixelSize: 16
                        font.bold: true
                        color: primaryColor
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "G.729 (Audio)"; color: textPrimary; Layout.fillWidth: true; font.pixelSize: 13 }
                        Switch {
                            checked: appConfig.enableG729
                            onToggled: appConfig.enableG729 = checked
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "H.264 (Video)"; color: textPrimary; Layout.fillWidth: true; font.pixelSize: 13 }
                        Switch {
                            checked: appConfig.enableH264
                            onToggled: appConfig.enableH264 = checked
                        }
                    }

                    Item { Layout.preferredHeight: 20 }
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
                    anchors.margins: 24
                    spacing: 24

                    Label {
                        text: "General Settings"
                        font.pixelSize: 22
                        font.bold: true
                        color: textPrimary
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        height: 1
                        color: dividerColor
                    }

                    Label {
                        text: "Auto Answer"
                        font.pixelSize: 16
                        font.bold: true
                        color: primaryColor
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "Enable Auto Answer"; color: textPrimary; Layout.fillWidth: true; font.pixelSize: 13 }
                        Switch {
                            checked: appConfig.autoAnswerEnabled
                            onToggled: appConfig.autoAnswerEnabled = checked
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        enabled: appConfig.autoAnswerEnabled
                        Label { text: "Delay (seconds):"; color: textPrimary; Layout.fillWidth: true; font.pixelSize: 13 }
                        SpinBox {
                            from: 1; to: 30
                            value: appConfig.autoAnswerDelay
                            onValueModified: appConfig.autoAnswerDelay = value
                        }
                    }

                    // ── Save Button ─────────────────────────────────
                    Rectangle {
                        Layout.fillWidth: true
                        height: 1
                        color: dividerColor
                    }

                    Button {
                        text: "Save Settings"
                        Layout.alignment: Qt.AlignHCenter
                        Layout.preferredWidth: 180
                        Layout.preferredHeight: 44
                        Material.background: primaryColor
                        Material.foreground: "white"
                        font.pixelSize: 14
                        font.bold: true
                        onClicked: appConfig.save()
                    }

                    Item { Layout.preferredHeight: 20 }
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
