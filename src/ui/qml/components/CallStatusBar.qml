import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Rectangle {
    id: statusBar
    color: "#ECF0F1"
    border.color: "#BDC3C7"
    border.width: 0.5

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 16
        anchors.rightMargin: 16
        spacing: 12

        // 默认外呼账号切换（多账号）：左上角点击弹菜单切换，绿点跟随其注册状态
        RowLayout {
            spacing: 8

            Rectangle {
                width: 10
                height: 10
                radius: 5
                color: {
                    // defaultAccountRegState：0=未注册 1=注册中 2=已注册 3=注册失败
                    if (accountManager.defaultAccountRegState === 2) return "#2ECC71"
                    if (accountManager.defaultAccountRegState === 3) return "#E74C3C"
                    return "#95A5A6"
                }
            }

            Label {
                visible: accountManager.count === 0
                text: "Not configured"
                font.pixelSize: 13
                color: "#2C3E50"
            }

            // 轻量账号切换器：点击弹菜单选账号，不占焦点、无高亮框
            // （原生 ComboBox 获得焦点后 Material 主题会绘制高亮边框，不合适状态栏）
            Item {
                id: accountSwitcher
                visible: accountManager.count > 0
                implicitWidth: currentLabel.implicitWidth + 6
                implicitHeight: 32

                // JS 辅助：取指定行账号的显示名（显示名优先，回退用户名）
                function displayNameAt(i) {
                    return accountManager.displayNameAt(i)
                }
                function accountIdAt(i) {
                    return accountManager.accountIdAt(i)
                }
                function defaultIndex() {
                    var defId = accountManager.defaultAccountId
                    for (var i = 0; i < accountManager.count; ++i) {
                        if (accountIdAt(i) === defId) return i
                    }
                    return 0
                }

                RowLayout {
                    anchors.fill: parent
                    spacing: 4

                    Label {
                        id: currentLabel
                        Layout.alignment: Qt.AlignVCenter
                        text: accountManager.count > 0
                              ? accountSwitcher.displayNameAt(accountSwitcher.defaultIndex())
                              : ""
                        font.pixelSize: 13
                        color: "#2C3E50"
                    }
                }

                MouseArea {
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: accountMenu.open()
                }

                Menu {
                    id: accountMenu
                    y: parent.height
                    // 宽度按最长账号名估算（Material 隐式宽度偏宽），紧凑贴合内容
                    width: {
                        var w = 0
                        for (var i = 0; i < accountManager.count; ++i) {
                            w = Math.max(w, accountSwitcher.displayNameAt(i).length)
                        }
                        return Math.min(128, Math.max(90, w * 10 + 40))
                    }
                    topPadding: 2
                    bottomPadding: 2

                    // 账号超过 8 个时固定可视高度并出现滚动条
                    contentItem: ListView {
                        id: menuListView
                        implicitHeight: Math.min(accountManager.count, 8) * 34
                        clip: true
                        model: accountManager.count

                        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                        delegate: MenuItem {
                            width: menuListView.width
                            text: accountSwitcher.displayNameAt(index)
                            font.pixelSize: 13
                            // 选中项文字加粗
                            font.bold: index === accountSwitcher.defaultIndex()
                            // 显式压低行高：Material 隐式高度不完全由 padding 决定
                            implicitHeight: 34
                            topPadding: 0
                            bottomPadding: 0
                            leftPadding: 12
                            rightPadding: 12
                            // 选中项蓝色高亮背景 + 左侧指示条；非选中项保留悬停反馈
                            background: Rectangle {
                                color: index === accountSwitcher.defaultIndex()
                                       ? "#E3EDF8"
                                       : (parent.hovered ? "#F0F3F5" : "transparent")
                                radius: 4
                                Rectangle {
                                    visible: index === accountSwitcher.defaultIndex()
                                    width: 3
                                    height: parent.height - 8
                                    radius: 1.5
                                    anchors.left: parent.left
                                    anchors.verticalCenter: parent.verticalCenter
                                    color: "#4A90D9"
                                }
                            }
                            onClicked: {
                                var id = accountSwitcher.accountIdAt(index)
                                if (id !== "") {
                                    accountManager.defaultAccountId = id
                                }
                                // contentItem 是自定义 ListView 时 Menu 不会自动关闭，需手动关闭
                                accountMenu.close()
                            }
                        }
                    }
                }
            }
        }

        Item { Layout.fillWidth: true }

        // 通话状态
        Label {
            text: callManager.callStateText
            font.pixelSize: 13
            color: callManager.hasActiveCall ? "#E74C3C" : "#7F8C8D"
            visible: callManager.hasActiveCall
        }

        // 当前注册账号
        Label {
            text: app.account && app.account.sipUri !== "" ? app.account.sipUri : "Not configured"
            font.pixelSize: 12
            color: "#7F8C8D"
        }
    }
}
