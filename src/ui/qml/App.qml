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
    color: Theme.contentBg

    // 关闭窗口时隐藏到系统托盘，程序继续在后台运行（类似微信）
    onClosing: function(close) {
        close.accepted = false
        trayManager.hideWindow()
    }

    // 浅色 Material 主题；颜色统一由 Theme 单例提供。
    // 注意：不要在窗口上设置 Material.background，Material 风格会把它当作所有按钮的底色
    Material.theme: Material.Light
    Material.accent: Theme.accent
    Material.primary: Theme.accent
    Material.foreground: Theme.textPrimary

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

        // ─── 左侧导航栏（白底 + 圆角选中底）────────────────────────
        Rectangle {
            Layout.preferredWidth: 72
            Layout.fillHeight: true
            color: Theme.sidebar

            // 与内容区的分隔线
            Rectangle {
                anchors.right: parent.right
                width: 1
                height: parent.height
                color: Theme.divider
            }

            ColumnLayout {
                anchors.fill: parent
                spacing: 4

                // Logo 区域：圆角方块徽标
                Item {
                    Layout.preferredHeight: 68
                    Layout.fillWidth: true

                    Rectangle {
                        anchors.centerIn: parent
                        width: 40
                        height: 40
                        radius: 12
                        color: Theme.accent

                        Label {
                            anchors.centerIn: parent
                            text: "V9"
                            font.pixelSize: 15
                            font.bold: true
                            font.letterSpacing: 1
                            color: Theme.accentText
                        }
                    }
                }

                Item { Layout.preferredHeight: 8 }

                // 导航按钮：选中态直接绑定当前页索引
                NavButton {
                    iconSource: "qrc:/icons/nav_dialer_gray.svg"
                    iconSourceActive: "qrc:/icons/nav_dialer_active.svg"
                    label: "Dialer"
                    navChecked: stackView.currentIndex === 0
                    Layout.fillWidth: true
                    onClicked: stackView.currentIndex = 0
                }

                NavButton {
                    iconSource: "qrc:/icons/nav_contacts_gray.svg"
                    iconSourceActive: "qrc:/icons/nav_contacts_active.svg"
                    label: "Contacts"
                    navChecked: stackView.currentIndex === 1
                    Layout.fillWidth: true
                    onClicked: stackView.currentIndex = 1
                }

                NavButton {
                    iconSource: "qrc:/icons/nav_history_gray.svg"
                    iconSourceActive: "qrc:/icons/nav_history_active.svg"
                    label: "History"
                    navChecked: stackView.currentIndex === 2
                    Layout.fillWidth: true
                    onClicked: stackView.currentIndex = 2
                }

                Item { Layout.fillHeight: true }

                NavButton {
                    iconSource: "qrc:/icons/nav_settings_gray.svg"
                    iconSourceActive: "qrc:/icons/nav_settings_active.svg"
                    label: "Settings"
                    navChecked: stackView.currentIndex === 3
                    Layout.fillWidth: true
                    onClicked: stackView.currentIndex = 3
                }

                Item { Layout.preferredHeight: 8 }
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
}
