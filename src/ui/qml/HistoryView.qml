import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtMultimedia
import Voice9Phone

Item {
    id: historyView

    property string errorText: ""

    // ── 录音播放 ──
    // 当前播放的录音（URL + 标题），为空表示播放条隐藏
    property string playingUrl: ""
    property string playingTitle: ""
    property string playingSubtitle: ""
    property int playingRow: -1

    function playRecording(row, url, title, subtitle) {
        if (playingUrl === url) {
            // 同一条：切换暂停 / 继续
            if (player.playbackState === MediaPlayer.PlayingState) player.pause()
            else player.play()
            return
        }
        playingRow = row
        playingUrl = url
        playingTitle = title
        playingSubtitle = subtitle
        player.source = url
        player.play()
    }

    function closePlayer() {
        player.stop()
        player.source = ""
        playingUrl = ""
        playingRow = -1
    }

    function formatMs(ms) {
        var total = Math.max(0, Math.floor(ms / 1000))
        var m = Math.floor(total / 60)
        var sec = total % 60
        return m + ":" + (sec < 10 ? "0" : "") + sec
    }

    MediaPlayer {
        id: player
        audioOutput: AudioOutput { id: audioOut }
        onErrorOccurred: function(error, errorString) {
            historyView.showError("Cannot play recording: " + errorString)
            historyView.closePlayer()
        }
    }

    // 开始通话或离开页面时停止播放，避免和通话声音叠在一起
    Connections {
        target: callManager
        function onActiveCallChanged() {
            if (callManager.hasActiveCall && player.playbackState === MediaPlayer.PlayingState)
                player.pause()
        }
    }
    onVisibleChanged: if (!visible && player.playbackState === MediaPlayer.PlayingState) player.pause()

    // 回拨：使用该条记录绑定的 SIP 账号；账号已被删除时回退到默认账号并提示
    function callBack(number, accountId, videoEnabled) {
        if (videoEnabled === undefined)
            videoEnabled = false
        if (callManager.hasActiveCall)
            return
        if (accountId !== "" && accountManager.hasAccount(accountId)) {
            callManager.makeCall(number, videoEnabled, accountId)
        } else {
            if (accountId !== "")
                showError("Account " + accountId.split("@")[0] + " no longer exists, using default account")
            callManager.makeCall(number, videoEnabled)
        }
    }

    function showError(msg) {
        errorText = msg
        errorTimer.restart()
    }

    Connections {
        target: callManager
        function onCallFailed(reason) {
            // 只在本页可见时提示（拨号页有自己的提示条）
            if (historyView.visible)
                historyView.showError(reason)
        }
    }

    Timer {
        id: errorTimer
        interval: 4000
        onTriggered: historyView.errorText = ""
    }

    // 联系人姓名查找（号码 → 姓名），联系人变化时自动重建
    property var contactNames: ({})

    function rebuildContactNames() {
        var map = {}
        for (var i = 0; i < contactLookup.count; i++) {
            var item = contactLookup.itemAt(i)
            if (item && item.number !== "")
                map[item.number] = item.name
        }
        contactNames = map
    }

    Repeater {
        id: contactLookup
        model: contactsModel
        onCountChanged: Qt.callLater(historyView.rebuildContactNames)

        Item {
            property string name: model.name
            property string number: model.number
            onNameChanged: Qt.callLater(historyView.rebuildContactNames)
            onNumberChanged: Qt.callLater(historyView.rebuildContactNames)
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 24
        // 播放条出现时为其让出底部空间，避免遮住最后几条记录
        anchors.bottomMargin: playerBar.visible ? playerBar.height + 28 : 24
        spacing: 16

        // ── 标题行 ──
        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            Label {
                text: "Call History"
                font.pixelSize: 22
                font.bold: true
                color: Theme.textPrimary
            }

            Item { Layout.fillWidth: true }

            Button {
                text: "Clear All"
                flat: true
                visible: callHistoryModel.totalCount > 0
                Material.foreground: Theme.danger
                font.pixelSize: 13
                onClicked: clearDialog.open()
            }
        }

        // ── 筛选标签 + 搜索框 ──
        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            // 分段筛选：All / Inbound / Outbound / Missed
            Rectangle {
                implicitWidth: filterRow.implicitWidth + 8
                implicitHeight: 36
                radius: 10
                color: Theme.cardHover

                Row {
                    id: filterRow
                    anchors.centerIn: parent
                    spacing: 2

                    Repeater {
                        model: [
                            { key: "all",      label: "All",      icon: "" },
                            { key: "incoming", label: "Inbound",  icon: "qrc:/icons/history_inbound.svg" },
                            { key: "outgoing", label: "Outbound", icon: "qrc:/icons/history_outbound.svg" },
                            { key: "missed",   label: "Missed",   icon: "qrc:/icons/history_inbound_missed.svg" }
                        ]

                        AbstractButton {
                            id: tab
                            readonly property bool selected: callHistoryModel.filter === modelData.key
                            implicitWidth: tabRow.implicitWidth + 24
                            implicitHeight: 28
                            hoverEnabled: true
                            onClicked: callHistoryModel.filter = modelData.key

                            HoverHandler { cursorShape: Qt.PointingHandCursor }

                            background: Rectangle {
                                radius: 7
                                color: tab.selected ? Theme.card : (tab.hovered ? Theme.divider : "transparent")
                                border.width: tab.selected ? 1 : 0
                                border.color: Theme.divider
                                Behavior on color { ColorAnimation { duration: 100 } }
                            }

                            contentItem: Item {
                                Row {
                                    id: tabRow
                                    anchors.centerIn: parent
                                    spacing: 5

                                    Image {
                                        visible: modelData.icon !== ""
                                        anchors.verticalCenter: parent.verticalCenter
                                        width: 14
                                        height: 14
                                        sourceSize: Qt.size(14, 14)
                                        source: modelData.icon
                                    }
                                    Label {
                                        anchors.verticalCenter: parent.verticalCenter
                                        text: modelData.label
                                        font.pixelSize: 13
                                        font.weight: tab.selected ? Font.DemiBold : Font.Normal
                                        color: tab.selected ? Theme.textPrimary : Theme.textSecondary
                                    }
                                    // 未接来电数量角标
                                    Rectangle {
                                        visible: modelData.key === "missed" && callHistoryModel.missedCount > 0
                                        anchors.verticalCenter: parent.verticalCenter
                                        width: Math.max(18, badgeLabel.implicitWidth + 10)
                                        height: 18
                                        radius: 9
                                        color: Theme.dangerSoft

                                        Label {
                                            id: badgeLabel
                                            anchors.centerIn: parent
                                            text: callHistoryModel.missedCount
                                            font.pixelSize: 11
                                            font.weight: Font.DemiBold
                                            color: Theme.danger
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }

            Item { Layout.fillWidth: true }

            // 搜索框（号码 / 名称）
            TextField {
                id: searchField
                Layout.preferredWidth: 220
                Layout.preferredHeight: 36
                font.pixelSize: 13
                color: Theme.textPrimary
                leftPadding: 34
                rightPadding: 30
                topPadding: 0
                bottomPadding: 0
                verticalAlignment: Text.AlignVCenter
                selectByMouse: true
                onTextChanged: callHistoryModel.searchText = text
                Keys.onEscapePressed: clear()

                background: Rectangle {
                    radius: 10
                    color: Theme.inputBg
                    border.width: searchField.activeFocus ? 2 : 1
                    border.color: searchField.activeFocus ? Theme.accent : Theme.divider

                    Image {
                        anchors.left: parent.left
                        anchors.leftMargin: 11
                        anchors.verticalCenter: parent.verticalCenter
                        width: 15
                        height: 15
                        sourceSize: Qt.size(15, 15)
                        source: "qrc:/icons/search.svg"
                    }

                    // 自绘提示文字（Material 的 placeholder 获得焦点时会上浮）
                    Label {
                        anchors.left: parent.left
                        anchors.leftMargin: searchField.leftPadding
                        anchors.verticalCenter: parent.verticalCenter
                        visible: searchField.text.length === 0
                        text: "Search number or name"
                        font.pixelSize: 13
                        color: Theme.textMuted
                    }
                }

                // 清除搜索
                AbstractButton {
                    anchors.right: parent.right
                    anchors.rightMargin: 6
                    anchors.verticalCenter: parent.verticalCenter
                    width: 22
                    height: 22
                    visible: searchField.text.length > 0
                    focusPolicy: Qt.NoFocus
                    onClicked: searchField.clear()

                    HoverHandler { cursorShape: Qt.PointingHandCursor }

                    contentItem: Label {
                        text: "✕"
                        font.pixelSize: 12
                        color: Theme.textMuted
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    background: Item {}
                }
            }
        }

        // ── 通话记录列表（按日期分组）──
        ListView {
            id: historyList
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: callHistoryModel
            spacing: 6
            boundsBehavior: Flickable.StopAtBounds

            // 为滚动条预留右侧空间，避免压住行内容
            rightMargin: vbar.visible ? vbar.width + 4 : 0
            ScrollBar.vertical: ScrollBar { id: vbar; policy: ScrollBar.AsNeeded }

            section.property: "dateGroup"
            section.criteria: ViewSection.FullString
            section.delegate: Item {
                required property string section
                width: historyList.width - historyList.rightMargin
                height: 34

                Label {
                    anchors.left: parent.left
                    anchors.leftMargin: 4
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: 6
                    text: parent.section
                    font.pixelSize: 12
                    font.weight: Font.DemiBold
                    font.letterSpacing: 0.5
                    color: Theme.textMuted
                }
            }

            delegate: Rectangle {
                id: row
                required property int index
                required property string number
                required property string name
                required property string direction
                required property bool answered
                required property string account
                required property string durationText
                required property string timeText
                required property string recording
                required property bool hasRecording
                readonly property bool isPlaying: historyView.playingUrl !== ""
                                                  && historyView.playingUrl === recording

                readonly property bool inbound: direction === "incoming"
                readonly property bool missed: inbound && !answered
                readonly property string displayName: {
                    var contact = historyView.contactNames[number]
                    if (contact) return contact
                    return name !== "" ? name : number
                }
                readonly property bool hasName: displayName !== number

                width: historyList.width - historyList.rightMargin
                height: 64
                radius: 12
                color: rowHover.hovered ? Theme.cardHover : Theme.card
                border.width: 1
                border.color: isPlaying ? Theme.accent : Theme.divider

                Behavior on color { ColorAnimation { duration: 100 } }

                HoverHandler { id: rowHover }

                // 双击整行回拨
                TapHandler {
                    onDoubleTapped: historyView.callBack(row.number, row.account)
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 14
                    anchors.rightMargin: 14
                    spacing: 14

                    // 方向图标：↙ 呼入（绿，未接为红）/ ↗ 外呼（青绿，未接通为灰）
                    Rectangle {
                        Layout.preferredWidth: 38
                        Layout.preferredHeight: 38
                        radius: 19
                        color: row.missed ? Theme.dangerSoft
                             : row.inbound ? Theme.successSoft
                             : row.answered ? Theme.accentSoft : Theme.cardHover

                        Image {
                            anchors.centerIn: parent
                            width: 18
                            height: 18
                            sourceSize: Qt.size(18, 18)
                            source: row.inbound
                                    ? (row.answered ? "qrc:/icons/history_inbound.svg"
                                                    : "qrc:/icons/history_inbound_missed.svg")
                                    : (row.answered ? "qrc:/icons/history_outbound.svg"
                                                    : "qrc:/icons/history_outbound_failed.svg")
                        }
                    }

                    // 名称 / 号码 + 方向文字
                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        spacing: 3

                        Label {
                            Layout.fillWidth: true
                            text: row.displayName
                            font.pixelSize: 14
                            font.weight: Font.DemiBold
                            color: row.missed ? Theme.danger : Theme.textPrimary
                            elide: Text.ElideRight
                        }

                        Label {
                            Layout.fillWidth: true
                            text: {
                                var parts = []
                                parts.push(row.inbound ? "Inbound" : "Outbound")
                                if (row.hasName) parts.push(row.number)
                                if (row.account !== "") parts.push("via " + row.account.split("@")[0])
                                return parts.join("  ·  ")
                            }
                            font.pixelSize: 12
                            color: Theme.textSecondary
                            elide: Text.ElideRight
                        }
                    }

                    // 录音：有录音时常显播放按钮（播放中显示暂停）
                    AbstractButton {
                        id: playBtn
                        // 无录音时隐藏但保留占位（opacity），保证各行列对齐
                        opacity: row.hasRecording ? 1 : 0
                        enabled: row.hasRecording
                        Layout.preferredWidth: 34
                        Layout.preferredHeight: 34
                        hoverEnabled: true
                        focusPolicy: Qt.NoFocus
                        readonly property bool active: row.isPlaying
                                                       && player.playbackState === MediaPlayer.PlayingState
                        onClicked: historyView.playRecording(row.index, row.recording, row.displayName,
                                                             (row.inbound ? "Inbound" : "Outbound")
                                                             + "  ·  " + row.timeText)
                        HoverHandler { cursorShape: Qt.PointingHandCursor }

                        background: Rectangle {
                            radius: width / 2
                            color: playBtn.active ? Theme.accent
                                 : (playBtn.hovered || row.isPlaying ? Theme.accentSoft : "transparent")
                            border.width: playBtn.active ? 0 : 1
                            border.color: Theme.accentSoft
                            Behavior on color { ColorAnimation { duration: 100 } }
                        }
                        contentItem: Item {
                            Image {
                                anchors.centerIn: parent
                                anchors.horizontalCenterOffset: playBtn.active ? 0 : 1
                                width: 14
                                height: 14
                                sourceSize: Qt.size(14, 14)
                                source: playBtn.active ? "qrc:/icons/pause.svg" : "qrc:/icons/play_accent.svg"
                            }
                        }
                    }

                    // 时间 + 时长（固定宽度，保证各行播放按钮对齐）
                    ColumnLayout {
                        spacing: 3
                        Layout.alignment: Qt.AlignVCenter
                        // 嵌套 Layout 的 fillWidth 默认为 true，会与名称列按各自内容宽度
                        // 瓜分剩余空间，导致时间列宽度随行变化、播放按钮错位；这里锁死宽度
                        Layout.fillWidth: false
                        Layout.preferredWidth: 84
                        Layout.minimumWidth: 84
                        Layout.maximumWidth: 84

                        // 右对齐 + 等宽数字（tnum），HH:mm:ss 各行的冒号和数字上下对齐
                        Label {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignRight
                            text: row.timeText
                            font.pixelSize: 13
                            font.features: { "tnum": 1 }
                            color: Theme.textPrimary
                        }
                        Label {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignRight
                            text: row.durationText
                            font.features: { "tnum": 1 }
                            font.pixelSize: 12
                            color: row.missed ? Theme.danger : Theme.textMuted
                        }
                    }

                    // 操作按钮：悬停时显示（回拨 / 视频回拨 / 文件夹 / 删除）
                    Row {
                        spacing: 6
                        // 固定宽度（4 个 34px 按钮 + 3 个间距）：无录音行的文件夹按钮只隐藏不收起，
                        // 否则各行右侧列（播放按钮、时间）会因宽度不同而错位
                        Layout.preferredWidth: 34 * 4 + 6 * 3
                        opacity: rowHover.hovered ? 1 : 0
                        Behavior on opacity { NumberAnimation { duration: 120 } }

                        RowIconButton {
                            iconSource: "qrc:/icons/phone_white.svg"
                            filled: true
                            enabled: !callManager.hasActiveCall && rowHover.hovered
                            tip: row.account !== "" ? "Call back via " + row.account : "Call back"
                            onClicked: historyView.callBack(row.number, row.account)
                        }
                        RowIconButton {
                            iconSource: "qrc:/icons/video_white.svg"
                            filled: true
                            enabled: !callManager.hasActiveCall && rowHover.hovered
                            tip: row.account !== "" ? "Video call back via " + row.account : "Video call back"
                            onClicked: historyView.callBack(row.number, row.account, true)
                        }
                        RowIconButton {
                            iconSource: "qrc:/icons/folder.svg"
                            opacity: row.hasRecording ? 1 : 0
                            enabled: row.hasRecording && rowHover.hovered
                            tip: "Show recording in Finder"
                            onClicked: callHistoryModel.revealRecording(row.index)
                        }
                        RowIconButton {
                            iconSource: "qrc:/icons/delete.svg"
                            enabled: rowHover.hovered
                            tip: "Delete"
                            onClicked: {
                                if (row.isPlaying) historyView.closePlayer()
                                callHistoryModel.remove(row.index)
                            }
                        }
                    }
                }
            }

            // 空状态：无记录 / 无匹配
            ColumnLayout {
                anchors.centerIn: parent
                spacing: 12
                visible: historyList.count === 0

                Image {
                    source: "qrc:/icons/phone.svg"
                    width: 48
                    height: 48
                    sourceSize: Qt.size(48, 48)
                    opacity: 0.5
                    Layout.alignment: Qt.AlignHCenter
                }

                Label {
                    text: callHistoryModel.totalCount === 0 ? "No call history" : "No matching calls"
                    font.pixelSize: 15
                    color: Theme.textMuted
                    Layout.alignment: Qt.AlignHCenter
                }
            }
        }
    }

    // 录音播放条（底部，播放录音时出现）
    Rectangle {
        id: playerBar
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 16
        height: 64
        radius: 14
        color: Theme.card
        border.width: 1
        border.color: Theme.divider
        visible: historyView.playingUrl !== ""

        // 轻微投影
        Rectangle {
            z: -1
            anchors.fill: parent
            anchors.topMargin: 2
            anchors.bottomMargin: -2
            radius: parent.radius
            color: "#14000000"
        }

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 12
            anchors.rightMargin: 12
            spacing: 12

            // 播放 / 暂停
            AbstractButton {
                id: barPlay
                Layout.preferredWidth: 40
                Layout.preferredHeight: 40
                focusPolicy: Qt.NoFocus
                onClicked: player.playbackState === MediaPlayer.PlayingState ? player.pause() : player.play()
                HoverHandler { cursorShape: Qt.PointingHandCursor }
                background: Rectangle {
                    radius: width / 2
                    color: barPlay.pressed ? Theme.accentPressed : Theme.accent
                }
                contentItem: Item {
                    Image {
                        anchors.centerIn: parent
                        anchors.horizontalCenterOffset: player.playbackState === MediaPlayer.PlayingState ? 0 : 1
                        width: 16
                        height: 16
                        sourceSize: Qt.size(16, 16)
                        source: player.playbackState === MediaPlayer.PlayingState
                                ? "qrc:/icons/pause.svg" : "qrc:/icons/play.svg"
                    }
                }
            }

            // 标题
            ColumnLayout {
                Layout.preferredWidth: 160
                spacing: 2
                Label {
                    Layout.fillWidth: true
                    text: historyView.playingTitle
                    font.pixelSize: 13
                    font.weight: Font.DemiBold
                    color: Theme.textPrimary
                    elide: Text.ElideRight
                }
                Label {
                    Layout.fillWidth: true
                    text: historyView.playingSubtitle
                    font.pixelSize: 11
                    color: Theme.textMuted
                    elide: Text.ElideRight
                }
            }

            // 进度
            Label {
                text: historyView.formatMs(seek.pressed ? seek.value : player.position)
                font.pixelSize: 12
                font.family: "Menlo"
                color: Theme.textSecondary
            }
            Slider {
                id: seek
                Layout.fillWidth: true
                from: 0
                to: Math.max(1, player.duration)
                value: player.position
                enabled: player.seekable
                onMoved: player.position = value
            }
            Label {
                text: historyView.formatMs(player.duration)
                font.pixelSize: 12
                font.family: "Menlo"
                color: Theme.textSecondary
            }

            // 关闭
            AbstractButton {
                id: barClose
                Layout.preferredWidth: 30
                Layout.preferredHeight: 30
                focusPolicy: Qt.NoFocus
                hoverEnabled: true
                onClicked: historyView.closePlayer()
                HoverHandler { cursorShape: Qt.PointingHandCursor }
                background: Rectangle {
                    radius: width / 2
                    color: barClose.hovered ? Theme.cardHover : "transparent"
                }
                contentItem: Item {
                    Image {
                        anchors.centerIn: parent
                        width: 14
                        height: 14
                        sourceSize: Qt.size(14, 14)
                        source: "qrc:/icons/close_gray.svg"
                    }
                }
            }
        }
    }

    // 提示条（底部居中，4 秒后自动消失）
    Rectangle {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: playerBar.visible ? playerBar.height + 28 : 24
        width: Math.min(historyErrorLabel.implicitWidth + 32, parent.width - 40)
        height: 36
        radius: 18
        color: Theme.danger
        visible: opacity > 0
        opacity: historyView.errorText !== "" ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: 250 } }

        Label {
            id: historyErrorLabel
            anchors.centerIn: parent
            width: Math.min(implicitWidth, parent.parent.width - 72)
            text: historyView.errorText
            color: "white"
            font.pixelSize: 14
            elide: Text.ElideRight
        }
    }

    // 清空确认
    Dialog {
        id: clearDialog
        anchors.centerIn: parent
        modal: true
        title: "Clear call history?"
        standardButtons: Dialog.Cancel | Dialog.Ok
        onAccepted: callHistoryModel.clear()

        Label {
            text: "All " + callHistoryModel.totalCount + " records will be permanently deleted."
            font.pixelSize: 13
            color: Theme.textSecondary
        }
    }

    // 行内圆形图标按钮
    component RowIconButton: AbstractButton {
        id: iconBtn
        property string iconSource: ""
        property bool filled: false
        property string tip: ""

        width: 34
        height: 34
        hoverEnabled: true
        focusPolicy: Qt.NoFocus

        HoverHandler { cursorShape: iconBtn.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor }

        ToolTip.visible: hovered && tip !== ""
        ToolTip.delay: 600
        ToolTip.text: tip

        background: Rectangle {
            radius: width / 2
            color: iconBtn.filled
                   ? (iconBtn.pressed ? Theme.successPressed : Theme.success)
                   : (iconBtn.pressed ? Theme.divider : (iconBtn.hovered ? Theme.card : "transparent"))
            opacity: iconBtn.enabled || !iconBtn.filled ? 1 : 0.4
            border.width: iconBtn.filled ? 0 : 1
            border.color: iconBtn.hovered ? Theme.divider : "transparent"
        }

        contentItem: Item {
            Image {
                anchors.centerIn: parent
                width: 16
                height: 16
                sourceSize: Qt.size(16, 16)
                source: iconBtn.iconSource
            }
        }
    }
}
