import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Voice9Phone

Item {
    id: dialerView

    ColumnLayout {
        anchors.centerIn: parent
        spacing: 20

        // 号码显示（无框大字体，手机拨号盘风格）
        TextField {
            id: numberField
            Layout.preferredWidth: 320
            Layout.alignment: Qt.AlignHCenter
            text: ""
            // 号码过长时自动缩小字号，避免截断
            font.pixelSize: text.length > 16 ? 24 : (text.length > 12 ? 28 : 34)
            font.weight: Font.Medium
            font.letterSpacing: 1
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            placeholderText: "输入号码"
            placeholderTextColor: "#C0C6CC"
            color: "#2C3E50"
            selectByMouse: true
            inputMethodHints: Qt.ImhDigitsOnly

            background: Rectangle {
                color: "transparent"
                height: 56
                // 底部细线，聚焦时高亮
                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    height: numberField.activeFocus ? 2 : 1
                    color: numberField.activeFocus ? Material.accent : "#DDE2E6"

                    Behavior on color { ColorAnimation { duration: 120 } }
                    Behavior on height { PropertyAnimation { duration: 120 } }
                }
            }
        }

        // 数字键盘
        NumberPad {
            id: numberPad
            Layout.alignment: Qt.AlignHCenter
            onDigitPressed: {
                numberField.text += digit
            }
        }

        // 呼叫按钮行
        RowLayout {
            Layout.alignment: Qt.AlignHCenter
            spacing: 20

            // 清除按钮
            RoundButton {
                text: "\u232B"
                font.pixelSize: 20
                visible: numberField.text.length > 0
                onClicked: {
                    if (numberField.text.length > 0) {
                        numberField.text = numberField.text.slice(0, -1)
                    }
                }
            }

            // 呼叫按钮
            RoundButton {
                Layout.preferredWidth: 64
                Layout.preferredHeight: 64
                text: "\u260E"
                font.pixelSize: 28
                Material.background: Material.Green

                onClicked: {
                    if (numberField.text.length > 0) {
                        callManager.makeCall(numberField.text)
                    }
                }
            }

            // 占位
            Item {
                Layout.preferredWidth: 48
                Layout.preferredHeight: 48
            }
        }
    }
}
