import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Voice9Phone

ApplicationWindow {
    id: mainWindow
    width: 960
    height: 680
    minimumWidth: 760
    minimumHeight: 520
    visible: true
    title: "Voice9 Phone"

    // 关闭窗口时隐藏到系统托盘，程序继续在后台运行（类似微信）
    onClosing: function(close) {
        close.accepted = false
        trayManager.hideWindow()
    }

    Material.theme: Material.Light
    Material.accent: "#14B8A6"

    // ─── 全局样式常量 ───────────────────────────────────────────────
    readonly property color primaryColor: "#14B8A6"
    readonly property color successColor: "#2ECC71"
    readonly property color errorColor: "#E74C3C"
    readonly property color warningColor: "#F39C12"
    readonly property color textPrimary: "#2C3E50"
    readonly property color textSecondary: "#78848D"
    readonly property color bgLight: "#F7F9FB"
    readonly property color cardBg: "#FFFFFF"
    readonly property color borderColor: "#E8ECF0"
    readonly property color dividerColor: "#DDE2E6"

    // 通话界面覆盖层
    CallView {
        id: callOverlay
        z: 100
        anchors.fill: parent
        visible: callManager.hasActiveCall
    }

    // 来电右下角弹窗
    IncomingCallPopup {
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        // ─── 左侧导航栏（深色 + 圆角图标按钮）───────────────────────
        Rectangle {
            Layout.preferredWidth: 72
            Layout.fillHeight: true
            color: "#6B7280"

            ColumnLayout {
                anchors.fill: parent
                spacing: 6

                // Logo 区域
                Rectangle {
                    Layout.preferredHeight: 68
                    Layout.fillWidth: true
                    color: "#5B6470"

                    Label {
                        anchors.centerIn: parent
                        text: "V9"
                        font.pixelSize: 22
                        font.bold: true
                        font.letterSpacing: 1
                        color: "#FFFFFF"
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    height: 1
                    color: "#7B8490"
                }

                Item { Layout.preferredHeight: 12 }

                // 导航按钮
                NavButton {
                    id: navDialer
                    iconSourceGray: "qrc:/icons/nav_dialer_gray.svg"
                    iconSourceWhite: "qrc:/icons/nav_dialer_white.svg"
                    label: "Dialer"
                    navChecked: true
                    Layout.fillWidth: true
                    onClicked: {
                        stackView.currentIndex = 0
                        setAllNavUnchecked()
                        navChecked = true
                    }
                }

                NavButton {
                    id: navContacts
                    iconSourceGray: "qrc:/icons/nav_contacts_gray.svg"
                    iconSourceWhite: "qrc:/icons/nav_contacts_white.svg"
                    label: "Contacts"
                    Layout.fillWidth: true
                    onClicked: {
                        stackView.currentIndex = 1
                        setAllNavUnchecked()
                        navChecked = true
                    }
                }

                NavButton {
                    id: navHistory
                    iconSourceGray: "qrc:/icons/nav_history_gray.svg"
                    iconSourceWhite: "qrc:/icons/nav_history_white.svg"
                    label: "History"
                    Layout.fillWidth: true
                    onClicked: {
                        stackView.currentIndex = 2
                        setAllNavUnchecked()
                        navChecked = true
                    }
                }

                Item { Layout.fillHeight: true }

                NavButton {
                    id: navSettings
                    iconSourceGray: "qrc:/icons/nav_settings_gray.svg"
                    iconSourceWhite: "qrc:/icons/nav_settings_white.svg"
                    label: "Settings"
                    Layout.fillWidth: true
                    onClicked: {
                        stackView.currentIndex = 3
                        setAllNavUnchecked()
                        navChecked = true
                    }
                }
            }
        }

        // ── 右侧内容区 ─────────────────────────────────────────────
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            // 顶部状态栏
            CallStatusBar {
                Layout.fillWidth: true
                Layout.preferredHeight: 44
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
        navDialer.navChecked = false
        navContacts.navChecked = false
        navHistory.navChecked = false
        navSettings.navChecked = false
    }
}
