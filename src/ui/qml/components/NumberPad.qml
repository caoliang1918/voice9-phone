import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Voice9Phone

/**
 * 数字键盘组件
 *
 * 标准的电话拨号键盘，包含 0-9、*、# 按键。
 * - keyDown：按下瞬间发出（用于播放按键音，比松开再响更跟手）
 * - digitPressed：单击完成时发出（用于输入字符）；长按 0 输入 "+"
 * - flash(key)：外部（实体键盘输入）触发对应按键的按下高亮
 */
Item {
    id: numberPad

    property real buttonSize: 72
    property real columnSpacing: 24
    property string flashKey: ""

    signal keyDown(string digit)
    signal digitPressed(string digit)

    implicitWidth: grid.implicitWidth
    implicitHeight: grid.implicitHeight

    function flash(key) {
        flashKey = key
        flashTimer.restart()
    }

    Timer {
        id: flashTimer
        interval: 120
        onTriggered: numberPad.flashKey = ""
    }

    GridLayout {
        id: grid
        columns: 3
        rowSpacing: 14
        columnSpacing: numberPad.columnSpacing

        NumpadButton { text: "1"; subText: " " }
        NumpadButton { text: "2"; subText: "ABC" }
        NumpadButton { text: "3"; subText: "DEF" }

        NumpadButton { text: "4"; subText: "GHI" }
        NumpadButton { text: "5"; subText: "JKL" }
        NumpadButton { text: "6"; subText: "MNO" }

        NumpadButton { text: "7"; subText: "PQRS" }
        NumpadButton { text: "8"; subText: "TUV" }
        NumpadButton { text: "9"; subText: "WXYZ" }

        NumpadButton { text: "*"; subText: " " }
        NumpadButton {
            text: "0"; subText: "+"
            // 长按 0 输入 "+"（连接 pressAndHold 后，长按松开不再触发 clicked）
            onPressAndHold: numberPad.digitPressed("+")
        }
        NumpadButton { text: "#"; subText: " " }
    }

    component NumpadButton: AbstractButton {
        id: btn
        property string subText: ""
        readonly property bool lit: pressed || numberPad.flashKey === text

        Layout.preferredWidth: numberPad.buttonSize
        Layout.preferredHeight: numberPad.buttonSize

        // 不抢输入框焦点，保证点完键盘后仍可直接用实体键盘继续输入
        focusPolicy: Qt.NoFocus
        hoverEnabled: true

        onPressed: numberPad.keyDown(text)
        onClicked: numberPad.digitPressed(text)

        contentItem: Item {
            Column {
                anchors.centerIn: parent
                spacing: -2

                Label {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: btn.text
                    // * 号字形偏小偏高，单独放大并下移对齐
                    font.pixelSize: btn.text === "*" ? 34 : 28
                    topPadding: btn.text === "*" ? 6 : 0
                    font.weight: Font.Normal
                    color: Theme.textPrimary
                }
                Label {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: btn.subText
                    font.pixelSize: 10
                    font.weight: Font.Medium
                    font.letterSpacing: 1.5
                    color: Theme.textMuted
                }
            }
        }

        // 白底圆钮：细描边，悬停变灰、按下转为强调色浅底
        background: Rectangle {
            radius: width / 2
            color: btn.lit ? Theme.accentSoft : (btn.hovered ? Theme.cardHover : Theme.card)
            border.width: 1
            border.color: btn.lit ? Theme.accent : Theme.divider
            scale: btn.lit ? 0.95 : 1.0

            Behavior on color { ColorAnimation { duration: 90 } }
            Behavior on border.color { ColorAnimation { duration: 90 } }
            Behavior on scale { NumberAnimation { duration: 90 } }
        }
    }
}
