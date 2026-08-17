import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// 导航按钮组件
ToolButton {
    property string iconText: ""
    property string label: ""

    contentItem: ColumnLayout {
        spacing: 2
        Label {
            text: iconText
            font.pixelSize: 22
            color: parent.enabled ? "white" : "#7F8C8D"
            horizontalAlignment: Text.AlignHCenter
            Layout.alignment: Qt.AlignHCenter
        }
        Label {
            text: label
            font.pixelSize: 10
            color: parent.enabled ? "#BDC3C7" : "#7F8C8D"
            horizontalAlignment: Text.AlignHCenter
            Layout.alignment: Qt.AlignHCenter
        }
    }

    background: Rectangle {
        color: parent.checked ? "#34495E" : (parent.hovered ? "#34495E" : "transparent")
        opacity: parent.hovered ? 0.5 : 1.0
    }
}
