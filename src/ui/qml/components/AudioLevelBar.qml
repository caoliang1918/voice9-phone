import QtQuick
import QtQuick.Controls
import Voice9Phone

// 实时音量柱（参考 Linphone 通话界面）：
// 竖直圆角柱体，填充高度随电平（0-100）动态波动，底部锚定
Column {
    id: root

    // 电平值 0-100（来自 audioDeviceManager.captureLevel / playbackLevel）
    property int level: 0

    spacing: 8
    width: 8

    Item {
        // 与圆形按钮同高，柱体在其中垂直居中（44px 柱 + 上下各 6px）
        width: 8
        height: 56

        Item {
            anchors.centerIn: parent
            width: 8
            height: 44

            // 背景轨道
        Rectangle {
            anchors.fill: parent
            radius: 4
            color: "#1FFFFFFF"
            border.width: 1
            border.color: "#22FFFFFF"
        }

        // 电平填充：底部锚定，高度随音量伸缩
        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.margins: 1
            height: level <= 0 ? 0 : Math.max(6, (parent.height - 2) * level / 100)
            radius: 3
            color: Theme.success

            // 80ms 与电平采样周期（100ms）匹配，波动连贯不跳变
            Behavior on height {
                NumberAnimation { duration: 80 }
            }
        }
        }
    }

    // 占位标签：与旁边按钮的 11px 文字行对齐，保持按钮行底边一致
    Label {
        text: " "
        font.pixelSize: 11
    }
}
