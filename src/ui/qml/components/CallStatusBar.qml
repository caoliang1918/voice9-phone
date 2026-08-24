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
                    // 已注册时显示账号标识：显示名称优先，未填则回退用户名（参考 Linphone）
                    if (app.sipRegistered) {
                        if (appConfig && appConfig.sipDisplayName.trim() !== "")
                            return appConfig.sipDisplayName
                        return appConfig ? appConfig.sipUsername : "Registered"
                    }
                    if (appConfig && appConfig.sipServer === "") return "Not configured"
                    return "Unregistered"
                }
                font.pixelSize: 13
                color: "#2C3E50"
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
