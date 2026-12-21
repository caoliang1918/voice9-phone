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

    readonly property string number: numberField.text
    readonly property bool canCall: number.length > 0 && !callManager.hasActiveCall

    // 号码完全匹配的联系人姓名（无匹配时为空）
    readonly property string matchedName: {
        if (number.length === 0)
            return ""
        for (var i = 0; i < contactLookup.count; i++) {
            var item = contactLookup.itemAt(i)
            if (item && item.number === number)
                return item.name
        }
        return ""
    }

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

    // 联系人查找表（只为匹配姓名，不渲染）
    Repeater {
        id: contactLookup
        model: contactsModel

        Item {
            property string name: model.name
            property string number: model.number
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

    function appendDigit(digit) {
        numberField.insert(numberField.cursorPosition, digit)
        numberField.forceActiveFocus()
    }

    function backspace() {
        if (numberField.selectedText.length > 0) {
            numberField.remove(numberField.selectionStart, numberField.selectionEnd)
        } else if (numberField.cursorPosition > 0) {
            numberField.remove(numberField.cursorPosition - 1, numberField.cursorPosition)
        }
    }

    function dial() {
        if (canCall)
            callManager.makeCall(number, false)
    }

    function dialVideo() {
        if (canCall)
            callManager.makeCall(number, true)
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

    // 页面可见时自动聚焦号码框，可直接用实体键盘输入
    onVisibleChanged: if (visible) numberField.forceActiveFocus()
    Component.onCompleted: numberField.forceActiveFocus()

    ColumnLayout {
        anchors.centerIn: parent
        spacing: 0

        // ── 号码显示区（无框大字体，手机拨号盘风格）──
        TextField {
            id: numberField
            Layout.preferredWidth: 360
            Layout.preferredHeight: 56
            Layout.alignment: Qt.AlignHCenter
            font.pixelSize: text.length > 18 ? 22 : (text.length > 13 ? 28 : 36)
            font.weight: Font.Light
            font.letterSpacing: 1.5
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            color: Theme.textPrimary
            selectByMouse: true
            inputMethodHints: Qt.ImhDialableCharactersOnly
            background: Item {}

            // 输入框其余空白处用普通箭头，只有号码文字区域显示 I 形光标
            HoverHandler { cursorShape: Qt.ArrowCursor }

            Item {
                anchors.centerIn: parent
                visible: numberField.text.length > 0
                width: numberField.contentWidth + 8
                height: numberField.contentHeight

                HoverHandler { cursorShape: Qt.IBeamCursor }
            }

            Behavior on font.pixelSize { NumberAnimation { duration: 120 } }

            // 只保留拨号字符，粘贴带空格/横杠的号码时自动过滤
            onTextEdited: {
                var filtered = text.replace(/[^0-9*#+]/g, "")
                if (filtered !== text)
                    text = filtered
            }

            Keys.onPressed: function(event) {
                // 实体键盘输入数字时同步播放按键音并高亮对应按键
                if (event.text.length === 1 && "0123456789*#".indexOf(event.text) >= 0) {
                    dialerView.playKeyTone(event.text)
                    numberPad.flash(event.text)
                } else if (event.key === Qt.Key_Escape) {
                    numberField.clear()
                    event.accepted = true
                }
            }
            Keys.onReturnPressed: dialerView.dial()
            Keys.onEnterPressed: dialerView.dial()
        }

        // 联系人匹配提示（固定占位高度，避免出现/消失时布局跳动）
        Label {
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredHeight: 20
            Layout.bottomMargin: 20
            text: dialerView.matchedName
            font.pixelSize: 14
            font.weight: Font.Medium
            color: Theme.accent
            opacity: text.length > 0 ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: 150 } }
        }

        // ── 数字键盘 ──
        NumberPad {
            id: numberPad
            Layout.alignment: Qt.AlignHCenter
            onKeyDown: function(digit) { dialerView.playKeyTone(digit) }
            onDigitPressed: function(digit) { dialerView.appendDigit(digit) }
        }

        // ── 操作行：视频呼叫 | 呼叫 | 删除（与键盘三列对齐）──
        RowLayout {
            Layout.alignment: Qt.AlignHCenter
            Layout.topMargin: 22
            spacing: numberPad.columnSpacing

            // 视频呼叫按钮（圆形青绿 + 摄像机图标），无号码时淡化禁用
            AbstractButton {
                id: videoCallButton
                Layout.preferredWidth: numberPad.buttonSize
                Layout.preferredHeight: numberPad.buttonSize
                enabled: dialerView.canCall
                focusPolicy: Qt.NoFocus
                hoverEnabled: true
                onClicked: dialerView.dialVideo()

                HoverHandler { cursorShape: videoCallButton.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor }

                ToolTip.visible: hovered
                ToolTip.delay: 700
                ToolTip.text: "Video call"

                background: Item {
                    // 悬停光晕
                    Rectangle {
                        anchors.centerIn: parent
                        width: parent.width + 10
                        height: width
                        radius: width / 2
                        color: Theme.accent
                        opacity: videoCallButton.enabled && videoCallButton.hovered ? 0.18 : 0
                        Behavior on opacity { NumberAnimation { duration: 150 } }
                    }

                    Rectangle {
                        anchors.fill: parent
                        radius: width / 2
                        color: videoCallButton.pressed ? Theme.accentPressed : Theme.accent
                        opacity: videoCallButton.enabled ? 1 : 0.35
                        scale: videoCallButton.pressed ? 0.94 : 1.0

                        Behavior on color { ColorAnimation { duration: 120 } }
                        Behavior on opacity { NumberAnimation { duration: 150 } }
                        Behavior on scale { NumberAnimation { duration: 100 } }
                    }
                }

                contentItem: Item {
                    Image {
                        anchors.centerIn: parent
                        width: 26
                        height: 26
                        sourceSize: Qt.size(26, 26)
                        source: "qrc:/icons/video_white.svg"
                        fillMode: Image.PreserveAspectFit
                    }
                }
            }

            // 呼叫按钮（圆形绿色 + 电话图标），无号码时淡化禁用
            AbstractButton {
                id: callButton
                Layout.preferredWidth: numberPad.buttonSize
                Layout.preferredHeight: numberPad.buttonSize
                enabled: dialerView.canCall
                focusPolicy: Qt.NoFocus
                hoverEnabled: true
                onClicked: dialerView.dial()

                HoverHandler { cursorShape: callButton.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor }

                background: Item {
                    // 悬停光晕
                    Rectangle {
                        anchors.centerIn: parent
                        width: parent.width + 10
                        height: width
                        radius: width / 2
                        color: Theme.success
                        opacity: callButton.enabled && callButton.hovered ? 0.18 : 0
                        Behavior on opacity { NumberAnimation { duration: 150 } }
                    }

                    Rectangle {
                        anchors.fill: parent
                        radius: width / 2
                        color: callButton.pressed ? Theme.successPressed : Theme.success
                        opacity: callButton.enabled ? 1 : 0.35
                        scale: callButton.pressed ? 0.94 : 1.0

                        Behavior on color { ColorAnimation { duration: 120 } }
                        Behavior on opacity { NumberAnimation { duration: 150 } }
                        Behavior on scale { NumberAnimation { duration: 100 } }
                    }
                }

                contentItem: Item {
                    Image {
                        anchors.centerIn: parent
                        width: 28
                        height: 28
                        sourceSize: Qt.size(28, 28)
                        source: "qrc:/icons/phone_white.svg"
                        fillMode: Image.PreserveAspectFit
                    }
                }
            }

            // 删除按钮：单击删一位，长按连续删除，双击清空
            Item {
                Layout.preferredWidth: numberPad.buttonSize
                Layout.preferredHeight: numberPad.buttonSize

                AbstractButton {
                    id: backspaceButton
                    anchors.centerIn: parent
                    width: 48
                    height: 48
                    focusPolicy: Qt.NoFocus
                    hoverEnabled: true
                    autoRepeat: true
                    autoRepeatDelay: 400
                    autoRepeatInterval: 60
                    visible: opacity > 0
                    opacity: dialerView.number.length > 0 ? 1 : 0
                    onClicked: dialerView.backspace()
                    onDoubleClicked: numberField.clear()

                    Behavior on opacity { NumberAnimation { duration: 150 } }

                    ToolTip.visible: hovered
                    ToolTip.delay: 800
                    ToolTip.text: "Hold to delete, double-click to clear"

                    background: Rectangle {
                        radius: width / 2
                        color: backspaceButton.pressed ? Theme.divider
                             : (backspaceButton.hovered ? Theme.cardHover : "transparent")
                        Behavior on color { ColorAnimation { duration: 100 } }
                    }

                    contentItem: Item {
                        Image {
                            anchors.centerIn: parent
                            width: 22
                            height: 22
                            sourceSize: Qt.size(22, 22)
                            source: "qrc:/icons/backspace.svg"
                            fillMode: Image.PreserveAspectFit
                        }
                    }
                }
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
        visible: opacity > 0
        opacity: dialerView.errorText !== "" ? 1 : 0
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
