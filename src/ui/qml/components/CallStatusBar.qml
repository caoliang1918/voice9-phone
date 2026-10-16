import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Voice9Phone

Rectangle {
    id: statusBar
    color: Theme.contentBg

    // 底部分隔线
    Rectangle {
        anchors.bottom: parent.bottom
        width: parent.width
        height: 1
        color: Theme.divider
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 16
        anchors.rightMargin: 16
        spacing: 12

        // 默认外呼账号切换（多账号）：左上角点击弹菜单切换，绿点跟随其注册状态
        RowLayout {
            spacing: 8

            // 注册状态指示点
            Rectangle {
                width: 10
                height: 10
                radius: 5
                color: {
                    if (accountManager.defaultAccountRegState === 2) return Theme.success
                    if (accountManager.defaultAccountRegState === 3) return Theme.danger
                    return Theme.textMuted
                }

                // Windows 上 color 绑定变化不触发立即重绘，用 Behavior 强制刷新
                Behavior on color {
                    ColorAnimation { duration: 0 }
                }
            }

            Label {
                visible: accountManager.count === 0
                text: "Not configured"
                font.pixelSize: 13
                color: Theme.textSecondary
            }

            // 轻量账号切换器
            Item {
                id: accountSwitcher
                visible: accountManager.count > 0
                implicitWidth: switcherRow.implicitWidth + 16
                implicitHeight: 30

                // 版本号：accountInfoChanged 时递增，强制菜单重建以刷新 displayName
                property int _version: 0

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

                // 悬停胶囊底
                Rectangle {
                    anchors.fill: parent
                    radius: 8
                    color: switcherArea.containsMouse ? Theme.cardHover : "transparent"

                    Behavior on color { ColorAnimation { duration: 100 } }
                }

                RowLayout {
                    id: switcherRow
                    anchors.centerIn: parent
                    spacing: 6

                    Label {
                        id: currentLabel
                        Layout.alignment: Qt.AlignVCenter
                        text: accountManager.count > 0
                              ? accountSwitcher.displayNameAt(accountSwitcher.defaultIndex())
                              : ""
                        font.pixelSize: 13
                        font.weight: Font.DemiBold
                        color: Theme.textPrimary
                    }

                    // 下拉箭头
                    Image {
                        Layout.alignment: Qt.AlignVCenter
                        width: 14
                        height: 14
                        sourceSize: Qt.size(14, 14)
                        source: "qrc:/icons/chevron_down.svg"
                    }
                }

                Connections {
                    target: accountManager
                    function onAccountInfoChanged() {
                        // 账号信息变化时强制刷新标签文本
                        currentLabel.text = accountManager.count > 0
                                              ? accountSwitcher.displayNameAt(accountSwitcher.defaultIndex())
                                              : "";
                        // 递增版本号，强制 Menu 重建以刷新 displayName
                        accountSwitcher._version++;
                    }
                    function onDefaultAccountIdChanged() {
                        // 切换默认账号时刷新标签文本
                        currentLabel.text = accountManager.count > 0
                                              ? accountSwitcher.displayNameAt(accountSwitcher.defaultIndex())
                                              : "";
                    }
                }

                MouseArea {
                    id: switcherArea
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: accountMenu.open()
                }

                Menu {
                    id: accountMenu
                    y: parent.height + 4
                    Material.background: Theme.card
                    width: {
                        var w = 0
                        for (var i = 0; i < accountManager.count; ++i) {
                            w = Math.max(w, accountSwitcher.displayNameAt(i).length)
                        }
                        return Math.min(160, Math.max(110, w * 10 + 48))
                    }
                    topPadding: 4
                    bottomPadding: 4

                    // 版本号变化时重建菜单内容，确保 displayName 是最新的
                    // 用数组 model：_version 变化时数组引用改变，强制 Repeater 重建
                    Repeater {
                        model: [accountSwitcher._version, accountManager.count]
                        MenuItem {
                            width: accountMenu.width
                            text: accountSwitcher.displayNameAt(index)
                            font.pixelSize: 13
                            font.bold: index === accountSwitcher.defaultIndex()
                            implicitHeight: 34
                            topPadding: 0
                            bottomPadding: 0
                            leftPadding: 14
                            rightPadding: 12
                            background: Rectangle {
                                color: index === accountSwitcher.defaultIndex()
                                       ? Theme.accentSoft
                                       : (parent.hovered ? Theme.cardHover : "transparent")
                                radius: 6
                                Rectangle {
                                    visible: index === accountSwitcher.defaultIndex()
                                    width: 3
                                    height: parent.height - 10
                                    radius: 1.5
                                    anchors.left: parent.left
                                    anchors.leftMargin: 3
                                    anchors.verticalCenter: parent.verticalCenter
                                    color: Theme.accent
                                }
                            }
                            onClicked: {
                                var id = accountSwitcher.accountIdAt(index)
                                if (id !== "") {
                                    accountManager.defaultAccountId = id
                                }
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
            font.pixelSize: 12
            font.weight: Font.DemiBold
            color: callManager.hasActiveCall ? Theme.danger : Theme.textSecondary
            visible: callManager.hasActiveCall
        }

        // 当前默认账号 SIP URI（含传输协议）
        Label {
            text: {
                var id = accountManager.defaultAccountId
                if (id === "") return "Not configured"
                var transport = accountManager.defaultAccountTransport
                var uri = "sip:" + id
                if (transport !== "") {
                    uri += "(" + transport.toLowerCase() + ")"
                }
                return uri
            }
            font.pixelSize: 12
            color: Theme.textSecondary
        }
    }
}
