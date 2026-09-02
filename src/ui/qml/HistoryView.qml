import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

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
                color: "#2C3E50"
            }

            Item { Layout.fillWidth: true }

            Button {
                text: "Clear All"
                flat: true
                visible: historyList.count > 0
                Material.foreground: "#E74C3C"
                font.pixelSize: 13
                onClicked: callHistoryModel.clear()
            }
        }

        Rectangle {
            Layout.fillWidth: true
            height: 1
            color: "#DDE2E6"
        }

        // 通话记录列表
        ListView {
            id: historyList
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: callHistoryModel
            spacing: 4

            delegate: Rectangle {
                width: historyList.width
                height: 60
                color: mouseArea.containsMouse ? "#F5F7FA" : "#FFFFFF"
                radius: 8
                border.color: "#E8ECF0"
                border.width: 1

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 16
                    anchors.rightMargin: 16
                    spacing: 12

                    // 方向图标（圆形背景）
                    Rectangle {
                        Layout.preferredWidth: 36
                        Layout.preferredHeight: 36
                        radius: 18
                        color: {
                            switch (direction) {
                            case "incoming": return "#E8F8F0"
                            case "outgoing": return "#EBF5FB"
                            case "missed":   return "#FDEDEC"
                            default: return "#F0F0F0"
                            }
                        }

                        Label {
                            anchors.centerIn: parent
                            text: {
                                switch (direction) {
                                case "incoming": return "\u2193"
                                case "outgoing": return "\u2191"
                                case "missed":   return "\u2715"
                                default: return "?"
                                }
                            }
                            font.pixelSize: 16
                            font.bold: true
                            color: {
                                switch (direction) {
                                case "incoming": return "#2ECC71"
                                case "outgoing": return "#14B8A6"
                                case "missed":   return "#E74C3C"
                                default: return "#95A5A6"
                                }
                            }
                        }
                    }

                    // 联系人信息
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2

                        Label {
                            text: name
                            font.pixelSize: 14
                            font.bold: true
                            color: "#2C3E50"
                            elide: Text.ElideRight
                        }

                        Label {
                            text: {
                                var dateStr = timestamp.toLocaleString(Qt.locale(), "MM-dd hh:mm")
                                return number + "  \u00B7  " + dateStr
                            }
                            font.pixelSize: 12
                            color: "#78848D"
                        }
                    }

                    // 时长
                    Label {
                        text: durationText
                        font.pixelSize: 13
                        font.weight: Font.DemiBold
                        color: direction === "missed" ? "#E74C3C" : "#78848D"
                    }

                    // 回拨按钮
                    RoundButton {
                        Layout.preferredWidth: 36
                        Layout.preferredHeight: 36
                        text: "\u260E"
                        font.pixelSize: 14
                        Material.background: "#14B8A6"
                        Material.foreground: "white"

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
                spacing: 8

                Label {
                    text: "\uD83D\uDCDE"
                    font.pixelSize: 48
                    Layout.alignment: Qt.AlignHCenter
                    opacity: 0.3
                }

                Label {
                    text: "No call history"
                    font.pixelSize: 15
                    color: "#95A5A6"
                    Layout.alignment: Qt.AlignHCenter
                }
            }
            visible: historyList.count === 0
        }
    }
}
