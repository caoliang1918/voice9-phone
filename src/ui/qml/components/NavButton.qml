import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// 导航按钮组件（中灰侧边栏 + 选中指示条）
ToolButton {
    property string iconSourceGray: ""   // 未选中状态 SVG 图标
    property string iconSourceWhite: ""  // 选中状态 SVG 图标
    property string label: ""
    property bool navChecked: false

    checkable: true
    clip: true

    implicitHeight: 60

    contentItem: ColumnLayout {
        spacing: 4

        // SVG 图标（根据选中状态切换）
        Item {
            Layout.preferredWidth: 24
            Layout.preferredHeight: 24
            Layout.alignment: Qt.AlignHCenter

            Image {
                anchors.fill: parent
                source: iconSourceGray
                sourceSize.width: 24
                sourceSize.height: 24
                visible: !navChecked
            }

            Image {
                anchors.fill: parent
                source: iconSourceWhite
                sourceSize.width: 24
                sourceSize.height: 24
                visible: navChecked
            }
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
