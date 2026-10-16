import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtMultimedia
import Voice9Phone

Item {
    id: dialerView

    // 呼叫失败提示
    property string errorText: ""

    // 拨号盘按键音
    Repeater {
        id: dialTones
        model: ["0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "*", "#"]

        Item {
            property string key: modelData

            function play() {
                effect.play()
            }

            SoundEffect {
                id: effect
                volume: 0.6
            }

            Component.onCompleted: {
                var k = key
                effect.source = "qrc:/sounds/dtmf/dtmf_" + (k === "*" ? "star"
                                                 : (k === "#" ? "hash" : k)) + ".wav"
            }
        }
    }

    function playKeyTone(key) {
        for (var i = 0; i < dialTones.count; i++) {
            var item = dialTones.itemAt(i)
            if (item.key === key) {
                item.play()
                break
            }
        }
    }

    Connections {
        target: callManager
        function onCallFailed(reason) {
            errorText = reason
            errorTimer.restart()
        }
    }

    Timer {
        id: errorTimer
        interval: 4000
        onTriggered: dialerView.errorText = ""
    }

    ColumnLayout {
        anchors.centerIn: parent
        spacing: 28

        // 号码显示（无框大字体，手机拨号盘风格）
        TextField {
            id: numberField
            Layout.preferredWidth: 340
            Layout.alignment: Qt.AlignHCenter
            text: ""
            placeholderText: "Enter number"
            font.pixelSize: text.length > 16 ? 24 : (text.length > 12 ? 28 : 34)
            font.weight: Font.Medium
            font.letterSpacing: 1
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            placeholderTextColor: Theme.textMuted
            color: Theme.textPrimary
            selectByMouse: true
            inputMethodHints: Qt.ImhDigitsOnly

            Keys.onReturnPressed: {
                if (numberField.text.length > 0 && !callManager.hasActiveCall) {
                    callManager.makeCall(numberField.text, false)
                }
            }

            background: Rectangle {
                color: "transparent"
                height: 56
                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    height: numberField.activeFocus ? 2 : 1
                    color: numberField.activeFocus ? Theme.accent : Theme.border

                    Behavior on color { ColorAnimation { duration: 120 } }
                    Behavior on height { PropertyAnimation { duration: 120 } }
                }
            }
        }

        // 数字键盘
        NumberPad {
            id: numberPad
            Layout.alignment: Qt.AlignHCenter
            onDigitPressed: function(digit) {
                dialerView.playKeyTone(digit)
                numberField.text += digit
            }
        }

        // 呼叫按钮行
        RowLayout {
            Layout.alignment: Qt.AlignHCenter
            spacing: 20

            // 清除按钮
            RoundButton {
                icon.source: "qrc:/icons/backspace.svg"
                icon.color: Theme.textSecondary
                icon.width: 20
                icon.height: 20
                visible: numberField.text.length > 0
                Material.background: Theme.cardHover
                Material.elevation: 0
                onClicked: {
                    if (numberField.text.length > 0) {
                        numberField.text = numberField.text.slice(0, -1)
                    }
                }
            }

            // 呼叫按钮（圆形绿色 + 电话图标）
            Item {
                Layout.preferredWidth: 72
                Layout.preferredHeight: 72

                // 外发光
                Rectangle {
                    anchors.centerIn: parent
                    width: 72
                    height: 72
                    radius: 36
                    color: Theme.success
                    opacity: callButtonMouse.containsMouse ? 0.28 : 0.16
                    visible: callButtonBg.visible

                    Behavior on opacity { NumberAnimation { duration: 150 } }
                }

                // 按钮背景
                Rectangle {
                    id: callButtonBg
                    anchors.centerIn: parent
                    width: 64
                    height: 64
                    radius: 32
                    color: callButtonMouse.pressed ? Theme.successPressed : Theme.success
                    visible: numberField.text.length > 0
                    scale: callButtonMouse.pressed ? 0.94 : 1.0

                    Behavior on color { ColorAnimation { duration: 150 } }
                    Behavior on scale { NumberAnimation { duration: 100 } }

                    // 电话图标
                    Image {
                        anchors.centerIn: parent
                        width: 28
                        height: 28
                        sourceSize: Qt.size(28, 28)
                        source: "qrc:/icons/phone_white.svg"
                        fillMode: Image.PreserveAspectFit
                    }
                }

                MouseArea {
                    id: callButtonMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        if (numberField.text.length > 0) {
                            callManager.makeCall(numberField.text, false)
                        }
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

    // 呼叫失败提示条（底部居中，4秒后自动消失）
    Rectangle {
        id: errorBanner
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 24
        width: Math.min(errorLabel.implicitWidth + 32, parent.width - 40)
        height: 36
        radius: 18
        color: Theme.danger
        visible: dialerView.errorText !== ""
        opacity: visible ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: 250 } }

        Label {
            id: errorLabel
            anchors.centerIn: parent
            text: dialerView.errorText
            color: "white"
            font.pixelSize: 14
            elide: Text.ElideRight
        }
    }
}
