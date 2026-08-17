import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// 通话操作按钮组件
ColumnLayout {
    property string iconText: ""
    property string label: ""
    property bool active: false
    signal clicked()

    spacing: 4

    RoundButton {
        Layout.preferredWidth: 56
        Layout.preferredHeight: 56
        Layout.alignment: Qt.AlignHCenter
        text: iconText
        font.pixelSize: 20
        Material.background: active ? Material.accent : "#34495E"

        onClicked: parent.clicked()
    }

    Label {
        text: label
        font.pixelSize: 11
        color: "#BDC3C7"
        Layout.alignment: Qt.AlignHCenter
    }
}
