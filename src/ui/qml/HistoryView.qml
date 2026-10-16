import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Voice9Phone

Item {
    id: historyView

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 24
        spacing: 16

        // 标题和清空按钮
        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            Label {
                text: "Call History"
                font.pixelSize: 22
                font.bold: true
                color: Theme.textPrimary
            }

            Item { Layout.fillWidth: true }

            Button {
                text: "Clear All"
                flat: true
                visible: historyList.count > 0
                Material.foreground: Theme.danger
                font.pixelSize: 13
                onClicked: callHistoryModel.clear()
            }
        }

        Rectangle {
            Layout.fillWidth: true
            height: 1
            color: Theme.divider
        }

        // 通话记录列表
        ListView {
            id: historyList
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: callHistoryModel
            spacing: 6

            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

            delegate: Rectangle {
                width: historyList.width
                height: 64
                radius: 12
                color: mouseArea.containsMouse ? Theme.cardHover : Theme.card
                border.width: 1
                border.color: Theme.divider

                Behavior on color { ColorAnimation { duration: 100 } }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 16
                    anchors.rightMargin: 16
                    spacing: 14

                    // 方向图标（浅色语义底 + 对应颜色的来电/去电/未接图标）
                    Rectangle {
                        Layout.preferredWidth: 38
                        Layout.preferredHeight: 38
                        radius: 19
                        color: {
                            switch (direction) {
                            case "incoming": return Theme.successSoft
                            case "outgoing": return Theme.accentSoft
                            case "missed":   return Theme.dangerSoft
                            default: return Theme.cardHover
                            }
                        }

                        Image {
                            anchors.centerIn: parent
                            width: 18
                            height: 18
                            sourceSize: Qt.size(18, 18)
                            source: {
                                switch (direction) {
                                case "incoming": return "qrc:/icons/call_incoming.svg"
                                case "outgoing": return "qrc:/icons/call_outgoing.svg"
                                case "missed":   return "qrc:/icons/call_missed.svg"
                                default: return "qrc:/icons/phone.svg"
                                }
                            }
                        }
                    }

                    // 联系人信息
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 3

                        Label {
                            text: name
                            font.pixelSize: 14
                            font.weight: Font.DemiBold
                            color: Theme.textPrimary
                            elide: Text.ElideRight
                        }

                        Label {
                            text: {
                                var dateStr = timestamp.toLocaleString(Qt.locale(), "MM-dd hh:mm")
                                return number + "  ·  " + dateStr
                            }
                            font.pixelSize: 12
                            color: Theme.textSecondary
                        }
                    }

                    // 时长
                    Label {
                        text: durationText
                        font.pixelSize: 13
                        font.weight: Font.DemiBold
                        color: direction === "missed" ? Theme.danger : Theme.textSecondary
                    }

                    // 回拨按钮
                    RoundButton {
                        Layout.preferredWidth: 36
                        Layout.preferredHeight: 36
                        icon.source: "qrc:/icons/phone.svg"
                        icon.color: Theme.accentText
                        icon.width: 16
                        icon.height: 16
                        Material.background: Theme.accent
                        Material.elevation: 0

                        onClicked: {
                            callManager.makeCall(number)
                        }
                    }
                }

                MouseArea {
                    id: mouseArea
                    anchors.fill: parent
                    hoverEnabled: true
                }
            }

            // 空状态
            ColumnLayout {
                anchors.centerIn: parent
                spacing: 12

                Image {
                    source: "qrc:/icons/phone.svg"
                    width: 48
                    height: 48
                    sourceSize: Qt.size(48, 48)
                    opacity: 0.5
                    Layout.alignment: Qt.AlignHCenter
                }

                Label {
                    text: "No call history"
                    font.pixelSize: 15
                    color: Theme.textMuted
                    Layout.alignment: Qt.AlignHCenter
                }
            }
            visible: historyList.count === 0
        }
    }
}
