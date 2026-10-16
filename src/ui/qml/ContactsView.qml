import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Voice9Phone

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
                color: Theme.textPrimary
            }

            Item { Layout.fillWidth: true }

            // 搜索框（左侧放大镜图标）
            TextField {
                id: searchField
                Layout.preferredWidth: 240
                placeholderText: "Search contacts..."
                placeholderTextColor: Theme.textMuted
                color: Theme.textPrimary
                selectByMouse: true
                font.pixelSize: 13
                leftPadding: 36
                rightPadding: 12

                background: Rectangle {
                    implicitHeight: 36
                    color: Theme.inputBg
                    border.color: searchField.activeFocus ? Theme.accent : Theme.border
                    border.width: 1
                    radius: 10

                    Behavior on border.color { ColorAnimation { duration: 120 } }

                    Image {
                        anchors.left: parent.left
                        anchors.leftMargin: 12
                        anchors.verticalCenter: parent.verticalCenter
                        width: 16
                        height: 16
                        sourceSize: Qt.size(16, 16)
                        source: "qrc:/icons/search.svg"
                    }
                }
            }

            // 添加联系人按钮
            RoundButton {
                icon.source: "qrc:/icons/add.svg"
                icon.color: Theme.accentText
                icon.width: 18
                icon.height: 18
                Material.background: Theme.accent
                Material.elevation: 0
                onClicked: addContactDialog.open()
            }
        }

        Rectangle {
            Layout.fillWidth: true
            height: 1
            color: Theme.divider
        }

        // 联系人列表
        ListView {
            id: contactsList
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: contactsModel
            spacing: 6

            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

            delegate: Rectangle {
                width: contactsList.width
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

                    // 头像：浅青底 + 首字母
                    Rectangle {
                        Layout.preferredWidth: 40
                        Layout.preferredHeight: 40
                        radius: 20
                        color: Theme.accentSoft

                        Label {
                            anchors.centerIn: parent
                            text: name.toString().charAt(0).toUpperCase()
                            font.pixelSize: 16
                            font.bold: true
                            color: Theme.accent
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
                        }

                        Label {
                            text: number
                            font.pixelSize: 12
                            color: Theme.textSecondary
                        }
                    }

                    // 呼叫按钮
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
                    onClicked: {
                        callManager.makeCall(number)
                    }
                }
            }

            // 空状态
            ColumnLayout {
                anchors.centerIn: parent
                spacing: 12

                Image {
                    source: "qrc:/icons/user.svg"
                    width: 48
                    height: 48
                    sourceSize: Qt.size(48, 48)
                    opacity: 0.5
                    Layout.alignment: Qt.AlignHCenter
                }

                Label {
                    text: "No contacts"
                    font.pixelSize: 15
                    color: Theme.textMuted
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
        Material.background: Theme.card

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
