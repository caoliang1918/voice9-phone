import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Voice9Phone

/**
 * 联系人页：左侧按首字母分组的列表（搜索 / 新增），右侧选中联系人的详情卡
 *（拨打、编辑、删除、最近通话）。
 */
Item {
    id: contactsView

    property string errorText: ""

    // 当前选中联系人（源模型行号 + 快照），-1 表示未选中
    property int selectedRow: -1
    property string selectedName: ""
    property string selectedNumber: ""
    // 通话记录变化时递增，驱动详情卡"最近通话"刷新
    property int historyRevision: 0

    function select(row, name, number) {
        selectedRow = row
        selectedName = name
        selectedNumber = number
    }

    function clearSelection() {
        select(-1, "", "")
    }

    function call(number) {
        if (!callManager.hasActiveCall)
            callManager.makeCall(number, false)
    }

    function callVideo(number) {
        if (!callManager.hasActiveCall)
            callManager.makeCall(number, true)
    }

    function showError(msg) {
        errorText = msg
        errorTimer.restart()
    }

    // 头像底色：按名称哈希取一组柔和色，同一联系人颜色固定
    readonly property var avatarPalette: [
        { bg: "#CCFBF1", fg: "#0F766E" }, { bg: "#DBEAFE", fg: "#1D4ED8" },
        { bg: "#FCE7F3", fg: "#BE185D" }, { bg: "#FEF3C7", fg: "#B45309" },
        { bg: "#EDE9FE", fg: "#6D28D9" }, { bg: "#DCFCE7", fg: "#15803D" },
        { bg: "#FFE4E6", fg: "#BE123C" }, { bg: "#E0F2FE", fg: "#0369A1" }
    ]
    function avatarColors(name) {
        var h = 0
        for (var i = 0; i < name.length; i++)
            h = (h * 31 + name.charCodeAt(i)) >>> 0
        return avatarPalette[h % avatarPalette.length]
    }

    Timer {
        id: errorTimer
        interval: 4000
        onTriggered: contactsView.errorText = ""
    }

    Connections {
        target: callManager
        function onCallFailed(reason) {
            if (contactsView.visible)
                contactsView.showError(reason)
        }
    }

    Connections {
        target: callHistoryModel
        function onCountsChanged() { contactsView.historyRevision++ }
    }

    // 联系人被删除/修改后同步选中状态
    Connections {
        target: contactsModel
        function onRowsRemoved() { contactsView.clearSelection() }
        function onModelReset() { contactsView.clearSelection() }
        function onDataChanged(topLeft) {
            if (topLeft.row === contactsView.selectedRow) {
                contactsView.selectedName = contactsModel.data(topLeft, Qt.UserRole + 1)
                contactsView.selectedNumber = contactsModel.data(topLeft, Qt.UserRole + 2)
            }
        }
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        // ════════════ 左栏：列表 ════════════
        Rectangle {
            Layout.preferredWidth: 340
            Layout.fillHeight: true
            color: Theme.card

            Rectangle {
                anchors.right: parent.right
                width: 1
                height: parent.height
                color: Theme.divider
            }

            ColumnLayout {
                anchors.fill: parent
                anchors.topMargin: 20
                spacing: 14

                // 标题行
                RowLayout {
                    Layout.fillWidth: true
                    Layout.leftMargin: 20
                    Layout.rightMargin: 16
                    spacing: 8

                    Label {
                        text: "Contacts"
                        font.pixelSize: 22
                        font.bold: true
                        color: Theme.textPrimary
                    }
                    Label {
                        visible: contactsList.count > 0
                        text: contactsList.count
                        font.pixelSize: 13
                        color: Theme.textMuted
                        Layout.alignment: Qt.AlignBaseline
                    }
                    Item { Layout.fillWidth: true }

                    // 新增（圆形 +）
                    AbstractButton {
                        id: addButton
                        implicitWidth: 34
                        implicitHeight: 34
                        hoverEnabled: true
                        onClicked: contactDialog.openFor(-1, "", "")
                        HoverHandler { cursorShape: Qt.PointingHandCursor }

                        background: Rectangle {
                            radius: width / 2
                            color: addButton.pressed ? Theme.accentPressed : Theme.accent
                            scale: addButton.pressed ? 0.94 : 1
                            Behavior on scale { NumberAnimation { duration: 90 } }
                        }
                        contentItem: Item {
                            Image {
                                anchors.centerIn: parent
                                width: 16
                                height: 16
                                sourceSize: Qt.size(16, 16)
                                source: "qrc:/icons/add_white.svg"
                            }
                        }
                    }
                }

                // 搜索框
                TextField {
                    id: searchField
                    Layout.fillWidth: true
                    Layout.leftMargin: 16
                    Layout.rightMargin: 16
                    Layout.preferredHeight: 36
                    color: Theme.textPrimary
                    selectByMouse: true
                    font.pixelSize: 13
                    leftPadding: 34
                    rightPadding: 30
                    topPadding: 0
                    bottomPadding: 0
                    verticalAlignment: Text.AlignVCenter
                    onTextChanged: contactsProxy.setFilterFixedString(text.trim())
                    Keys.onEscapePressed: clear()

                    background: Rectangle {
                        radius: 10
                        color: searchField.activeFocus ? Theme.inputBg : Theme.contentBg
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
                            text: "Search name or number"
                            font.pixelSize: 13
                            color: Theme.textMuted
                        }
                    }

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
                        background: Item {}
                        contentItem: Label {
                            text: "✕"
                            font.pixelSize: 12
                            color: Theme.textMuted
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                    }
                }

                // 联系人列表（按首字母分组）
                ListView {
                    id: contactsList
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    model: contactsProxy
                    boundsBehavior: Flickable.StopAtBounds
                    bottomMargin: 12
                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                    section.property: "initial"
                    section.criteria: ViewSection.FullString
                    section.delegate: Item {
                        required property string section
                        width: contactsList.width
                        height: 28

                        Label {
                            anchors.left: parent.left
                            anchors.leftMargin: 22
                            anchors.bottom: parent.bottom
                            anchors.bottomMargin: 4
                            text: parent.section
                            font.pixelSize: 12
                            font.weight: Font.DemiBold
                            color: Theme.textMuted
                        }
                    }

                    delegate: Item {
                        id: item
                        required property string name
                        required property string number
                        required property int row
                        readonly property bool selected: contactsView.selectedRow === row
                        readonly property var colors: contactsView.avatarColors(name)

                        width: contactsList.width
                        height: 56

                        Rectangle {
                            anchors.fill: parent
                            anchors.leftMargin: 8
                            anchors.rightMargin: 8
                            radius: 10
                            color: item.selected ? Theme.accentSoft
                                 : (itemHover.hovered ? Theme.cardHover : "transparent")
                            Behavior on color { ColorAnimation { duration: 100 } }
                        }

                        HoverHandler { id: itemHover; cursorShape: Qt.PointingHandCursor }
                        TapHandler {
                            onTapped: contactsView.select(item.row, item.name, item.number)
                            onDoubleTapped: contactsView.call(item.number)
                        }

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 20
                            anchors.rightMargin: 20
                            spacing: 12

                            Avatar {
                                name: item.name
                                size: 36
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 1
                                Label {
                                    Layout.fillWidth: true
                                    text: item.name
                                    font.pixelSize: 14
                                    font.weight: Font.Medium
                                    color: Theme.textPrimary
                                    elide: Text.ElideRight
                                }
                                Label {
                                    Layout.fillWidth: true
                                    text: item.number
                                    font.pixelSize: 12
                                    color: Theme.textSecondary
                                    elide: Text.ElideRight
                                }
                            }
                        }
                    }

                    // 空状态
                    ColumnLayout {
                        anchors.centerIn: parent
                        width: parent.width - 48
                        spacing: 10
                        visible: contactsList.count === 0

                        Image {
                            Layout.alignment: Qt.AlignHCenter
                            Layout.preferredWidth: 40
                            Layout.preferredHeight: 40
                            sourceSize: Qt.size(40, 40)
                            source: "qrc:/icons/user.svg"
                            opacity: 0.5
                        }
                        Label {
                            Layout.alignment: Qt.AlignHCenter
                            text: searchField.text.length > 0 ? "No matching contacts" : "No contacts yet"
                            font.pixelSize: 14
                            color: Theme.textSecondary
                        }
                        Label {
                            Layout.alignment: Qt.AlignHCenter
                            visible: searchField.text.length === 0
                            text: "Click + to add your first contact"
                            font.pixelSize: 12
                            color: Theme.textMuted
                        }
                    }
                }
            }
        }

        // ════════════ 右栏：详情 ════════════
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            // 未选中：提示
            ColumnLayout {
                anchors.centerIn: parent
                spacing: 8
                visible: contactsView.selectedRow < 0

                Image {
                    Layout.alignment: Qt.AlignHCenter
                    Layout.preferredWidth: 56
                    Layout.preferredHeight: 56
                    sourceSize: Qt.size(56, 56)
                    source: "qrc:/icons/user.svg"
                    opacity: 0.35
                }
                Label {
                    Layout.alignment: Qt.AlignHCenter
                    text: contactsList.count > 0 ? "Select a contact" : "Your contacts will appear here"
                    font.pixelSize: 14
                    color: Theme.textMuted
                }
            }

            // 选中：详情卡
            Flickable {
                anchors.fill: parent
                visible: contactsView.selectedRow >= 0
                contentHeight: detailColumn.implicitHeight + 64
                clip: true
                boundsBehavior: Flickable.StopAtBounds

                ColumnLayout {
                    id: detailColumn
                    width: Math.min(parent.width - 64, 520)
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: 40
                    spacing: 24

                    // 头像 + 名称 + 号码
                    ColumnLayout {
                        Layout.alignment: Qt.AlignHCenter
                        spacing: 10

                        Avatar {
                            Layout.alignment: Qt.AlignHCenter
                            name: contactsView.selectedName
                            size: 88
                        }
                        Label {
                            Layout.alignment: Qt.AlignHCenter
                            Layout.maximumWidth: detailColumn.width
                            text: contactsView.selectedName
                            font.pixelSize: 24
                            font.weight: Font.DemiBold
                            color: Theme.textPrimary
                            elide: Text.ElideRight
                        }
                        Label {
                            Layout.alignment: Qt.AlignHCenter
                            text: contactsView.selectedNumber
                            font.pixelSize: 15
                            color: Theme.textSecondary
                        }
                    }

                    // 操作按钮：拨打 / 视频呼叫 / 编辑 / 删除
                    RowLayout {
                        Layout.alignment: Qt.AlignHCenter
                        spacing: 8

                        ActionButton {
                            label: "Call"
                            iconSource: "qrc:/icons/phone_white.svg"
                            primary: true
                            enabled: !callManager.hasActiveCall
                            onClicked: contactsView.call(contactsView.selectedNumber)
                        }
                        ActionButton {
                            label: "Video Call"
                            iconSource: "qrc:/icons/video_white.svg"
                            primary: true
                            enabled: !callManager.hasActiveCall
                            onClicked: contactsView.callVideo(contactsView.selectedNumber)
                        }
                        ActionButton {
                            label: "Edit"
                            iconSource: "qrc:/icons/edit.svg"
                            onClicked: contactDialog.openFor(contactsView.selectedRow,
                                                             contactsView.selectedName,
                                                             contactsView.selectedNumber)
                        }
                        ActionButton {
                            label: "Delete"
                            iconSource: "qrc:/icons/delete.svg"
                            danger: true
                            onClicked: deleteDialog.open()
                        }
                    }

                    // 最近通话
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: recentColumn.implicitHeight + 8
                        radius: 14
                        color: Theme.card
                        border.width: 1
                        border.color: Theme.divider

                        ColumnLayout {
                            id: recentColumn
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.top: parent.top
                            spacing: 0

                            Label {
                                Layout.leftMargin: 18
                                Layout.topMargin: 14
                                Layout.bottomMargin: 6
                                text: "Recent calls"
                                font.pixelSize: 13
                                font.weight: Font.DemiBold
                                color: Theme.textPrimary
                            }

                            Repeater {
                                id: recentRepeater
                                model: {
                                    contactsView.historyRevision  // 依赖：通话记录变化时重新计算
                                    return contactsView.selectedNumber !== ""
                                           ? callHistoryModel.recentCalls(contactsView.selectedNumber, 5) : []
                                }

                                RowLayout {
                                    required property var modelData
                                    readonly property bool inbound: modelData.direction === "incoming"
                                    readonly property bool missed: inbound && !modelData.answered
                                    Layout.fillWidth: true
                                    Layout.leftMargin: 18
                                    Layout.rightMargin: 18
                                    Layout.preferredHeight: 40
                                    spacing: 10

                                    Image {
                                        Layout.preferredWidth: 16
                                        Layout.preferredHeight: 16
                                        sourceSize: Qt.size(16, 16)
                                        source: parent.inbound
                                                ? (modelData.answered ? "qrc:/icons/history_inbound.svg"
                                                                      : "qrc:/icons/history_inbound_missed.svg")
                                                : (modelData.answered ? "qrc:/icons/history_outbound.svg"
                                                                      : "qrc:/icons/history_outbound_failed.svg")
                                    }
                                    Label {
                                        text: parent.inbound ? "Inbound" : "Outbound"
                                        font.pixelSize: 13
                                        color: parent.missed ? Theme.danger : Theme.textPrimary
                                    }
                                    Label {
                                        Layout.fillWidth: true
                                        text: modelData.account !== "" ? "via " + modelData.account.split("@")[0] : ""
                                        font.pixelSize: 12
                                        color: Theme.textMuted
                                        elide: Text.ElideRight
                                    }
                                    Label {
                                        text: modelData.when
                                        font.pixelSize: 12
                                        color: Theme.textSecondary
                                    }
                                    Label {
                                        Layout.preferredWidth: 64
                                        horizontalAlignment: Text.AlignRight
                                        text: modelData.durationText
                                        font.pixelSize: 12
                                        color: parent.missed ? Theme.danger : Theme.textMuted
                                    }
                                }
                            }

                            Label {
                                visible: recentRepeater.count === 0
                                Layout.leftMargin: 18
                                Layout.bottomMargin: 14
                                text: "No calls with this contact yet"
                                font.pixelSize: 12
                                color: Theme.textMuted
                            }
                        }
                    }
                }
            }

            // 提示条（底部居中，4 秒后自动消失）
            Rectangle {
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.bottom: parent.bottom
                anchors.bottomMargin: 24
                width: Math.min(contactErrorLabel.implicitWidth + 32, parent.width - 40)
                height: 36
                radius: 18
                color: Theme.danger
                visible: opacity > 0
                opacity: contactsView.errorText !== "" ? 1 : 0
                Behavior on opacity { NumberAnimation { duration: 250 } }

                Label {
                    id: contactErrorLabel
                    anchors.centerIn: parent
                    text: contactsView.errorText
                    color: "white"
                    font.pixelSize: 14
                    elide: Text.ElideRight
                }
            }
        }
    }

    // ── 新增 / 编辑联系人 ──
    Dialog {
        id: contactDialog
        property int editRow: -1   // -1 = 新增
        readonly property string trimmedName: nameField.text.trim()
        readonly property string trimmedNumber: numberField.text.trim()
        readonly property bool duplicate: trimmedNumber !== ""
                                          && contactsModel.hasNumber(trimmedNumber, editRow)
        readonly property bool valid: trimmedName !== "" && trimmedNumber !== "" && !duplicate

        function openFor(rowIndex, name, number) {
            editRow = rowIndex
            nameField.text = name
            numberField.text = number
            open()
            nameField.forceActiveFocus()
        }

        function save() {
            if (!valid)
                return
            if (editRow >= 0) {
                contactsModel.updateContact(editRow, trimmedName, trimmedNumber)
            } else {
                contactsModel.addContact(trimmedName, trimmedNumber)
                // 新增后选中它（新联系人追加在源模型末尾）
                contactsView.select(contactsModel.rowCount() - 1, trimmedName, trimmedNumber)
                searchField.clear()
            }
            close()
        }

        title: editRow >= 0 ? "Edit contact" : "New contact"
        anchors.centerIn: parent
        modal: true
        width: 380
        padding: 22
        Material.background: Theme.card
        Material.roundedScale: Material.MediumScale

        ColumnLayout {
            anchors.fill: parent
            spacing: 14

            FormField {
                id: nameField
                label: "Name"
                placeholder: "e.g. Alice"
                onSubmitted: numberField.forceActiveFocus()
                onTabPressed: numberField.forceActiveFocus()
            }
            FormField {
                id: numberField
                label: "Number"
                placeholder: "Phone number or SIP address"
                error: contactDialog.duplicate ? "This number is already in your contacts" : ""
                onSubmitted: contactDialog.save()
                onTabPressed: nameField.forceActiveFocus()
            }
        }

        footer: DialogButtonBox {
            padding: 16
            spacing: 8
            background: Item {}
            DialogButton { text: "Cancel"; DialogButtonBox.buttonRole: DialogButtonBox.RejectRole }
            DialogButton {
                text: contactDialog.editRow >= 0 ? "Save" : "Add"
                primary: true
                enabled: contactDialog.valid
                DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
            }
        }

        onAccepted: save()
    }

    // ── 删除确认 ──
    Dialog {
        id: deleteDialog
        title: "Delete contact?"
        anchors.centerIn: parent
        modal: true
        width: 380
        padding: 22
        Material.background: Theme.card
        Material.roundedScale: Material.MediumScale

        Label {
            width: parent.width
            text: "\"" + contactsView.selectedName + "\" will be permanently removed."
            wrapMode: Text.WordWrap
            font.pixelSize: 13
            color: Theme.textSecondary
        }

        footer: DialogButtonBox {
            padding: 16
            spacing: 8
            background: Item {}
            DialogButton { text: "Cancel"; DialogButtonBox.buttonRole: DialogButtonBox.RejectRole }
            DialogButton {
                text: "Delete"
                primary: true
                danger: true
                DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
            }
        }

        onAccepted: contactsModel.removeContact(contactsView.selectedRow)
    }

    // ════════════ 组件 ════════════

    // 圆形首字头像（颜色按名称固定）
    component Avatar: Rectangle {
        property string name: ""
        property real size: 40
        readonly property var colors: contactsView.avatarColors(name)

        Layout.preferredWidth: size
        Layout.preferredHeight: size
        width: size
        height: size
        radius: size / 2
        color: colors.bg

        Label {
            anchors.centerIn: parent
            text: parent.name.trim().length > 0 ? parent.name.trim().charAt(0).toUpperCase() : "#"
            font.pixelSize: parent.size * 0.42
            font.weight: Font.DemiBold
            color: parent.colors.fg
        }
    }

    // 详情卡操作按钮：圆形图标 + 下方文字
    component ActionButton: AbstractButton {
        id: action
        property string label: ""
        property string iconSource: ""
        property bool primary: false
        property bool danger: false

        implicitWidth: 64
        implicitHeight: 76
        hoverEnabled: true
        focusPolicy: Qt.NoFocus
        HoverHandler { cursorShape: action.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor }

        background: Item {}
        contentItem: ColumnLayout {
            spacing: 6
            Rectangle {
                Layout.alignment: Qt.AlignHCenter
                Layout.preferredWidth: 52
                Layout.preferredHeight: 52
                radius: 26
                opacity: action.enabled ? 1 : 0.4
                scale: action.pressed ? 0.94 : 1
                Behavior on scale { NumberAnimation { duration: 90 } }
                color: action.primary
                       ? (action.pressed ? Theme.successPressed : Theme.success)
                       : action.danger
                         ? (action.hovered ? Theme.dangerSoft : Theme.card)
                         : (action.hovered ? Theme.cardHover : Theme.card)
                border.width: action.primary ? 0 : 1
                border.color: action.danger && action.hovered ? "#FECACA" : Theme.divider

                Image {
                    anchors.centerIn: parent
                    width: 20
                    height: 20
                    sourceSize: Qt.size(20, 20)
                    source: action.iconSource
                }
            }
            Label {
                Layout.alignment: Qt.AlignHCenter
                text: action.label
                font.pixelSize: 12
                color: action.danger ? Theme.danger : Theme.textSecondary
            }
        }
    }

    // 表单输入：上方标签 + 输入框 + 错误提示
    component FormField: ColumnLayout {
        id: field
        property string label: ""
        property string placeholder: ""
        property string error: ""
        property alias text: input.text
        signal submitted()
        signal tabPressed()
        function forceActiveFocus() { input.forceActiveFocus() }

        Layout.fillWidth: true
        spacing: 6

        Label {
            text: field.label
            font.pixelSize: 12
            font.weight: Font.Medium
            color: Theme.textSecondary
        }
        TextField {
            id: input
            Layout.fillWidth: true
            Layout.preferredHeight: 40
            // 不用 placeholderText：Material 风格获得焦点时会把它浮到边框上，改为自绘
            color: Theme.textPrimary
            font.pixelSize: 14
            selectByMouse: true
            leftPadding: 12
            rightPadding: 12
            topPadding: 0
            bottomPadding: 0
            verticalAlignment: Text.AlignVCenter
            Keys.onTabPressed: field.tabPressed()
            Keys.onReturnPressed: field.submitted()
            Keys.onEnterPressed: field.submitted()

            background: Rectangle {
                radius: 10
                color: Theme.inputBg
                border.width: input.activeFocus ? 2 : 1
                border.color: field.error !== "" ? Theme.danger
                            : (input.activeFocus ? Theme.accent : Theme.border)

                Label {
                    anchors.left: parent.left
                    anchors.leftMargin: input.leftPadding
                    anchors.verticalCenter: parent.verticalCenter
                    visible: input.text.length === 0
                    text: field.placeholder
                    font.pixelSize: 14
                    color: Theme.textMuted
                }
            }
        }
        Label {
            visible: field.error !== ""
            text: field.error
            font.pixelSize: 12
            color: Theme.danger
        }
    }

    // 对话框按钮：主按钮为实心色块，其余为文字按钮
    component DialogButton: AbstractButton {
        id: dlgBtn
        property bool primary: false
        property bool danger: false

        implicitWidth: Math.max(80, dlgLabel.implicitWidth + 32)
        implicitHeight: 36
        hoverEnabled: true
        HoverHandler { cursorShape: dlgBtn.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor }

        background: Rectangle {
            radius: 10
            opacity: dlgBtn.enabled ? 1 : 0.4
            color: dlgBtn.primary
                   ? (dlgBtn.danger ? (dlgBtn.pressed ? Theme.dangerPressed : Theme.danger)
                                    : (dlgBtn.pressed ? Theme.accentPressed : Theme.accent))
                   : (dlgBtn.hovered ? Theme.cardHover : "transparent")
        }
        contentItem: Label {
            id: dlgLabel
            text: dlgBtn.text
            font.pixelSize: 13
            font.weight: Font.DemiBold
            color: dlgBtn.primary ? "white" : Theme.textSecondary
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
    }
}
