import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQuick.Dialogs
import QtMultimedia
import Voice9Phone

// 设置页：左侧分区导航 + 右侧分组卡片（参考 macOS 系统设置布局）
Item {
    id: settingsView

    // 当前正在编辑的账号 ID，空字符串表示新增
    property string editingAccountId: ""

    // SIP 注册状态常量（对应 SipAccount::RegState 枚举值）
    readonly property int regStateUnregistered: 0
    readonly property int regStateRegistering: 1
    readonly property int regStateRegistered: 2
    readonly property int regStateFailed: 3

    // 当前选中的分区索引
    property int currentSection: 0

    // 分区导航数据
    readonly property var sections: [
        { label: "Accounts", icon: "accounts", desc: "SIP accounts and registration" },
        { label: "Audio",    icon: "audio",    desc: "Devices, levels and ring tone" },
        { label: "Video",    icon: "video",    desc: "Camera selection" },
        { label: "Network",  icon: "network",  desc: "DTMF, encryption, ports and codecs" },
        { label: "General",  icon: "general",  desc: "Auto answer and app behaviour" },
        { label: "License",  icon: "general",  desc: "Authorization and activation" }
    ]

    // ─── 铃声文件路径解析 ─────────────────────────────────────────
    // 内置资源（如 "ring.wav"）→ qrc:/sounds/ring.wav
    // 绝对路径（如 "/Users/xxx/custom.wav"）→ file:///Users/xxx/custom.wav
    function resolveRingToneSource(fileName) {
        if (fileName === "" || fileName === undefined) return ""
        // 绝对路径
        if (fileName.startsWith("/") || fileName.startsWith("file://")
            || fileName.match(/^[A-Z]:\\/i)) {
            return fileName.startsWith("file://") ? fileName : "file://" + fileName
        }
        // 内置资源
        return "qrc:/sounds/" + fileName
    }

    // ═══════════════════════════════════════════════════════════════
    // 可复用内联组件
    // ═══════════════════════════════════════════════════════════════

    // 分组卡片：白底圆角 + 可选标题/副标题 + 右上角操作位，内容按行堆叠
    component SettingsCard: Rectangle {
        id: card
        property string title: ""
        property string subtitle: ""
        default property alias content: cardBody.data
        property alias headerActions: headerActionRow.data

        Layout.fillWidth: true
        implicitHeight: cardColumn.implicitHeight
        radius: 14
        color: Theme.card
        border.width: 1
        border.color: Theme.divider

        ColumnLayout {
            id: cardColumn
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            spacing: 0

            // 标题区
            RowLayout {
                visible: card.title !== ""
                Layout.fillWidth: true
                Layout.leftMargin: 20
                Layout.rightMargin: 16
                Layout.topMargin: 16
                Layout.bottomMargin: 8
                spacing: 12

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    Label {
                        text: card.title
                        font.pixelSize: 15
                        font.weight: Font.DemiBold
                        color: Theme.textPrimary
                    }
                    Label {
                        visible: card.subtitle !== ""
                        text: card.subtitle
                        font.pixelSize: 12
                        color: Theme.textSecondary
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }
                }

                RowLayout {
                    id: headerActionRow
                    spacing: 8
                    Layout.fillWidth: false
                    Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
                }
            }

            ColumnLayout {
                id: cardBody
                Layout.fillWidth: true
                spacing: 0
            }
        }
    }

    // 设置行：左侧标题 + 说明，右侧控件；默认带底部分隔线
    component SettingsRow: Item {
        id: row
        property string title: ""
        property string description: ""
        property bool last: false
        default property alias controls: controlRow.data

        Layout.fillWidth: true
        implicitHeight: Math.max(52, rowLayout.implicitHeight + 24)

        RowLayout {
            id: rowLayout
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            anchors.leftMargin: 20
            anchors.rightMargin: 16
            spacing: 16

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2
                Label {
                    text: row.title
                    font.pixelSize: 13
                    color: row.enabled ? Theme.textPrimary : Theme.textMuted
                }
                Label {
                    visible: row.description !== ""
                    text: row.description
                    font.pixelSize: 12
                    color: Theme.textSecondary
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }
            }

            // 嵌套 Layout 的 fillWidth 默认为 true，须显式关闭，否则控件会浮在中间无法右对齐
            RowLayout {
                id: controlRow
                spacing: 10
                Layout.fillWidth: false
                Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
            }
        }

        Rectangle {
            visible: !row.last
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.leftMargin: 20
            height: 1
            color: Theme.divider
        }
    }

    // 页面头部：大标题 + 说明，右侧可放操作按钮（actions）
    component PageHeader: ColumnLayout {
        id: pageHeader
        property string title: ""
        property string description: ""
        property alias actions: pageActionRow.data
        Layout.fillWidth: true
        Layout.bottomMargin: 4
        spacing: 4
        RowLayout {
            Layout.fillWidth: true
            spacing: 12
            Label {
                Layout.fillWidth: true
                text: pageHeader.title
                font.pixelSize: 22
                font.bold: true
                color: Theme.textPrimary
            }
            RowLayout {
                id: pageActionRow
                spacing: 8
                Layout.fillWidth: false
                Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
            }
        }
        Label {
            visible: pageHeader.description !== ""
            text: pageHeader.description
            font.pixelSize: 13
            color: Theme.textSecondary
        }
    }

    // 统一样式的开关（胶囊 + 白色滑块）
    component StyledSwitch: Switch {
        id: sw
        property color onColor: Theme.accent
        leftPadding: 0
        rightPadding: 0
        implicitWidth: 44
        implicitHeight: 26

        indicator: Rectangle {
            width: 44
            height: 26
            radius: 13
            anchors.verticalCenter: parent.verticalCenter
            color: sw.checked ? sw.onColor : Theme.border
            opacity: sw.enabled ? 1 : 0.5

            Rectangle {
                x: sw.checked ? parent.width - width - 3 : 3
                anchors.verticalCenter: parent.verticalCenter
                width: 20
                height: 20
                radius: 10
                color: "white"
                Behavior on x { NumberAnimation { duration: 150; easing.type: Easing.InOutQuad } }
            }
            Behavior on color { ColorAnimation { duration: 150 } }
        }
    }

    // 标准下拉框尺寸
    component SettingsCombo: ComboBox {
        Layout.preferredWidth: 260
        implicitHeight: 36
        font.pixelSize: 13
    }

    // 标准输入框样式
    // 不用 placeholderText：Material 风格会把占位文字上浮到输入框上方，与外部标签重影；
    // 改用 hint 自绘，仅在字段为空时显示在框内
    component SettingsField: TextField {
        id: field
        property string hint: ""
        placeholderText: ""
        implicitHeight: 36
        font.pixelSize: 13
        color: Theme.textPrimary
        leftPadding: 12
        rightPadding: 12
        background: Rectangle {
            radius: 8
            color: field.readOnly ? Theme.cardHover : Theme.inputBg
            border.width: 1
            border.color: field.activeFocus ? Theme.accent : Theme.border
            Behavior on border.color { ColorAnimation { duration: 120 } }

            Label {
                visible: field.length === 0 && field.preeditText === ""
                anchors.fill: parent
                anchors.leftMargin: field.leftPadding
                anchors.rightMargin: field.rightPadding
                text: field.hint
                font: field.font
                color: Theme.textMuted
                elide: Text.ElideRight
                horizontalAlignment: field.horizontalAlignment
                verticalAlignment: Text.AlignVCenter
            }
        }
    }

    // 主按钮
    component PrimaryButton: Button {
        property color bgColor: Theme.accent
        implicitHeight: 36
        font.pixelSize: 13
        font.weight: Font.DemiBold
        Material.background: bgColor
        Material.foreground: "white"
        Material.elevation: 0
        Material.roundedScale: Material.SmallScale
    }

    // 端口行：开关启用 + 端口输入（开关关闭时端口写 0）
    component PortRow: SettingsRow {
        id: portRow
        property int defaultPort: 0
        property int port: 0
        signal commit(int value)

        onPortChanged: {
            if (!portField.activeFocus) {
                portField.text = port > 0 ? String(port) : String(defaultPort)
            }
        }

        SettingsField {
            id: portField
            visible: portSwitch.checked
            Layout.preferredWidth: 100
            horizontalAlignment: Text.AlignHCenter
            hint: String(portRow.defaultPort)
            validator: IntValidator { bottom: 1024; top: 65535 }
            Component.onCompleted: text = portRow.port > 0 ? String(portRow.port) : String(portRow.defaultPort)
            onAccepted: {
                var p = parseInt(text)
                if (p >= 1024 && p <= 65535) portRow.commit(p)
            }
        }
        StyledSwitch {
            id: portSwitch
            checked: portRow.port > 0
            onToggled: portRow.commit(checked ? portRow.defaultPort : 0)
        }
    }

    // 分段选择器（DTMF 发送方式）
    component SegmentedControl: Rectangle {
        id: seg
        property var options: []
        property string value: ""
        signal selected(string option)

        implicitWidth: segRow.implicitWidth + 8
        implicitHeight: 34
        radius: 9
        color: Theme.cardHover
        border.width: 1
        border.color: Theme.divider

        Row {
            id: segRow
            anchors.centerIn: parent
            spacing: 4
            Repeater {
                model: seg.options
                Rectangle {
                    readonly property bool active: seg.value === modelData.value
                    width: segLabel.implicitWidth + 28
                    height: 26
                    radius: 6
                    color: active ? Theme.card : (segArea.containsMouse ? "#08000000" : "transparent")
                    border.width: active ? 1 : 0
                    border.color: Theme.divider
                    Behavior on color { ColorAnimation { duration: 100 } }

                    Label {
                        id: segLabel
                        anchors.centerIn: parent
                        text: modelData.label
                        font.pixelSize: 13
                        font.weight: parent.active ? Font.DemiBold : Font.Normal
                        color: parent.active ? Theme.accent : Theme.textSecondary
                    }
                    MouseArea {
                        id: segArea
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: seg.selected(modelData.value)
                    }
                }
            }
        }
    }

    // 状态胶囊（账号注册状态）
    component StatusPill: Rectangle {
        property string text: ""
        property color tint: Theme.textSecondary
        implicitWidth: pillLabel.implicitWidth + 18
        implicitHeight: 22
        radius: 11
        color: Qt.rgba(tint.r, tint.g, tint.b, 0.12)
        Label {
            id: pillLabel
            anchors.centerIn: parent
            text: parent.text
            font.pixelSize: 11
            font.weight: Font.DemiBold
            color: parent.tint
        }
    }

    // ═══════════════════════════════════════════════════════════════
    // 布局：左侧分区导航 | 右侧内容
    // ═══════════════════════════════════════════════════════════════
    RowLayout {
        anchors.fill: parent
        spacing: 0

        // ── 左侧分区导航 ──────────────────────────────────────────
        Rectangle {
            Layout.preferredWidth: 216
            Layout.fillHeight: true
            color: Theme.contentBg

            Rectangle {
                anchors.right: parent.right
                width: 1
                height: parent.height
                color: Theme.divider
            }

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 16
                spacing: 4

                Label {
                    text: "Settings"
                    font.pixelSize: 20
                    font.bold: true
                    color: Theme.textPrimary
                    Layout.leftMargin: 8
                    Layout.bottomMargin: 12
                }

                Repeater {
                    model: settingsView.sections

                    Rectangle {
                        id: navItem
                        readonly property bool selected: settingsView.currentSection === index
                        Layout.fillWidth: true
                        implicitHeight: 40
                        radius: 10
                        color: selected ? Theme.accentSoft
                                        : (navArea.containsMouse ? Theme.cardHover : "transparent")
                        Behavior on color { ColorAnimation { duration: 100 } }

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 10
                            spacing: 10

                            Image {
                                width: 18
                                height: 18
                                sourceSize: Qt.size(18, 18)
                                source: "qrc:/icons/sec_" + modelData.icon
                                        + (navItem.selected ? "_active.svg" : "_gray.svg")
                            }
                            Label {
                                text: modelData.label
                                font.pixelSize: 13
                                font.weight: navItem.selected ? Font.DemiBold : Font.Normal
                                color: navItem.selected ? Theme.accent : Theme.textPrimary
                                Layout.fillWidth: true
                            }
                        }

                        MouseArea {
                            id: navArea
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: settingsView.currentSection = index
                        }
                    }
                }

                Item { Layout.fillHeight: true }

                // 保存按钮：固定在导航底部，所有分区可见
                PrimaryButton {
                    Layout.fillWidth: true
                    implicitHeight: 40
                    text: "Save Settings"
                    icon.source: "qrc:/icons/check.svg"
                    icon.width: 16
                    icon.height: 16
                    onClicked: appConfig.save()
                }
            }
        }

        // ── 右侧内容区（StackLayout 切换分区）─────────────────────
        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: settingsView.currentSection

            // ════════════════════════════════════════════════════════
            // 0: Accounts
            // ════════════════════════════════════════════════════════
            Flickable {
                contentHeight: accountsPage.implicitHeight + 64
                clip: true
                ScrollBar.vertical: ScrollBar {}

                ColumnLayout {
                    id: accountsPage
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 32
                    spacing: 20

                    PageHeader {
                        title: "Accounts"

                        actions: [
                            // 圆形 + 按钮（与联系人页一致）；表单打开时旋转成 × 用于关闭
                            AbstractButton {
                                id: addAccountButton
                                readonly property bool closing: addForm.visible && editingAccountId === ""
                                implicitWidth: 34
                                implicitHeight: 34
                                hoverEnabled: true
                                enabled: addForm.visible || accountManager.count < accountManager.maxAccounts
                                HoverHandler { cursorShape: addAccountButton.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor }

                                background: Rectangle {
                                    radius: width / 2
                                    color: addAccountButton.pressed ? Theme.accentPressed : Theme.accent
                                    opacity: addAccountButton.enabled ? 1 : 0.4
                                    scale: addAccountButton.pressed ? 0.94 : 1
                                    Behavior on scale { NumberAnimation { duration: 90 } }
                                }
                                contentItem: Item {
                                    Image {
                                        anchors.centerIn: parent
                                        width: 16
                                        height: 16
                                        sourceSize: Qt.size(16, 16)
                                        source: "qrc:/icons/add_white.svg"
                                        rotation: addAccountButton.closing ? 45 : 0
                                        Behavior on rotation { NumberAnimation { duration: 150; easing.type: Easing.OutCubic } }
                                    }
                                }

                                onClicked: {
                                    if (addForm.visible && editingAccountId === "") {
                                        addForm.visible = false
                                    } else {
                                        editingAccountId = ""
                                        newServer.text = ""
                                        newUsername.text = ""
                                        newPassword.text = ""
                                        newDisplayName.text = ""
                                        newTransport.currentIndex = 1
                                        newRegPeriod.text = "300"
                                        addForm.visible = true
                                    }
                                }
                            }
                        ]
                    }

                    SettingsCard {
                        // 空状态
                        Item {
                            visible: accountManager.count === 0
                            Layout.fillWidth: true
                            implicitHeight: 96
                            ColumnLayout {
                                anchors.centerIn: parent
                                spacing: 8
                                Image {
                                    source: "qrc:/icons/sec_accounts_gray.svg"
                                    width: 32; height: 32
                                    sourceSize: Qt.size(32, 32)
                                    opacity: 0.5
                                    Layout.alignment: Qt.AlignHCenter
                                }
                                Label {
                                    text: "No accounts yet. Click “Add Account” to get started."
                                    font.pixelSize: 13
                                    color: Theme.textMuted
                                    Layout.alignment: Qt.AlignHCenter
                                }
                            }
                        }

                        // 账号列表
                        Repeater {
                            model: accountManager

                            Item {
                                id: accountRow
                                Layout.fillWidth: true
                                implicitHeight: 72

                                readonly property bool isLast: index === accountManager.count - 1
                                readonly property string statusText: {
                                    if (regState === regStateRegistered) return "Registered"
                                    if (regState === regStateRegistering) return "Registering…"
                                    if (regState === regStateFailed) return "Failed"
                                    return "Offline"
                                }
                                readonly property color statusColor: {
                                    if (regState === regStateRegistered) return Theme.success
                                    if (regState === regStateRegistering) return Theme.warning
                                    if (regState === regStateFailed) return Theme.danger
                                    return Theme.textSecondary
                                }

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 20
                                    anchors.rightMargin: 12
                                    spacing: 14

                                    // 头像首字母 + 状态点
                                    Item {
                                        Layout.preferredWidth: 42
                                        Layout.preferredHeight: 42
                                        Rectangle {
                                            anchors.fill: parent
                                            radius: 21
                                            color: Theme.accentSoft
                                            Label {
                                                anchors.centerIn: parent
                                                text: (displayName !== "" ? displayName : username).charAt(0).toUpperCase()
                                                font.pixelSize: 16
                                                font.bold: true
                                                color: Theme.accent
                                            }
                                        }
                                        Rectangle {
                                            anchors.right: parent.right
                                            anchors.bottom: parent.bottom
                                            width: 14
                                            height: 14
                                            radius: 7
                                            color: accountRow.statusColor
                                            border.width: 2
                                            border.color: Theme.card
                                            // Windows 上 color 绑定变化不触发立即重绘，用 Behavior 强制刷新
                                            Behavior on color { ColorAnimation { duration: 0 } }
                                        }
                                    }

                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: 3
                                        RowLayout {
                                            spacing: 8
                                            Label {
                                                text: displayName !== "" ? displayName : username
                                                font.pixelSize: 14
                                                font.weight: Font.DemiBold
                                                color: Theme.textPrimary
                                                elide: Text.ElideRight
                                                Layout.maximumWidth: 220
                                            }
                                            StatusPill {
                                                text: accountRow.statusText
                                                tint: accountRow.statusColor
                                            }
                                        }
                                        Label {
                                            // 与顶部状态栏保持同一格式：sip:user@server(tcp)
                                            text: "sip:" + username + "@" + server + "(" + transport.toLowerCase() + ")"
                                            font.pixelSize: 12
                                            color: Theme.textSecondary
                                            elide: Text.ElideMiddle
                                            Layout.fillWidth: true
                                        }
                                    }

                                    // 注册开关
                                    StyledSwitch {
                                        onColor: Theme.success
                                        // 只读映射 regState：checkable=false 使点击不自动翻转 checked，
                                        // 避免破坏与 regState 的绑定（否则 Failed 态点击后开关与真实状态脱节、
                                        // 且 onClicked 读到的 checked 时序不确定导致注册/注销动作错乱或无响应）。
                                        // 点击时按当前真实状态显式发起动作，状态变化再经绑定回显到开关。
                                        checkable: false
                                        checked: regState === regStateRegistered
                                                 || regState === regStateRegistering
                                        onClicked: {
                                            if (checked) {
                                                // 已注册/注册中 → 注销
                                                accountManager.unregisterAccount(accountId)
                                            } else {
                                                // 未注册/失败 → 重新注册
                                                accountManager.reRegister(accountId)
                                            }
                                        }
                                    }

                                    // 编辑
                                    ToolButton {
                                        icon.source: "qrc:/icons/edit.svg"
                                        icon.color: Theme.textSecondary
                                        icon.width: 18
                                        icon.height: 18
                                        flat: true
                                        onClicked: {
                                            editingAccountId = accountId
                                            newServer.text = server
                                            newUsername.text = username
                                            newPassword.text = password
                                            newDisplayName.text = displayName
                                            newTransport.currentIndex = newTransport.find(transport)
                                            newRegPeriod.text = regPeriod
                                            addForm.visible = true
                                        }
                                    }

                                    // 删除
                                    ToolButton {
                                        icon.source: "qrc:/icons/delete.svg"
                                        icon.color: Theme.danger
                                        icon.width: 18
                                        icon.height: 18
                                        flat: true
                                        onClicked: accountManager.removeAccount(accountId)
                                    }
                                }

                                Rectangle {
                                    visible: !accountRow.isLast
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.bottom: parent.bottom
                                    anchors.leftMargin: 76
                                    height: 1
                                    color: Theme.divider
                                }
                            }
                        }

                        Item { Layout.preferredHeight: 8; visible: accountManager.count > 0 }
                    }

                    // 新增 / 编辑账号表单
                    SettingsCard {
                        id: addForm
                        visible: false
                        title: editingAccountId !== "" ? "Edit Account" : "New Account"
                        subtitle: editingAccountId !== "" ? "Changes take effect after re-registration."
                                                          : "The account registers automatically once added."

                        GridLayout {
                            Layout.fillWidth: true
                            Layout.leftMargin: 20
                            Layout.rightMargin: 20
                            Layout.topMargin: 8
                            columns: 2
                            columnSpacing: 16
                            rowSpacing: 14

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 6
                                Label { text: "Registration address"; font.pixelSize: 12; color: Theme.textSecondary }
                                SettingsField {
                                    id: newServer
                                    Layout.fillWidth: true
                                    hint: "sip.example.com:5060"
                                    maximumLength: 32
                                }
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 6
                                Label { text: "Transport"; font.pixelSize: 12; color: Theme.textSecondary }
                                ComboBox {
                                    id: newTransport
                                    Layout.fillWidth: true
                                    implicitHeight: 36
                                    font.pixelSize: 13
                                    model: ["TCP", "UDP", "TLS"]
                                    currentIndex: 0
                                }
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 6
                                Label { text: "Username"; font.pixelSize: 12; color: Theme.textSecondary }
                                SettingsField {
                                    id: newUsername
                                    Layout.fillWidth: true
                                    hint: "username"
                                    maximumLength: 18
                                }
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 6
                                Label { text: "Password"; font.pixelSize: 12; color: Theme.textSecondary }
                                SettingsField {
                                    id: newPassword
                                    Layout.fillWidth: true
                                    hint: "password"
                                    echoMode: TextInput.Password
                                }
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 6
                                Label { text: "Display name (optional)"; font.pixelSize: 12; color: Theme.textSecondary }
                                SettingsField {
                                    id: newDisplayName
                                    Layout.fillWidth: true
                                    hint: "display name"
                                    maximumLength: 18
                                }
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 6
                                Label { text: "Expires"; font.pixelSize: 12; color: Theme.textSecondary }
                                SettingsField {
                                    id: newRegPeriod
                                    Layout.fillWidth: true
                                    hint: "300"
                                    text: "300"
                                    inputMethodHints: Qt.ImhDigitsOnly
                                    validator: IntValidator { bottom: 1; top: 86400 }
                                }
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            Layout.margins: 20
                            Layout.topMargin: 16
                            spacing: 10

                            Item { Layout.fillWidth: true }

                            Button {
                                text: "Cancel"
                                flat: true
                                font.pixelSize: 13
                                Material.foreground: Theme.textSecondary
                                onClicked: addForm.visible = false
                            }
                            PrimaryButton {
                                // 单个 & 会被 Button 当作快捷键前缀吞掉，需写成 && 才显示字面的 &
                                text: editingAccountId !== "" ? "Save Changes" : "Add && Register"
                                bgColor: Theme.success
                                enabled: newServer.text !== "" && newUsername.text !== ""
                                         && newPassword.text !== ""
                                         && (parseInt(newRegPeriod.text) || 0) > 0
                                         && (editingAccountId !== "" || accountManager.count < accountManager.maxAccounts)
                                onClicked: {
                                    if (editingAccountId !== "") {
                                        accountManager.editAccount(editingAccountId,
                                                                 newServer.text, newUsername.text,
                                                                 newPassword.text,
                                                                 newTransport.currentText,
                                                                 newDisplayName.text,
                                                                 parseInt(newRegPeriod.text) || 300)
                                        editingAccountId = ""
                                    } else {
                                        accountManager.addAccount(newServer.text, newUsername.text,
                                                                  newPassword.text,
                                                                  newTransport.currentText,
                                                                  newDisplayName.text,
                                                                  parseInt(newRegPeriod.text) || 300)
                                    }
                                    newServer.text = ""
                                    newUsername.text = ""
                                    newPassword.text = ""
                                    newDisplayName.text = ""
                                    newTransport.currentIndex = 1
                                    newRegPeriod.text = "300"
                                    addForm.visible = false
                                }
                            }
                        }
                    }
                }
            }

            // ════════════════════════════════════════════════════════
            // 1: Audio
            // ════════════════════════════════════════════════════════
            Flickable {
                contentHeight: audioPage.implicitHeight + 64
                clip: true
                ScrollBar.vertical: ScrollBar {}

                ColumnLayout {
                    id: audioPage
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 32
                    spacing: 20

                    PageHeader {
                        title: "Audio"
                        description: "Choose playback and capture devices, and set your ring tone."
                    }

                    SettingsCard {
                        title: "Output"

                        SettingsRow {
                            title: "Playback device"
                            SettingsCombo {
                                model: audioDeviceManager.playbackDevices
                                currentIndex: audioDeviceManager.playbackDeviceComboIndex
                                onActivated: audioDeviceManager.setPlaybackDevice(index)
                            }
                        }
                        SettingsRow {
                            title: "Playback gain"
                            last: true
                            Slider {
                                Layout.preferredWidth: 260
                                from: 0; to: 100; value: 80
                            }
                        }
                    }

                    SettingsCard {
                        title: "Input"

                        SettingsRow {
                            title: "Capture device"
                            SettingsCombo {
                                model: audioDeviceManager.captureDevices
                                currentIndex: audioDeviceManager.captureDeviceComboIndex
                                onActivated: audioDeviceManager.setCaptureDevice(index)
                            }
                        }
                        SettingsRow {
                            title: "Capture gain"
                            Slider {
                                Layout.preferredWidth: 260
                                from: 0; to: 100; value: 80
                            }
                        }
                        SettingsRow {
                            title: "Input level"
                            description: "Speak to test your microphone"
                            // 分段式电平表
                            Row {
                                spacing: 3
                                Repeater {
                                    model: 20
                                    Rectangle {
                                        readonly property bool lit: audioDeviceManager.captureLevel >= (index + 1) * 5
                                        width: 10
                                        height: 16
                                        radius: 2
                                        color: !lit ? Theme.divider
                                             : index >= 16 ? Theme.danger
                                             : index >= 10 ? Theme.warning
                                             : Theme.success
                                        Behavior on color { ColorAnimation { duration: 80 } }
                                    }
                                }
                            }
                        }
                        SettingsRow {
                            title: "Echo cancellation"
                            description: "Reduce echo from the far end"
                            last: true
                            Button {
                                text: "Calibrate"
                                flat: true
                                font.pixelSize: 13
                                Material.foreground: Theme.accent
                                onClicked: console.log("Start echo calibration")
                            }
                            StyledSwitch {
                                checked: audioDeviceManager.echoCancellation
                                onToggled: audioDeviceManager.setEchoCancellation(checked)
                            }
                        }
                    }

                    SettingsCard {
                        title: "Ringing"

                        SettingsRow {
                            title: "Ringer device"
                            SettingsCombo {
                                model: audioDeviceManager.playbackDevices
                                currentIndex: audioDeviceManager.ringerDeviceComboIndex
                                onActivated: audioDeviceManager.setRingerDevice(index)
                            }
                        }
                        SettingsRow {
                            title: "Ring tone"
                            last: true

                            SettingsField {
                                Layout.preferredWidth: 220
                                readOnly: true
                                text: appConfig.ringToneFile
                                font.pixelSize: 12
                            }
                            ToolButton {
                                implicitWidth: 36
                                implicitHeight: 36
                                flat: true
                                icon.source: "qrc:/icons/folder.svg"
                                icon.color: Theme.textSecondary
                                icon.width: 18
                                icon.height: 18
                                onClicked: ringToneFileDialog.open()
                            }
                            // 试听按钮
                            Rectangle {
                                id: ringTonePlayBtn
                                property bool isPlaying: false
                                implicitWidth: 36
                                implicitHeight: 36
                                radius: 18
                                color: isPlaying ? Theme.accentPressed : Theme.accent

                                Image {
                                    anchors.centerIn: parent
                                    width: 14
                                    height: 14
                                    sourceSize: Qt.size(14, 14)
                                    source: ringTonePlayBtn.isPlaying ? "qrc:/icons/pause.svg"
                                                                      : "qrc:/icons/play.svg"
                                }
                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: {
                                        if (ringTonePlayBtn.isPlaying) {
                                            audioDeviceManager.stopRingTonePreview()
                                            ringTonePlayBtn.isPlaying = false
                                        } else {
                                            var source = resolveRingToneSource(appConfig.ringToneFile)
                                            if (audioDeviceManager.previewRingTone(source)) {
                                                ringTonePlayBtn.isPlaying = true
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }

                    FileDialog {
                        id: ringToneFileDialog
                        title: "Select Ring Tone"
                        nameFilters: ["Audio files (*.wav *.mp3 *.ogg *.flac *.aac)", "All files (*)"]
                        onAccepted: {
                            var filePath = selectedFile.toString()
                            if (filePath.startsWith("file://")) {
                                filePath = filePath.substring(7)
                            }
                            appConfig.ringToneFile = filePath
                        }
                    }
                }
            }

            // ════════════════════════════════════════════════════════
            // 2: Video
            // ════════════════════════════════════════════════════════
            Flickable {
                contentHeight: videoPage.implicitHeight + 64
                clip: true
                ScrollBar.vertical: ScrollBar {}

                ColumnLayout {
                    id: videoPage
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 32
                    spacing: 20

                    PageHeader {
                        title: "Video"
                        description: "Camera used for video calls."
                    }

                    SettingsCard {
                        title: "Camera"
                        SettingsRow {
                            title: "Device"
                            last: true
                            SettingsCombo {
                                model: videoDeviceManager.cameraDevices
                                currentIndex: videoDeviceManager.currentCameraDevice
                                onActivated: videoDeviceManager.setCameraDevice(index)
                            }
                        }
                    }
                }
            }

            // ════════════════════════════════════════════════════════
            // 3: Network
            // ════════════════════════════════════════════════════════
            Flickable {
                contentHeight: networkPage.implicitHeight + 64
                clip: true
                ScrollBar.vertical: ScrollBar {}

                ColumnLayout {
                    id: networkPage
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 32
                    spacing: 20

                    PageHeader {
                        title: "Network"
                        description: "Signalling, media encryption, bandwidth, ports and codecs."
                    }

                    SettingsCard {
                        title: "DTMF"
                        SettingsRow {
                            title: "Send method"
                            description: "RFC 2833 sends tones in-band over RTP; SIP INFO uses signalling"
                            last: true
                            SegmentedControl {
                                options: [
                                    { label: "RFC 2833", value: "RFC2833" },
                                    { label: "SIP INFO", value: "SIP_INFO" }
                                ]
                                value: appConfig.dtmfMethod
                                onSelected: function(option) { appConfig.dtmfMethod = option }
                            }
                        }
                    }

                    SettingsCard {
                        title: "Media Encryption"
                        SettingsRow {
                            title: "Encryption"
                            SettingsCombo {
                                Layout.preferredWidth: 160
                                model: ["None", "SRTP", "ZRTP", "DTLS"]
                                currentIndex: model.indexOf(appConfig.mediaEncryption)
                                onCurrentTextChanged: appConfig.mediaEncryption = currentText
                            }
                        }
                        SettingsRow {
                            title: "Encryption is mandatory"
                            description: "Reject calls that cannot be encrypted"
                            StyledSwitch {
                                checked: appConfig.encryptionMandatory
                                onToggled: appConfig.encryptionMandatory = checked
                            }
                        }
                        SettingsRow {
                            title: "Allow IPv6"
                            last: true
                            StyledSwitch {
                                checked: appConfig.allowIPv6
                                onToggled: appConfig.allowIPv6 = checked
                            }
                        }
                    }

                    SettingsCard {
                        title: "Bandwidth"
                        subtitle: "0 = unlimited"
                        SettingsRow {
                            title: "Download limit"
                            Label { text: "Kbit/s"; font.pixelSize: 12; color: Theme.textMuted }
                            SpinBox {
                                implicitHeight: 36
                                from: 0; to: 10000; stepSize: 64
                                value: appConfig.downloadBandwidth
                                onValueModified: appConfig.downloadBandwidth = value
                                editable: true
                            }
                        }
                        SettingsRow {
                            title: "Upload limit"
                            Label { text: "Kbit/s"; font.pixelSize: 12; color: Theme.textMuted }
                            SpinBox {
                                implicitHeight: 36
                                from: 0; to: 10000; stepSize: 64
                                value: appConfig.uploadBandwidth
                                onValueModified: appConfig.uploadBandwidth = value
                                editable: true
                            }
                        }
                        SettingsRow {
                            title: "Adaptive rate control"
                            description: "Adjust bitrate automatically based on network quality"
                            last: true
                            StyledSwitch {
                                checked: appConfig.adaptiveRateControl
                                onToggled: appConfig.adaptiveRateControl = checked
                            }
                        }
                    }

                    SettingsCard {
                        title: "Presence"
                        SettingsRow {
                            title: "RLS URI"
                            last: true
                            SettingsField {
                                Layout.preferredWidth: 300
                                text: appConfig.presenceRlsUri
                                hint: "sips:rls@sip.example.com"
                                onTextChanged: appConfig.presenceRlsUri = text
                            }
                        }
                    }

                    SettingsCard {
                        title: "Ports"
                        subtitle: "Turn a port off to let the system pick one automatically"

                        PortRow {
                            title: "SIP / UDP"
                            defaultPort: 5060
                            port: appConfig.sipUdpPort
                            onCommit: function(value) { appConfig.sipUdpPort = value }
                        }
                        PortRow {
                            title: "SIP / TCP"
                            defaultPort: 5060
                            port: appConfig.sipTcpPort
                            onCommit: function(value) { appConfig.sipTcpPort = value }
                        }
                        PortRow {
                            title: "Audio RTP"
                            defaultPort: 7078
                            port: appConfig.audioRtpPort
                            onCommit: function(value) { appConfig.audioRtpPort = value }
                        }
                        PortRow {
                            title: "Video RTP"
                            defaultPort: 9078
                            port: appConfig.videoRtpPort
                            last: true
                            onCommit: function(value) { appConfig.videoRtpPort = value }
                        }
                    }

                    SettingsCard {
                        title: "Codecs"
                        SettingsRow {
                            title: "G.729"
                            description: "Audio · 8 kbps, low bandwidth"
                            StyledSwitch {
                                checked: appConfig.enableG729
                                onToggled: appConfig.enableG729 = checked
                            }
                        }
                        SettingsRow {
                            title: "H.264"
                            description: "Video"
                            last: true
                            StyledSwitch {
                                checked: appConfig.enableH264
                                onToggled: appConfig.enableH264 = checked
                            }
                        }
                    }
                }
            }

            // ════════════════════════════════════════════════════════
            // 4: General
            // ════════════════════════════════════════════════════════
            Flickable {
                contentHeight: generalPage.implicitHeight + 64
                clip: true
                ScrollBar.vertical: ScrollBar {}

                ColumnLayout {
                    id: generalPage
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 32
                    spacing: 20

                    PageHeader {
                        title: "General"
                        description: "Call handling preferences."

                        // 版本号取自 main.cpp 中 app.setApplicationVersion()
                        actions: [
                            Rectangle {
                                implicitWidth: versionLabel.implicitWidth + 20
                                implicitHeight: 26
                                radius: 13
                                color: Theme.cardHover
                                border.width: 1
                                border.color: Theme.divider

                                Label {
                                    id: versionLabel
                                    anchors.centerIn: parent
                                    text: "Version " + Qt.application.version
                                    font.pixelSize: 12
                                    color: Theme.textSecondary
                                }
                            }
                        ]
                    }

                    SettingsCard {
                        title: "Auto Answer"
                        SettingsRow {
                            title: "Answer incoming calls automatically"
                            StyledSwitch {
                                checked: appConfig.autoAnswerEnabled
                                onToggled: appConfig.autoAnswerEnabled = checked
                            }
                        }
                        SettingsRow {
                            title: "Delay"
                            description: "Seconds to ring before answering"
                            enabled: appConfig.autoAnswerEnabled
                            last: true
                            SpinBox {
                                implicitHeight: 36
                                from: 1; to: 30
                                value: appConfig.autoAnswerDelay
                                onValueModified: appConfig.autoAnswerDelay = value
                            }
                        }
                    }

                    SettingsCard {
                        title: "Call Recording"
                        subtitle: "Keep days: 0 = unlimited"
                        SettingsRow {
                            title: "Record calls"
                            StyledSwitch {
                                checked: appConfig.recordingEnabled
                                onToggled: appConfig.recordingEnabled = checked
                            }
                        }
                        SettingsRow {
                            title: "Stereo recording"
                            description: "Left channel: you, right channel: remote party. Off mixes both into one mono track."
                            enabled: appConfig.recordingEnabled
                            StyledSwitch {
                                checked: appConfig.recordingStereo
                                onToggled: appConfig.recordingStereo = checked
                            }
                        }
                        SettingsRow {
                            title: "Keep recordings for"
                            description: "Days"
                            enabled: appConfig.recordingEnabled
                            last: true
                            SpinBox {
                                implicitHeight: 36
                                from: 0; to: 3650
                                value: appConfig.recordingKeepDays
                                onValueModified: appConfig.recordingKeepDays = value
                            }
                        }
                    }
                }
            }

            // ════════════════════════════════════════════════════════
            // 5: License
            // ════════════════════════════════════════════════════════
            Flickable {
                contentHeight: licensePage.implicitHeight + 64
                clip: true
                ScrollBar.vertical: ScrollBar {}

                ColumnLayout {
                    id: licensePage
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 32
                    spacing: 20

                    PageHeader {
                        title: "License"
                        description: "Authorization and activation."

                        actions: [
                            // 授权状态指示
                            Rectangle {
                                implicitWidth: licenseStatusLabel.implicitWidth + 20
                                implicitHeight: 26
                                radius: 13
                                color: licenseManager.licensed
                                       ? (licenseManager.expired ? Theme.warning + "22" : Theme.success + "22")
                                       : Theme.danger + "22"
                                border.width: 1
                                border.color: licenseManager.licensed
                                              ? (licenseManager.expired ? Theme.warning : Theme.success)
                                              : Theme.danger

                                Label {
                                    id: licenseStatusLabel
                                    anchors.centerIn: parent
                                    text: licenseManager.statusText
                                    font.pixelSize: 12
                                    font.weight: Font.DemiBold
                                    color: licenseManager.licensed
                                           ? (licenseManager.expired ? Theme.warning : Theme.success)
                                           : Theme.danger
                                }
                            }
                        ]
                    }

                    // 机器码卡片（明文 + 可扫描二维码，不设复制按钮）
                    SettingsCard {
                        title: "Machine ID"
                        subtitle: "Provide this ID to your administrator to obtain an activation code, or scan the QR code."

                        ColumnLayout {
                            Layout.fillWidth: true
                            Layout.leftMargin: 20
                            Layout.rightMargin: 20
                            Layout.topMargin: 4
                            Layout.bottomMargin: 20
                            spacing: 16

                            // 明文机器码：可点选后手动复制（Cmd/Ctrl+C），不再提供 Copy 按钮
                            Rectangle {
                                Layout.fillWidth: true
                                Layout.preferredHeight: 42
                                radius: 6
                                color: Theme.cardHover
                                border.color: Theme.divider
                                border.width: 1

                                TextInput {
                                    anchors.fill: parent
                                    anchors.leftMargin: 12
                                    anchors.rightMargin: 12
                                    verticalAlignment: TextInput.AlignVCenter
                                    horizontalAlignment: TextInput.AlignHCenter
                                    text: licenseManager.machineId
                                    readOnly: true
                                    selectByMouse: true
                                    font.family: "monospace"
                                    font.pixelSize: 15
                                    font.letterSpacing: 1
                                    color: Theme.textPrimary
                                }
                            }

                            // 机器码二维码（白底，供扫码导出）
                            Rectangle {
                                Layout.alignment: Qt.AlignHCenter
                                Layout.preferredWidth: 168
                                Layout.preferredHeight: 168
                                radius: 8
                                color: "white"
                                border.color: Theme.divider
                                border.width: 1

                                Canvas {
                                    id: machineIdQr
                                    anchors.fill: parent
                                    anchors.margins: 12
                                    property var rows: licenseManager.machineIdQrMatrix()
                                    property int count: rows ? rows.length : 0
                                    onCountChanged: requestPaint()
                                    onWidthChanged: requestPaint()
                                    onHeightChanged: requestPaint()
                                    Component.onCompleted: requestPaint()
                                    onPaint: {
                                        var ctx = getContext("2d");
                                        ctx.clearRect(0, 0, width, height);
                                        ctx.fillStyle = "#ffffff";
                                        ctx.fillRect(0, 0, width, height);
                                        if (count === 0) return;
                                        var n = count;
                                        var cell = Math.floor(Math.min(width, height) / n);
                                        if (cell < 1) cell = 1;
                                        var grid = cell * n;
                                        var ox = Math.floor((width - grid) / 2);
                                        var oy = Math.floor((height - grid) / 2);
                                        ctx.fillStyle = "#000000";
                                        for (var y = 0; y < n; y++) {
                                            var row = rows[y];
                                            for (var x = 0; x < n; x++) {
                                                if (row.charAt(x) === "1")
                                                    ctx.fillRect(ox + x * cell, oy + y * cell, cell, cell);
                                            }
                                        }
                                    }
                                }
                            }

                            Label {
                                Layout.alignment: Qt.AlignHCenter
                                visible: machineIdQr.count > 0
                                text: "Scan to read the Machine ID"
                                font.pixelSize: 11
                                color: Theme.textSecondary
                            }
                        }
                    }

                    // 授权管理卡片
                    SettingsCard {
                        visible: licenseManager.licensed
                        title: "License Information"

                        SettingsRow {
                            title: "License tier"
                            description: licenseManager.tier === "pro" ? "Professional edition with all features" : "Basic edition with core features"
                            last: !licenseManager.expired

                            Label {
                                text: licenseManager.tier === "pro" ? "Pro" : "Basic"
                                font.pixelSize: 13
                                font.weight: Font.DemiBold
                                color: licenseManager.tier === "pro" ? Theme.accent : Theme.textSecondary
                            }
                        }

                        SettingsRow {
                            visible: !licenseManager.expired
                            title: "Expiration date"
                            description: "License validity period"
                            last: true

                            Label {
                                text: licenseManager.expireDate
                                font.pixelSize: 13
                                font.family: "monospace"
                                color: licenseManager.expired ? Theme.danger : Theme.textPrimary
                            }
                        }
                    }

                    // 过期警告
                    SettingsCard {
                        visible: licenseManager.expired
                        title: "License Expired"
                        subtitle: "Your license has expired. The software is now running in degraded mode with limited features."

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.margins: 20
                            height: 60
                            radius: 8
                            color: Theme.warning + "11"
                            border.width: 1
                            border.color: Theme.warning

                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 12
                                spacing: 4

                                Label {
                                    text: "⚠ License Expired"
                                    font.pixelSize: 13
                                    font.weight: Font.DemiBold
                                    color: Theme.warning
                                }

                                Label {
                                    text: "Basic calling features are still available. To restore full functionality, please renew your license."
                                    font.pixelSize: 12
                                    color: Theme.textSecondary
                                    wrapMode: Label.Wrap
                                    Layout.fillWidth: true
                                }
                            }
                        }
                    }

                    // 操作按钮
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12

                        Item { Layout.fillWidth: true }

                        Button {
                            visible: licenseManager.licensed
                            text: "Deactivate"
                            flat: true
                            Material.foreground: Theme.danger
                            onClicked: deactivateConfirmDialog.open()
                        }

                        PrimaryButton {
                            text: licenseManager.licensed ? "Update License" : "Activate"
                            icon.source: "qrc:/icons/check.svg"
                            icon.width: 16
                            icon.height: 16
                            onClicked: licenseDialog.open()
                        }
                    }

                    // 未授权提示
                    Item {
                        visible: !licenseManager.licensed
                        Layout.fillWidth: true
                        Layout.preferredHeight: 200

                        ColumnLayout {
                            anchors.centerIn: parent
                            spacing: 12

                            Label {
                                text: "Not Licensed"
                                font.pixelSize: 18
                                font.weight: Font.DemiBold
                                color: Theme.textMuted
                                Layout.alignment: Qt.AlignHCenter
                            }

                            Label {
                                text: "Copy the Machine ID above and provide it to your administrator to receive an activation code."
                                font.pixelSize: 13
                                color: Theme.textSecondary
                                wrapMode: Label.Wrap
                                horizontalAlignment: Label.AlignHCenter
                                Layout.fillWidth: true
                                Layout.maximumWidth: 400
                            }

                            PrimaryButton {
                                text: "Enter Activation Code"
                                Layout.alignment: Qt.AlignHCenter
                                onClicked: licenseDialog.open()
                            }
                        }
                    }
                }
            }
        }
    }

    // 激活对话框
    LicenseDialog {
        id: licenseDialog
        parent: settingsView
        onActivated: {
            licenseDialog.close()
        }
    }

    // 反激活确认对话框
    Dialog {
        id: deactivateConfirmDialog
        title: "Confirm Deactivation"
        modal: true
        standardButtons: Dialog.Yes | Dialog.No
        width: 400
        padding: 20
        x: (parent.width - width) / 2
        y: (parent.height - height) / 2

        ColumnLayout {
            anchors.fill: parent
            spacing: 12

            Label {
                text: "Are you sure you want to deactivate the license?"
                font.pixelSize: 14
                wrapMode: Label.Wrap
                Layout.fillWidth: true
            }

            Label {
                text: "The software will revert to basic mode with limited features."
                font.pixelSize: 12
                color: Theme.textSecondary
                wrapMode: Label.Wrap
                Layout.fillWidth: true
            }
        }

        onAccepted: {
            licenseManager.deactivate()
        }
    }

    Component.onCompleted: {
        audioDeviceManager.startLevelMonitor()
    }

    Component.onDestruction: {
        audioDeviceManager.stopLevelMonitor()
        audioDeviceManager.stopMicTest()
    }

    // 麦克风测试：仅在 Audio 分区可见时采集麦克风，离开即释放
    readonly property bool micTestActive: visible && currentSection === 1
    onMicTestActiveChanged: micTestActive ? audioDeviceManager.startMicTest()
                                          : audioDeviceManager.stopMicTest()
}
