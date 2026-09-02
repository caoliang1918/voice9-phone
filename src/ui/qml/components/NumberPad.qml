import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

/**
 * 数字键盘组件
 *
 * 标准的电话拨号键盘，包含 0-9、*、# 按键。
 */
Item {
    id: numberPad

    property real buttonSize: 64

    signal digitPressed(string digit)

    implicitWidth: grid.implicitWidth
    implicitHeight: grid.implicitHeight

    GridLayout {
        id: grid
        columns: 3
        rowSpacing: 10
        columnSpacing: 10

        NumpadButton { text: "1"; subText: "";   onClicked: numberPad.digitPressed("1") }
        NumpadButton { text: "2"; subText: "ABC"; onClicked: numberPad.digitPressed("2") }
        NumpadButton { text: "3"; subText: "DEF"; onClicked: numberPad.digitPressed("3") }

        NumpadButton { text: "4"; subText: "GHI"; onClicked: numberPad.digitPressed("4") }
        NumpadButton { text: "5"; subText: "JKL"; onClicked: numberPad.digitPressed("5") }
        NumpadButton { text: "6"; subText: "MNO"; onClicked: numberPad.digitPressed("6") }

        NumpadButton { text: "7"; subText: "PQRS"; onClicked: numberPad.digitPressed("7") }
        NumpadButton { text: "8"; subText: "TUV"; onClicked: numberPad.digitPressed("8") }
        NumpadButton { text: "9"; subText: "WXYZ"; onClicked: numberPad.digitPressed("9") }

        NumpadButton { text: "*"; subText: "";     onClicked: numberPad.digitPressed("*") }
        NumpadButton { text: "0"; subText: "+";    onClicked: numberPad.digitPressed("0") }
        NumpadButton { text: "#"; subText: "";     onClicked: numberPad.digitPressed("#") }
    }

    component NumpadButton: RoundButton {
        property string subText: ""

        Layout.preferredWidth: numberPad.buttonSize
        Layout.preferredHeight: numberPad.buttonSize

        display: AbstractButton.TextOnly
        font.pixelSize: 24

        contentItem: ColumnLayout {
            spacing: 0
            Label {
                text: parent.parent.text
                font.pixelSize: 24
                font.bold: true
                horizontalAlignment: Text.AlignHCenter
                Layout.alignment: Qt.AlignHCenter
                color: "#2C3E50"
            }
            Label {
                text: subText
                font.pixelSize: 9
                horizontalAlignment: Text.AlignHCenter
                Layout.alignment: Qt.AlignHCenter
                color: "#78848D"
                visible: subText !== ""
            }
        }

        background: Rectangle {
            radius: numberPad.buttonSize / 2
            color: parent.pressed ? "#E8ECF0" : (parent.hovered ? "#F0F3F5" : "#F5F7FA")
            border.color: "#DDE2E6"
            border.width: 1
        }
    }
}
