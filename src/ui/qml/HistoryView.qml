import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Item {
    id: historyView

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 12

        // 标题和清空按钮
        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            Label {
                text: "Call History"
                font.pixelSize: 24
                font.bold: true
            }

            Item { Layout.fillWidth: true }

            Button {
                text: "Clear"
                flat: true
                visible: historyList.count > 0
                onClicked: callHistoryModel.clear()
            }
        }

        // 通话记录列表
        ListView {
            id: historyList
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: callHistoryModel
            spacing: 2

            delegate: Rectangle {
                width: historyList.width
                height: 64
                color: mouseArea.containsMouse ? "#F0F0F0" : "white"
                radius: 8

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 16
                    anchors.rightMargin: 16
                    spacing: 12

                    // 方向图标
                    Label {
                        text: {
                            switch (direction) {
                            case "incoming": return "\u2193"  // 来电
                            case "outgoing": return "\u2191"  // 外呼
                            case "missed":   return "\u2715"  // 未接
                            default: return "?"
                            }
                        }
                        font.pixelSize: 18
                        color: {
                            switch (direction) {
                            case "incoming": return "#2ECC71"
                            case "outgoing": return "#3498DB"
                            case "missed":   return "#E74C3C"
                            default: return "#95A5A6"
                            }
                        }
                    }

                    // 联系人信息
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2

                        Label {
                            text: name
                            font.pixelSize: 15
                            font.bold: true
                            elide: Text.ElideRight
                        }

                        Label {
                            text: {
                                var dateStr = timestamp.toLocaleString(Qt.locale(), "MM-dd hh:mm")
                                return number + "  " + dateStr
                            }
                            font.pixelSize: 12
                            color: "#7F8C8D"
                        }
                    }

                    // 时长
                    Label {
                        text: durationText
                        font.pixelSize: 13
                        color: direction === "missed" ? "#E74C3C" : "#7F8C8D"
                    }

                    // 回拨按钮
                    RoundButton {
                        Layout.preferredWidth: 40
                        Layout.preferredHeight: 40
                        text: "\u260E"
                        font.pixelSize: 14
                        Material.background: Material.Green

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
            Label {
                anchors.centerIn: parent
                text: "No call history"
                font.pixelSize: 16
                color: "#95A5A6"
                visible: historyList.count === 0
            }
        }
    }
}
