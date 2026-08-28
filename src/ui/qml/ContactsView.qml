import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Item {
    id: contactsView

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 12

        // 标题和搜索
        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            Label {
                text: "Contacts"
                font.pixelSize: 24
                font.bold: true
            }

            Item { Layout.fillWidth: true }

            // 添加联系人按钮
            RoundButton {
                text: "+"
                font.pixelSize: 20
                Material.background: Material.accent
                onClicked: addContactDialog.open()
            }
        }

        // 搜索框
        TextField {
            id: searchField
            Layout.fillWidth: true
            placeholderText: "Search contacts..."
            selectByMouse: true

            background: Rectangle {
                color: "#F5F5F5"
                border.color: searchField.activeFocus ? Material.accent : "transparent"
                border.width: searchField.activeFocus ? 2 : 0
                radius: 8
            }
        }

        // 联系人列表
        ListView {
            id: contactsList
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: contactsModel
            spacing: 2

            delegate: Rectangle {
                width: contactsList.width
                height: 60
                color: mouseArea.containsMouse ? "#F0F0F0" : "white"
                radius: 8

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 16
                    anchors.rightMargin: 16
                    spacing: 12

                    // 头像占位
                    Rectangle {
                        Layout.preferredWidth: 40
                        Layout.preferredHeight: 40
                        radius: 20
                        color: Material.accent

                        Label {
                            anchors.centerIn: parent
                            text: name.toString().charAt(0).toUpperCase()
                            font.pixelSize: 18
                            font.bold: true
                            color: "white"
                        }
                    }

                    // 联系人信息
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2

                        Label {
                            text: name
                            font.pixelSize: 16
                            font.bold: true
                        }

                        Label {
                            text: number
                            font.pixelSize: 13
                            color: "#7F8C8D"
                        }
                    }

                    // 呼叫按钮
                    RoundButton {
                        Layout.preferredWidth: 40
                        Layout.preferredHeight: 40
                        text: "\u260E"
                        font.pixelSize: 16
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
                    onClicked: {
                        callManager.makeCall(number)
                    }
                }
            }

            // 空状态
            Label {
                anchors.centerIn: parent
                text: "No contacts"
                font.pixelSize: 16
                color: "#95A5A6"
                visible: contactsList.count === 0
            }
        }
    }

    // 添加联系人对话框
    Dialog {
        id: addContactDialog
        title: "Add Contact"
        anchors.centerIn: parent
        modal: true
        standardButtons: Dialog.Ok | Dialog.Cancel

        width: 350
        // 显式限定内容区宽度，避免 fillWidth 子项隐式宽度撑大弹窗出界
        contentWidth: 350 - leftPadding - rightPadding

        ColumnLayout {
            anchors.fill: parent
            spacing: 12

            TextField {
                id: contactName
                Layout.fillWidth: true
                placeholderText: "Name"
            }

            TextField {
                id: contactNumber
                Layout.fillWidth: true
                placeholderText: "Number"
                inputMethodHints: Qt.ImhDigitsOnly
            }
        }

        onAccepted: {
            if (contactName.text.length > 0 && contactNumber.text.length > 0) {
                contactsModel.addContact(contactName.text, contactNumber.text)
                contactName.text = ""
                contactNumber.text = ""
            }
        }
    }
}
