import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtMultimedia

Item {
    id: settingsView

    // 当前正在编辑的账号 ID，空字符串表示新增
    property string editingAccountId: ""

    // SIP 注册状态常量（对应 SipAccount::RegState 枚举值）
    readonly property int regStateUnregistered: 0
    readonly property int regStateRegistering: 1
    readonly property int regStateRegistered: 2
    readonly property int regStateFailed: 3

    Flickable {
        anchors.fill: parent
        contentHeight: settingsColumn.height + 32
        clip: true

        ColumnLayout {
            id: settingsColumn
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: 16
            spacing: 20

            Label {
                text: "设置"
                font.pixelSize: 24
                font.bold: true
            }

            // ── SIP 账户设置 ─────────────────────────────────────────────
            GroupBox {
                title: "SIP 账号"
                Layout.fillWidth: true

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 12

                    // 账号列表：绿点(在线状态) + 名称 + 服务器地址(transport:server) + 删除
                    // 账号超过 8 个时固定可视高度并出现滚动条
                    ListView {
                        Layout.fillWidth: true
                        implicitHeight: {
                            var n = Math.min(accountManager.count, 8)
                            return n * 48 + Math.max(0, n - 1) * 12
                        }
                        clip: true
                        spacing: 12
                        model: accountManager

                        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                        delegate: Rectangle {
                            width: ListView.view.width
                            height: 48
                            radius: 8
                            color: "#F2F5F8"

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 12
                                anchors.rightMargin: 12
                                spacing: 16

                                // 注册状态指示点：与状态栏左上角样式一致
                                Rectangle {
                                    width: 10
                                    height: 10
                                    radius: 5
                                    color: {
                                        if (regState === regStateRegistered) return "#2ECC71"
                                        if (regState === regStateFailed) return "#E74C3C"
                                        return "#95A5A6"
                                    }
                                }

                                // 账号名：显示名优先，未配置则显示用户名；超长省略号截断，
                                // 避免旧数据/超长账号把右侧注册开关和删除按钮挤出可视区
                                Label {
                                    Layout.maximumWidth: 160
                                    text: displayName !== "" ? displayName : username
                                    font.bold: true
                                    font.pixelSize: 14
                                    color: "#2C3E50"
                                    elide: Text.ElideRight
                                }

                                Item { Layout.fillWidth: true }

                                // 服务器单独一列：sip:username@server(transport)，超长省略号截断
                                Label {
                                    Layout.maximumWidth: 280
                                    Layout.rightMargin: 48
                                    text: "sip:" + username + "@" + server
                                          + "(" + transport.toLowerCase() + ")"
                                    font.pixelSize: 12
                                    color: "#78848D"
                                    elide: Text.ElideRight
                                }

                                // 注册/取消注册开关：滑动式 Switch（iOS 风格）
                                Switch {
                                    id: regSwitch
                                    text: "注册"
                                    font.pixelSize: 12
                                    // 注册中/已注册视为开启；取消注册或失败为关闭（可重试）
                                    checked: regState === regStateRegistered
                                             || regState === regStateRegistering
                                    onClicked: {
                                        if (checked) {
                                            accountManager.reRegister(accountId)
                                        } else {
                                            accountManager.unregisterAccount(accountId)
                                        }
                                    }

                                    // 定制滑动轨道与圆球，贴近 iOS 开关观感
                                    indicator: Rectangle {
                                        implicitWidth: 40
                                        implicitHeight: 22
                                        x: regSwitch.leftPadding
                                        y: parent.height / 2 - height / 2
                                        radius: 11
                                        color: regSwitch.checked ? "#2ECC71" : "#E0E5E9"
                                        border.color: regSwitch.checked ? "#2ECC71" : "#BDC3C7"

                                        // 滑动圆球（含按压缩小动画）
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

                                // 编辑账号（填入表单）
                                Button {
                                    text: "编辑"
                                    flat: true
                                    Material.foreground: Material.Blue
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

                                // 删除账号（单个）
                                Button {
                                    text: "删除"
                                    flat: true
                                    Material.foreground: Material.Red
                                    onClicked: accountManager.removeAccount(accountId)
                                }
                            }
                        }
                    }

                    Label {
                        visible: accountManager.count === 0
                        text: "暂无账号，点击下方“添加账号”注册"
                        color: "#78848D"
                        font.pixelSize: 12
                    }

                    // 展开/收起添加账号表单
                    Button {
                        text: addForm.visible ? "收起" : "+ 添加账号"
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

                    // 添加账号表单
                    ColumnLayout {
                        id: addForm
                        visible: false
                        spacing: 10
                        Layout.fillWidth: true

                        GridLayout {
                            columns: 2
                            columnSpacing: 16
                            rowSpacing: 10
                            Layout.fillWidth: true

                            Label { text: "注册地址:" }
                            TextField {
                                id: newServer
                                Layout.fillWidth: true
                                placeholderText: "sip.example.com:5060"
                                maximumLength: 32    // 域名/IP:端口，实际场景 32 足够
                            }

                            Label { text: "用户名:" }
                            TextField {
                                id: newUsername
                                Layout.fillWidth: true
                                placeholderText: "username"
                                maximumLength: 18    // 分机号/用户名
                            }

                            Label { text: "密码:" }
                            TextField {
                                id: newPassword
                                Layout.fillWidth: true
                                placeholderText: "password"
                                echoMode: TextInput.Password
                            }

                            Label { text: "显示名称(可选):" }
                            TextField {
                                id: newDisplayName
                                Layout.fillWidth: true
                                placeholderText: "display name"
                                maximumLength: 18    // 显示名过长会撑爆状态栏下拉/账号列表
                            }

                            Label { text: "传输协议:" }
                            ComboBox {
                                id: newTransport
                                Layout.fillWidth: true
                                model: ["UDP", "TCP", "TLS"]
                                currentIndex: 1
                            }
                        }

                        RowLayout {
                            Layout.alignment: Qt.AlignRight
                            spacing: 10

                            Button {
                                text: "取消"
                                flat: true
                                onClicked: addForm.visible = false
                            }
                            Button {
                                text: editingAccountId !== "" ? "保存修改" : "添加并注册"
                                Material.background: Material.Green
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
                }
            }

            // ─── 音频参数设置 ─────────────────────────────────────────────
            GroupBox {
                title: "音频参数"
                Layout.fillWidth: true

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 16

                    // 播放设备
                    RowLayout {
                        Label {
                            text: "播放设备:"
                            Layout.preferredWidth: 120
                        }
                        ComboBox {
                            Layout.fillWidth: true
                            model: audioDeviceManager.playbackDevices
                            currentIndex: audioDeviceManager.currentPlaybackDevice
                            onActivated: audioDeviceManager.setPlaybackDevice(index)
                        }
                    }

                    // 播放增益
                    RowLayout {
                        Label {
                            text: "播放增益:"
                            Layout.preferredWidth: 120
                        }
                        Slider {
                            Layout.fillWidth: true
                            from: 0
                            to: 100
                            value: 80
                        }
                    }

                    // 采集设备
                    RowLayout {
                        Label {
                            text: "采集设备:"
                            Layout.preferredWidth: 120
                        }
                        ComboBox {
                            Layout.fillWidth: true
                            model: audioDeviceManager.captureDevices
                            currentIndex: audioDeviceManager.currentCaptureDevice
                            onActivated: audioDeviceManager.setCaptureDevice(index)
                        }
                    }

                    // 采集增益
                    RowLayout {
                        Label {
                            text: "采集增益:"
                            Layout.preferredWidth: 120
                        }
                        Slider {
                            Layout.fillWidth: true
                            from: 0
                            to: 100
                            value: 80
                        }
                    }

                    // 采集电平指示
                    RowLayout {
                        Label {
                            text: "采集电平:"
                            Layout.preferredWidth: 120
                        }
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
                                color: audioDeviceManager.captureLevel > 80 ? "#E74C3C" :
                                       audioDeviceManager.captureLevel > 50 ? "#F39C12" : "#2ECC71"

                                Behavior on width {
                                    NumberAnimation { duration: 100 }
                                }
                            }
                        }
                    }

                    // 回铃音设备
                    RowLayout {
                        Label {
                            text: "回铃音设备:"
                            Layout.preferredWidth: 120
                        }
                        ComboBox {
                            Layout.fillWidth: true
                            model: audioDeviceManager.playbackDevices
                            currentIndex: audioDeviceManager.currentPlaybackDevice
                            onActivated: audioDeviceManager.setPlaybackDevice(index)
                        }
                    }

                    // 回铃音
                    RowLayout {
                        Label {
                            text: "回铃音:"
                            Layout.preferredWidth: 120
                        }
                        TextField {
                            Layout.fillWidth: true
                            text: "ring.wav"
                            readOnly: true
                        }
                        Button {
                            text: "▶"
                            onClicked: {
                                // 播放测试铃声
                                console.log("Play ring tone")
                            }
                        }
                    }

                    // 回声消除
                    RowLayout {
                        Label {
                            text: "启用回声消除:"
                            Layout.fillWidth: true
                        }
                        Switch {
                            checked: audioDeviceManager.echoCancellation
                            onToggled: audioDeviceManager.setEchoCancellation(checked)
                        }
                        Button {
                            text: "校准"
                            onClicked: {
                                console.log("Start echo calibration")
                            }
                        }
                    }
                }
            }

            // ─── 自动应答设置 ─────────────────────────────────────────────
            GroupBox {
                title: "自动应答"
                Layout.fillWidth: true

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 12

                    RowLayout {
                        Label {
                            text: "启用自动应答"
                            Layout.fillWidth: true
                        }
                        Switch {
                            checked: appConfig.autoAnswerEnabled
                            onToggled: appConfig.autoAnswerEnabled = checked
                        }
                    }

                    RowLayout {
                        enabled: appConfig.autoAnswerEnabled
                        Label {
                            text: "应答延迟 (秒):"
                            Layout.fillWidth: true
                        }
                        SpinBox {
                            from: 1
                            to: 30
                            value: appConfig.autoAnswerDelay
                            onValueModified: appConfig.autoAnswerDelay = value
                        }
                    }
                }
            }

            // ─── 视频设备设置 ─────────────────────────────────────────────
            GroupBox {
                title: "视频设备"
                Layout.fillWidth: true

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 12

                    RowLayout {
                        Label {
                            text: "摄像头:"
                            Layout.preferredWidth: 100
                        }
                        ComboBox {
                            Layout.fillWidth: true
                            model: videoDeviceManager.cameraDevices
                            currentIndex: videoDeviceManager.currentCameraDevice
                            onActivated: videoDeviceManager.setCameraDevice(index)
                        }
                    }
                }
            }

            // ─── 编解码器设置 ─────────────────────────────────────────────
            GroupBox {
                title: "编解码器"
                Layout.fillWidth: true

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 12

                    RowLayout {
                        Label {
                            text: "G.729 (音频)"
                            Layout.fillWidth: true
                        }
                        Switch {
                            checked: appConfig.enableG729
                            onToggled: appConfig.enableG729 = checked
                        }
                    }

                    RowLayout {
                        Label {
                            text: "H.264 (视频)"
                            Layout.fillWidth: true
                        }
                        Switch {
                            checked: appConfig.enableH264
                            onToggled: appConfig.enableH264 = checked
                        }
                    }
                }
            }

            // ─── 保存按钮 ─────────────────────────────────────────────────
            Button {
                text: "保存设置"
                Layout.alignment: Qt.AlignHCenter
                Material.background: Material.accent
                onClicked: appConfig.save()
            }

            Item { Layout.preferredHeight: 20 }
        }
    }

    Component.onCompleted: {
        // 进入设置页面时启动电平监测
        audioDeviceManager.startLevelMonitor()
    }

    Component.onDestruction: {
        // 离开设置页面时停止电平监测
        audioDeviceManager.stopLevelMonitor()
    }
}
