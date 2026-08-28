import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Voice9Phone

ApplicationWindow {
    id: mainWindow
    width: 900
    height: 650
    minimumWidth: 700
    minimumHeight: 500
    visible: true
    title: "Voice9 Phone"

    Material.theme: Material.Light
    Material.accent: Material.Blue

    // 通话界面覆盖层
    CallView {
        id: callOverlay
        z: 100
        anchors.fill: parent
        visible: callManager.hasActiveCall
    }

    // 来电右下角弹窗（振铃时自动弹出，含接听/挂断按钮与铃声）
    IncomingCallPopup {
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        // 左侧导航栏
        Rectangle {
            Layout.preferredWidth: 72
            Layout.fillHeight: true
            color: "#2C3E50"

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 0
                spacing: 0

                // 应用 Logo
                Rectangle {
                    Layout.preferredHeight: 72
                    Layout.fillWidth: true
                    color: "#1A252F"

                    Label {
                        anchors.centerIn: parent
                        text: "V9"
                        font.pixelSize: 24
                        font.bold: true
                        color: "white"
                    }
                }

                Item { Layout.preferredHeight: 16 }

                // 导航按钮
                NavButton {
                    id: navDialer
                    iconText: "\u260E"  // 电话图标
                    label: "Dialer"
                    checked: true
                    Layout.fillWidth: true
                    onClicked: {
                        stackView.currentIndex = 0
                        setAllNavUnchecked()
                        checked = true
                    }
                }

                NavButton {
                    id: navContacts
                    iconText: "\u2630"  // 联系人
                    label: "Contacts"
                    Layout.fillWidth: true
                    onClicked: {
                        stackView.currentIndex = 1
                        setAllNavUnchecked()
                        checked = true
                    }
                }

                NavButton {
                    id: navHistory
                    iconText: "\u23F0"  // 历史记录
                    label: "History"
                    Layout.fillWidth: true
                    onClicked: {
                        stackView.currentIndex = 2
                        setAllNavUnchecked()
                        checked = true
                    }
                }

                Item { Layout.fillHeight: true }

                // 设置按钮
                NavButton {
                    id: navSettings
                    iconText: "\u2699"  // 设置
                    label: "Settings"
                    Layout.fillWidth: true
                    onClicked: {
                        stackView.currentIndex = 3
                        setAllNavUnchecked()
                        checked = true
                    }
                }
            }
        }

        // 右侧内容区
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            // 顶部状态栏
            CallStatusBar {
                Layout.fillWidth: true
                Layout.preferredHeight: 48
            }

            // 内容 StackView
            StackLayout {
                id: stackView
                Layout.fillWidth: true
                Layout.fillHeight: true

                DialerView {}
                ContactsView {}
                HistoryView {}
                SettingsView {}
            }
        }
    }

    function setAllNavUnchecked() {
        navDialer.checked = false
        navContacts.checked = false
        navHistory.checked = false
        navSettings.checked = false
    }
}
