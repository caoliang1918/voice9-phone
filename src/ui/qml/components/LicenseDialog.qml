import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Voice9Phone

// 授权激活对话框
Dialog {
    id: licenseDialog

    title: "Activate License"
    modal: true
    standardButtons: Dialog.NoButton
    width: 500
    contentHeight: contentColumn.implicitHeight
    padding: 20

    // 居中显示
    x: (parent.width - width) / 2
    y: (parent.height - height) / 2

    // 激活成功信号
    signal activated()

    ColumnLayout {
        id: contentColumn
        width: parent.width
        spacing: 16

        // 激活码输入（单一边框：去掉 GroupBox 外壳，避免与 TextArea 背景形成双重边框）
        Label {
            text: "Activation Code"
            font.pixelSize: 14
            font.weight: Font.DemiBold
            color: Theme.textPrimary
            Layout.fillWidth: true
        }

        TextArea {
            id: activationCodeInput
            Layout.fillWidth: true
            Layout.preferredHeight: 120
            wrapMode: TextArea.Wrap
            font.family: "monospace"
            font.pixelSize: 12
            leftPadding: 12
            topPadding: 14
            rightPadding: 12
            bottomPadding: 12
            background: Rectangle {
                color: Theme.inputBg
                border.color: activationCodeInput.activeFocus ? Theme.accent : Theme.divider
                border.width: 1
                radius: 6
            }
        }


        // 错误提示
        Label {
            id: errorLabel
            Layout.fillWidth: true
            text: ""
            color: Theme.danger
            font.pixelSize: 12
            visible: text !== ""
            wrapMode: Label.Wrap
        }
    }

    // 底部按钮：显式英文，避免跟随系统本地化显示中文
    footer: DialogButtonBox {
        Button {
            text: "Cancel"
            DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
        }
        Button {
            text: "Activate"
            highlighted: true
            DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
        }
    }

    // 点击 Activate 按钮时验证激活码
    onAccepted: {
        var code = activationCodeInput.text.trim()
        if (code === "") {
            errorLabel.text = "Please enter the activation code"
            return false
        }

        if (licenseManager.activate(code)) {
            activated()
            return true
        } else {
            errorLabel.text = "Invalid activation code or machine ID mismatch, please check and try again"
            return false
        }
    }

    // 打开时清空输入框
    onOpened: {
        activationCodeInput.text = ""
        errorLabel.text = ""
    }
}
