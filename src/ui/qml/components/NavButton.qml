import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import Voice9Phone

// 导航按钮组件（白底侧边栏 + 圆角选中底 + 左侧指示条）
ToolButton {
    id: control

    property string iconSource: ""        // 未选中状态 SVG 图标
    property string iconSourceActive: ""  // 选中状态 SVG 图标
    property string label: ""
    property bool navChecked: false

    implicitHeight: 64
    padding: 0
    hoverEnabled: true

    contentItem: Item {
        Column {
            anchors.centerIn: parent
            spacing: 5

            // SVG 图标（根据选中状态切换）
            Image {
                anchors.horizontalCenter: parent.horizontalCenter
                width: 22
                height: 22
                sourceSize: Qt.size(22, 22)
                source: control.navChecked ? control.iconSourceActive : control.iconSource
            }

            Label {
                anchors.horizontalCenter: parent.horizontalCenter
                text: control.label
                font.pixelSize: 10
                font.weight: control.navChecked ? Font.DemiBold : Font.Normal
                color: control.navChecked ? Theme.sidebarIconActive : Theme.sidebarIconInactive
            }
        }
    }

    background: Item {
        // 圆角选中底 / 悬停底
        Rectangle {
            anchors.centerIn: parent
            width: parent.width - 16
            height: parent.height - 8
            radius: 12
            color: control.navChecked ? Theme.accentSoft
                                      : (control.hovered ? Theme.sidebarHover : "transparent")

            Behavior on color { ColorAnimation { duration: 120 } }
        }

        // 选中指示条（左侧）
        Rectangle {
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            width: 3
            height: 24
            radius: 1.5
            color: Theme.accent
            visible: control.navChecked
        }
    }
}
