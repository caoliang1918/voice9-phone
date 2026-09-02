import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Item {
    id: contactsView

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 24
        spacing: 16

        // 标题和添加按钮
        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            Label {
                text: "Contacts"
                font.pixelSize: 22
                font.bold: true
                color: "#2C3E50"
            }

            Item { Layout.fillWidth: true }

            // 搜索框
            TextField {
                id: searchField
                Layout.preferredWidth: 220
                placeholderText: "Search contacts..."
                selectByMouse: true
                font.pixelSize: 13

                background: Rectangle {
                    color: "#F5F7FA"
                    border.color: searchField.activeFocus ? "#14B8A6" : "#E8ECF0"
                    border.width: searchField.activeFocus ? 2 : 1
                    radius: 8
                }
            }

            // 添加联系人按钮
            RoundButton {
                text: "+"
                font.pixelSize: 18
                Material.background: "#14B8A6"
                Material.foreground: "white"
                onClicked: addContactDialog.open()
            }
        }

        Rectangle {
            Layout.fillWidth: true
            height: 1
            color: "#DDE2E6"
        }

        // 联系人列表
        ListView {
            id: contactsList
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: contactsModel
            spacing: 4

            delegate: Rectangle {
                width: contactsList.width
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

                    // 头像
                    Rectangle {
                        Layout.preferredWidth: 40
                        Layout.preferredHeight: 40
                        radius: 20
                        color: "#14B8A6"

                        Label {
                            anchors.centerIn: parent
                            text: name.toString().charAt(0).toUpperCase()
                            font.pixelSize: 16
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
                            font.pixelSize: 14
                            font.bold: true
                            color: "#2C3E50"
                        }

                        Label {
                            text: number
                            font.pixelSize: 12
                            color: "#78848D"
                        }
                    }

                    // 呼叫按钮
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
                    onClicked: {
                        callManager.makeCall(number)
                    }
                }
            }

            // 空状态
            ColumnLayout {
                anchors.centerIn: parent
                spacing: 8

                Label {
                    text: "\uD83D\uDC64"
                    font.pixelSize: 48
                    Layout.alignment: Qt.AlignHCenter
                    opacity: 0.3
                }

                Label {
                    text: "No contacts"
                    font.pixelSize: 15
                    color: "#95A5A6"
                    Layout.alignment: Qt.AlignHCenter
                }
            }
            visible: contactsList.count === 0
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
        contentWidth: 350 - leftPadding - rightPadding

        ColumnLayout {
            anchors.fill: parent
            spacing: 12

            TextField {
                id: contactName
                Layout.fillWidth: true
                placeholderText: "Name"
                font.pixelSize: 13
            }

            TextField {
                id: contactNumber
                Layout.fillWidth: true
                placeholderText: "Number"
                inputMethodHints: Qt.ImhDigitsOnly
                font.pixelSize: 13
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
