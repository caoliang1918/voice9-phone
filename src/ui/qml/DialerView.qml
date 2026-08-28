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

    // 拨号盘按键音：点数字键时播 DTMF 音（与通话中按键一致）；
    // 手动键盘输入不走 NumberPad 的 digitPressed，自然不会响
    Repeater {
        id: dialTones
        model: ["0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "*", "#"]

        // Qt 6 的 Repeater 代理必须是 Item 类型，SoundEffect 不是 Item，
        // 需用 Item 包裹，否则代理创建失败、count=0 导致按键时异常
        Item {
            property string key: modelData

            function play() {
                effect.play()
            }

            SoundEffect {
                id: effect
                volume: 0.6
            }

            // source 不能在绑定中直接拼 key：绑定求值时 key 可能尚未初始化，
            // 在完成构造后命令式设置更可靠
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
            placeholderText: "Enter number"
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

        // 默认外呼账号在顶部状态栏（左上角）切换，拨号盘不再单独提供下拉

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
                text: "\u232B"
                font.pixelSize: 20
                visible: numberField.text.length > 0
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

                // 阴影效果
                Rectangle {
                    id: callButtonShadow
                    anchors.centerIn: parent
                    width: 64
                    height: 64
                    radius: 32
                    color: "#4CAF50"
                    opacity: 0.3
                    visible: callButtonBg.visible
                }

                // 按钮背景
                Rectangle {
                    id: callButtonBg
                    anchors.centerIn: parent
                    width: 64
                    height: 64
                    radius: 32
                    color: callButtonMouse.pressed ? "#388E3C" : (callButtonMouse.containsMouse ? "#66BB6A" : "#4CAF50")
                    visible: numberField.text.length > 0

                    Behavior on color { ColorAnimation { duration: 150 } }

                    // 电话图标
                    Image {
                        anchors.centerIn: parent
                        width: 32
                        height: 32
                        source: "qrc:/icons/icon_call.png"
                        fillMode: Image.PreserveAspectFit
                        opacity: 0.95
                    }
                }

                MouseArea {
                    id: callButtonMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        if (numberField.text.length > 0) {
                            // 默认外呼账号由顶部状态栏切换，这里不传 accountId 走默认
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
        color: "#D32F2F"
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
