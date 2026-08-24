import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtMultimedia

Item {
    id: settingsView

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
                title: "SIP 账户"
                Layout.fillWidth: true

                GridLayout {
                    columns: 2
                    columnSpacing: 16
                    rowSpacing: 12
                    anchors.fill: parent

                    Label { text: "注册地址:" }
                    TextField {
                        Layout.fillWidth: true
                        text: appConfig.sipServer
                        placeholderText: "sip.example.com:5060"
                        onEditingFinished: appConfig.sipServer = text
                    }

                    Label { text: "用户名:" }
                    TextField {
                        Layout.fillWidth: true
                        text: appConfig.sipUsername
                        placeholderText: "username"
                        onEditingFinished: appConfig.sipUsername = text
                    }

                    // 显示名称（可选，参考 Linphone）：非空时注册标识为 "名称" <sip:...>
                    Label { text: "显示名称(可选):" }
                    TextField {
                        Layout.fillWidth: true
                        text: appConfig.sipDisplayName
                        placeholderText: "display name"
                        onEditingFinished: appConfig.sipDisplayName = text
                    }

                    Label { text: "密码:" }
                    TextField {
                        Layout.fillWidth: true
                        text: appConfig.sipPassword
                        placeholderText: "password"
                        echoMode: TextInput.Password
                        onEditingFinished: appConfig.sipPassword = text
                    }

                    Label { text: "传输协议:" }
                    ComboBox {
                        Layout.fillWidth: true
                        model: ["UDP", "TCP", "TLS"]
                        // currentIndex 早期求值时模型可能未就绪导致空白，
                        // 组件完成后显式同步一次；后续配置变化靠绑定自动跟随
                        currentIndex: indexOfValue(appConfig.transport)
                        Component.onCompleted: currentIndex = indexOfValue(appConfig.transport)
                        onActivated: appConfig.transport = currentText
                    }
                }
            }

            // 注册/注销切换按钮
            Button {
                Layout.alignment: Qt.AlignHCenter
                Layout.preferredWidth: 200
                font.pixelSize: 16
                font.bold: true

                // 未填写账号信息时不可用；注册过程中禁用，避免重复点击
                enabled: appConfig.sipServer !== "" && appConfig.sipUsername !== ""
                         && app.sipRegState !== regStateRegistering

                text: {
                    if (app.sipRegState === regStateRegistered) return "Unregister"
                    if (app.sipRegState === regStateRegistering) return "Registering..."
                    if (app.sipRegState === regStateFailed) return "Re-register"
                    return "Register"
                }

                Material.background: {
                    if (app.sipRegState === regStateRegistered) return Material.Red
                    if (app.sipRegState === regStateFailed) return Material.Orange
                    return Material.Green
                }

                onClicked: {
                    if (app.sipRegState === regStateRegistered) {
                        app.unregisterSipAccount()
                    } else {
                        app.registerSipAccount()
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
