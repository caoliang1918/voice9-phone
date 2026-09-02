import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// 导航按钮组件（中灰侧边栏 + 选中指示条）
ToolButton {
    property string iconText: ""
    property string label: ""
    property bool navChecked: false

    checkable: true
    clip: true

    implicitHeight: 60

    contentItem: ColumnLayout {
        spacing: 4

        // 九宫格拨号盘图标（Canvas 绘制 3×3 圆点阵列）
        Canvas {
            id: dialpadCanvas
            visible: iconText === "dialpad"
            Layout.preferredWidth: 24
            Layout.preferredHeight: 24
            Layout.alignment: Qt.AlignHCenter

            onPaint: {
                var ctx = getContext("2d")
                ctx.reset()
                ctx.fillStyle = navChecked ? "#FFFFFF" : "#D1D5DB"
                var spacing = 8
                var startX = 4
                var startY = 4
                var r = 2.5
                for (var row = 0; row < 3; row++) {
                    for (var col = 0; col < 3; col++) {
                        ctx.beginPath()
                        ctx.arc(startX + col * spacing, startY + row * spacing, r, 0, Math.PI * 2)
                        ctx.fill()
                    }
                }
            }
        }

        // 普通文字/Unicode 图标
        Label {
            visible: iconText !== "dialpad"
            text: iconText
            font.pixelSize: 28
            color: navChecked ? "#FFFFFF" : "#D1D5DB"
            horizontalAlignment: Text.AlignHCenter
            Layout.alignment: Qt.AlignHCenter
        }

        Label {
            text: label
            font.pixelSize: 10
            font.weight: navChecked ? Font.DemiBold : Font.Normal
            color: navChecked ? "#FFFFFF" : "#D1D5DB"
            horizontalAlignment: Text.AlignHCenter
            Layout.alignment: Qt.AlignHCenter
        }
    }

    background: Rectangle {
        color: navChecked ? "#7B8490" : (parent.hovered ? "#8B949E" : "transparent")

        // 选中指示条（左侧）
        Rectangle {
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            width: 3
            color: "#14B8A6"
            visible: navChecked
            radius: 1.5
        }
    }
}
