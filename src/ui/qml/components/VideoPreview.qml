import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Voice9Phone

/**
 * 视频预览组件
 *
 * 用于显示本地或远端视频流。
 * 在 PJSIP 视频窗口可用时，通过窗口 ID 嵌入原生视频渲染。
 */
Item {
    id: videoPreview

    property bool isLocal: false
    property int videoWindowId: -1

    // 背景
    Rectangle {
        anchors.fill: parent
        color: Theme.card
        radius: 10

        // 占位图标
        ColumnLayout {
            anchors.centerIn: parent
            spacing: 8
            visible: videoWindowId < 0

            Label {
                text: isLocal ? "\u{1F4F7}" : "\u{1F4FA}"
                font.pixelSize: 32
                Layout.alignment: Qt.AlignHCenter
            }

            Label {
                text: isLocal ? "本地预览" : "远端视频"
                font.pixelSize: 12
                color: Theme.textSecondary
                Layout.alignment: Qt.AlignHCenter
            }
        }

        // 当视频窗口可用时，这里将嵌入原生视频渲染
        // 实际实现需要通过 QQuickWidget 或原生窗口句柄
    }
}
