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

        // SIP 注册状态
        RowLayout {
            spacing: 8

            Rectangle {
                width: 10
                height: 10
                radius: 5
                color: {
                    if (app.sipRegistered) return "#2ECC71"
                    if (appConfig && appConfig.sipServer === "") return "#95A5A6"
                    return "#E74C3C"
                }
            }

            Label {
                text: {
                    if (app.sipRegistered) return "已注册"
                    if (appConfig && appConfig.sipServer === "") return "未配置"
                    return "未注册"
                }
                font.pixelSize: 13
                color: "#2C3E50"
            }

            // SIP URI
            Label {
                text: app.account ? app.account.sipUri : ""
                font.pixelSize: 12
                color: "#7F8C8D"
                visible: app.sipRegistered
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

        // 当前时间
        Label {
            text: Qt.formatTime(new Date(), "hh:mm")
            font.pixelSize: 13
            color: "#2C3E50"
        }
    }
}
