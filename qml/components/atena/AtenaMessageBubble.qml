import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../"

Item {
    id: root

    property int messageIndex: 0
    property string messageId: ""
    property string role: "assistant"
    property string content: ""
    property string thinking: ""
    property real thinkingDurationMs: 0
    property bool isThinkingActive: false
    property bool hasThinking: false
    property bool isStreaming: false
    property var attachments: []
    property var parsedBlocks: []
    property bool isRtl: false
    property string modelName: ""
    property string errorMessage: ""
    property bool isLastAssistant: false
    property bool appGenerating: false

    property bool editing: false
    property bool copiedMessage: false

    signal copyRequested(string text)
    signal regenerateRequested()
    signal editSubmitted(int index, string newText)

    readonly property bool isUser: role === "user"

    implicitHeight: outerColumn.implicitHeight + 10

    Timer {
        id: msgCopiedTimer
        interval: 1700
        onTriggered: root.copiedMessage = false
    }

    HoverHandler { id: bubbleHover }

    ColumnLayout {
        id: outerColumn
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.topMargin: 4
        spacing: 4

        // ================= USER MESSAGE =================
        Item {
            visible: root.isUser
            Layout.fillWidth: true
            implicitHeight: userWrapper.implicitHeight

            ColumnLayout {
                id: userWrapper
                anchors.right: parent.right
                width: root.editing ? Math.min(parent.width, 620) : Math.min(parent.width * 0.84, 620)
                spacing: 4

                // User attachment chips
                Flow {
                    visible: Boolean(root.attachments && root.attachments.length > 0)
                    Layout.alignment: Qt.AlignRight
                    Layout.maximumWidth: userWrapper.width
                    layoutDirection: Qt.RightToLeft
                    spacing: 5

                    Repeater {
                        model: root.attachments
                        delegate: AtenaAttachmentChip {
                            required property var modelData
                            attachmentId: modelData.id || ""
                            fileName: modelData.fileName || ""
                            kind: modelData.kind || "text"
                            fileSizeFormatted: modelData.fileSizeFormatted || ""
                            language: modelData.language || ""
                            previewUrl: modelData.previewUrl || ""
                            removable: false
                        }
                    }
                }

                // User bubble card / inline editor
                Rectangle {
                    Layout.alignment: Qt.AlignRight
                    Layout.fillWidth: root.editing
                    implicitWidth: root.editing
                                   ? userWrapper.width
                                   : Math.min(userWrapper.width, Math.max(userTextEdit.implicitWidth + 24, 64))
                    implicitHeight: root.editing
                                    ? editColumn.implicitHeight + 14
                                    : (userTextEdit.implicitHeight + 16)
                    visible: root.content.length > 0 || root.editing
                    radius: 12
                    color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, theme.isDark ? 0.16 : 0.12)
                    border.width: 1
                    border.color: root.editing
                                  ? theme.accent
                                  : Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.34)

                    TextEdit {
                        id: userTextEdit
                        visible: !root.editing
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.leftMargin: 12
                        anchors.rightMargin: 12
                        readOnly: true
                        selectByMouse: true
                        wrapMode: TextEdit.Wrap
                        text: root.content
                        font.family: theme.persianFontFamily
                        font.pixelSize: 12
                        color: theme.textPrimary
                        selectionColor: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.35)
                        selectedTextColor: theme.textPrimary
                        horizontalAlignment: root.isRtl ? TextEdit.AlignRight : TextEdit.AlignLeft
                        onActiveFocusChanged: {
                            if (activeFocus) appController.activateWindow()
                        }
                    }

                    // Inline edit & resend
                    ColumnLayout {
                        id: editColumn
                        visible: root.editing
                        anchors.fill: parent
                        anchors.margins: 7
                        spacing: 6

                        TextArea {
                            id: editInput
                            Layout.fillWidth: true
                            Layout.minimumHeight: 44
                            wrapMode: TextEdit.Wrap
                            selectByMouse: true
                            font.family: theme.persianFontFamily
                            font.pixelSize: 12
                            color: theme.textPrimary
                            selectionColor: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.35)
                            selectedTextColor: theme.textPrimary
                            horizontalAlignment: atenaDirHelper.isRtl(text)
                                                 ? TextEdit.AlignRight
                                                 : TextEdit.AlignLeft
                            background: Rectangle {
                                radius: 8
                                color: theme.inputBg
                                border.width: 1
                                border.color: editInput.activeFocus ? theme.accent : theme.hairline
                            }
                            onActiveFocusChanged: {
                                appController.textInputActive = activeFocus
                                if (activeFocus) appController.activateWindow()
                            }
                            Component.onDestruction: if (activeFocus) appController.textInputActive = false

                            Keys.onPressed: (event) => {
                                if (event.key === Qt.Key_Escape) {
                                    root.editing = false
                                    event.accepted = true
                                } else if ((event.key === Qt.Key_Return || event.key === Qt.Key_Enter) &&
                                           (event.modifiers & Qt.ControlModifier)) {
                                    if (editInput.text.trim().length > 0) {
                                        root.editing = false
                                        root.editSubmitted(root.messageIndex, editInput.text)
                                    }
                                    event.accepted = true
                                }
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 6
                            Item { Layout.fillWidth: true }

                            Rectangle {
                                Layout.preferredHeight: 24
                                Layout.preferredWidth: cancelEditTxt.implicitWidth + 14
                                radius: 6
                                color: cancelEditHover.hovered ? theme.hover : "transparent"
                                border.width: 1
                                border.color: theme.hairline
                                HoverHandler { id: cancelEditHover }

                                Text {
                                    id: cancelEditTxt
                                    anchors.centerIn: parent
                                    text: i18n.s.cancel
                                    font.family: theme.persianFontFamily
                                    font.pixelSize: 11
                                    color: theme.textSecondary
                                }
                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: root.editing = false
                                }
                            }

                            Rectangle {
                                readonly property bool ok: editInput.text.trim().length > 0 && !root.appGenerating
                                Layout.preferredHeight: 24
                                Layout.preferredWidth: saveEditTxt.implicitWidth + 16
                                radius: 6
                                color: ok ? (saveEditHover.hovered ? Qt.lighter(theme.accent, 1.08) : theme.accent) : theme.switchFill
                                HoverHandler { id: saveEditHover }

                                Text {
                                    id: saveEditTxt
                                    anchors.centerIn: parent
                                    text: i18n.s.atenaSaveSend
                                    font.family: theme.persianFontFamily
                                    font.pixelSize: 11
                                    font.weight: Font.DemiBold
                                    color: ok ? theme.onAccent : theme.textTertiary
                                }
                                MouseArea {
                                    anchors.fill: parent
                                    enabled: parent.ok
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: {
                                        root.editing = false
                                        root.editSubmitted(root.messageIndex, editInput.text)
                                    }
                                }
                            }
                        }
                    }
                }

                // Hover actions for user message
                RowLayout {
                    visible: !root.editing
                    Layout.alignment: Qt.AlignRight
                    spacing: 4
                    opacity: bubbleHover.hovered || root.copiedMessage ? 1.0 : 0.0
                    Behavior on opacity { enabled: settings.animationsEnabled; NumberAnimation { duration: 110 } }

                    Rectangle {
                        Layout.preferredHeight: 20
                        Layout.preferredWidth: userCopyRow.implicitWidth + 10
                        radius: 5
                        color: userCopyHover.hovered ? theme.hover : "transparent"
                        HoverHandler { id: userCopyHover }

                        RowLayout {
                            id: userCopyRow
                            anchors.centerIn: parent
                            spacing: 3
                            AtollIcon {
                                name: root.copiedMessage ? "check" : "copy"
                                width: 9; height: 9
                                color: root.copiedMessage ? theme.success : theme.textTertiary
                            }
                            Text {
                                text: root.copiedMessage ? i18n.s.copied : i18n.s.copy
                                font.family: theme.persianFontFamily
                                font.pixelSize: 10
                                color: root.copiedMessage ? theme.success : theme.textTertiary
                            }
                        }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                root.copyRequested(root.content)
                                root.copiedMessage = true
                                msgCopiedTimer.restart()
                            }
                        }
                    }

                    Rectangle {
                        visible: !root.appGenerating
                        Layout.preferredHeight: 20
                        Layout.preferredWidth: userEditRow.implicitWidth + 10
                        radius: 5
                        color: userEditHover.hovered ? theme.hover : "transparent"
                        HoverHandler { id: userEditHover }

                        RowLayout {
                            id: userEditRow
                            anchors.centerIn: parent
                            spacing: 3
                            AtollIcon { name: "edit"; width: 9; height: 9; color: theme.textTertiary }
                            Text {
                                text: i18n.s.atenaEdit
                                font.family: theme.persianFontFamily
                                font.pixelSize: 10
                                color: theme.textTertiary
                            }
                        }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                editInput.text = root.content
                                root.editing = true
                                appController.activateWindow()
                                editInput.forceActiveFocus()
                            }
                        }
                    }
                }
            }
        }

        // ================= ASSISTANT MESSAGE =================
        RowLayout {
            visible: !root.isUser
            Layout.fillWidth: true
            spacing: 8
            Layout.alignment: Qt.AlignTop

            Image {
                Layout.alignment: Qt.AlignTop
                Layout.topMargin: 2
                Layout.preferredWidth: 22
                Layout.preferredHeight: 22
                source: "qrc:/atoll/atena-logo.png"
                sourceSize: Qt.size(44, 44)
                smooth: true
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 5

                // Compact header: Atena + model pill
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6

                    Text {
                        text: i18n.s.pageAtena
                        font.family: theme.persianFontFamily
                        font.pixelSize: 11
                        font.weight: Font.DemiBold
                        color: theme.textPrimary
                    }

                    Rectangle {
                        visible: root.modelName.length > 0
                        Layout.preferredHeight: 16
                        Layout.preferredWidth: modelTag.implicitWidth + 10
                        radius: 8
                        color: theme.fill
                        border.width: 1
                        border.color: theme.hairline

                        Text {
                            id: modelTag
                            anchors.centerIn: parent
                            text: root.modelName
                            font.family: "JetBrains Mono"
                            font.pixelSize: 9
                            color: theme.textTertiary
                        }
                    }

                    Item { Layout.fillWidth: true }
                }

                // Collapsible Thinking Accordion
                AtenaThinkingAccordion {
                    visible: root.hasThinking
                    Layout.fillWidth: true
                    thinkingText: root.thinking
                    durationMs: root.thinkingDurationMs
                    isThinkingActive: root.isThinkingActive
                }

                // Waiting pulse before first token
                RowLayout {
                    visible: root.isStreaming && root.content.length === 0 && !root.isThinkingActive
                    spacing: 5
                    Layout.topMargin: 2

                    Repeater {
                        model: 3
                        delegate: Rectangle {
                            required property int index
                            width: 6
                            height: 6
                            radius: 3
                            color: theme.accent
                            opacity: 0.3

                            SequentialAnimation on opacity {
                                running: root.isStreaming && root.content.length === 0 && !root.isThinkingActive
                                loops: Animation.Infinite
                                PauseAnimation { duration: index * 140 }
                                NumberAnimation { from: 0.25; to: 1.0; duration: 380; easing.type: Easing.InOutSine }
                                NumberAnimation { from: 1.0; to: 0.25; duration: 380; easing.type: Easing.InOutSine }
                            }
                        }
                    }
                }

                // Markdown + BiDi + CodeBlock items (streaming-safe in-place updates)
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 7
                    visible: Boolean(root.parsedBlocks && root.parsedBlocks.length > 0)

                    Repeater {
                        model: root.parsedBlocks ? root.parsedBlocks.length : 0
                        delegate: Item {
                            id: blockDelegate
                            required property int index
                            readonly property var blockData: (root.parsedBlocks && index < root.parsedBlocks.length)
                                                             ? root.parsedBlocks[index]
                                                             : ({})
                            readonly property string bType: blockData.type || "paragraph"
                            readonly property bool bRtl: Boolean(blockData.isRtl)

                            Layout.fillWidth: true
                            implicitHeight: blockLoader.implicitHeight

                            Loader {
                                id: blockLoader
                                anchors.left: parent.left
                                anchors.right: parent.right
                                sourceComponent: {
                                    if (blockDelegate.bType === "code") return codeBlockComp
                                    if (blockDelegate.bType === "heading") return headingComp
                                    if (blockDelegate.bType === "blockquote") return blockquoteComp
                                    if (blockDelegate.bType === "list") return listComp
                                    if (blockDelegate.bType === "hr") return hrComp
                                    return paragraphComp
                                }
                            }

                            Component {
                                id: codeBlockComp
                                AtenaCodeBlock {
                                    width: blockLoader.width
                                    language: blockDelegate.blockData.language || "text"
                                    rawCode: blockDelegate.blockData.rawCode || ""
                                    highlightedHtml: blockDelegate.blockData.highlightedHtml || ""
                                    onCopyRequested: (txt) => root.copyRequested(txt)
                                }
                            }

                            Component {
                                id: headingComp
                                TextEdit {
                                    readonly property int lvl: blockDelegate.blockData.level || 2
                                    width: blockLoader.width
                                    readOnly: true
                                    selectByMouse: true
                                    wrapMode: TextEdit.Wrap
                                    textFormat: TextEdit.RichText
                                    text: blockDelegate.blockData.html || ""
                                    font.family: theme.persianFontFamily
                                    font.pixelSize: lvl === 1 ? 16 : (lvl === 2 ? 15 : (lvl === 3 ? 14 : 13))
                                    font.weight: Font.Bold
                                    color: theme.accent
                                    selectionColor: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.35)
                                    selectedTextColor: theme.textPrimary
                                    horizontalAlignment: blockDelegate.bRtl ? TextEdit.AlignRight : TextEdit.AlignLeft
                                    onLinkActivated: (link) => Qt.openUrlExternally(link)
                                    onActiveFocusChanged: if (activeFocus) appController.activateWindow()
                                }
                            }

                            Component {
                                id: paragraphComp
                                TextEdit {
                                    width: blockLoader.width
                                    readOnly: true
                                    selectByMouse: true
                                    wrapMode: TextEdit.Wrap
                                    textFormat: TextEdit.RichText
                                    text: blockDelegate.blockData.html || ""
                                    font.family: theme.persianFontFamily
                                    font.pixelSize: 12
                                    color: theme.textPrimary
                                    selectionColor: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.35)
                                    selectedTextColor: theme.textPrimary
                                    horizontalAlignment: blockDelegate.bRtl ? TextEdit.AlignRight : TextEdit.AlignLeft
                                    onLinkActivated: (link) => Qt.openUrlExternally(link)
                                    onActiveFocusChanged: if (activeFocus) appController.activateWindow()
                                }
                            }

                            Component {
                                id: blockquoteComp
                                Rectangle {
                                    width: blockLoader.width
                                    implicitHeight: quoteEdit.implicitHeight + 14
                                    radius: 8
                                    color: theme.fill

                                    Rectangle {
                                        width: 3
                                        anchors.top: parent.top
                                        anchors.bottom: parent.bottom
                                        anchors.topMargin: 5
                                        anchors.bottomMargin: 5
                                        anchors.left: blockDelegate.bRtl ? undefined : parent.left
                                        anchors.right: blockDelegate.bRtl ? parent.right : undefined
                                        anchors.leftMargin: blockDelegate.bRtl ? 0 : 5
                                        anchors.rightMargin: blockDelegate.bRtl ? 5 : 0
                                        radius: 1.5
                                        color: theme.accent
                                    }

                                    TextEdit {
                                        id: quoteEdit
                                        anchors.left: parent.left
                                        anchors.right: parent.right
                                        anchors.verticalCenter: parent.verticalCenter
                                        anchors.leftMargin: blockDelegate.bRtl ? 10 : 14
                                        anchors.rightMargin: blockDelegate.bRtl ? 14 : 10
                                        readOnly: true
                                        selectByMouse: true
                                        wrapMode: TextEdit.Wrap
                                        textFormat: TextEdit.RichText
                                        text: blockDelegate.blockData.html || ""
                                        font.family: theme.persianFontFamily
                                        font.pixelSize: 12
                                        font.italic: true
                                        color: theme.textSecondary
                                        selectionColor: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.35)
                                        selectedTextColor: theme.textPrimary
                                        horizontalAlignment: blockDelegate.bRtl ? TextEdit.AlignRight : TextEdit.AlignLeft
                                        onLinkActivated: (link) => Qt.openUrlExternally(link)
                                        onActiveFocusChanged: if (activeFocus) appController.activateWindow()
                                    }
                                }
                            }

                            Component {
                                id: listComp
                                ColumnLayout {
                                    width: blockLoader.width
                                    spacing: 4

                                    Repeater {
                                        model: blockDelegate.blockData.items ? blockDelegate.blockData.items.length : 0
                                        delegate: RowLayout {
                                            id: listRow
                                            required property int index
                                            readonly property var itemData: (blockDelegate.blockData.items && index < blockDelegate.blockData.items.length)
                                                                            ? blockDelegate.blockData.items[index]
                                                                            : ({})
                                            readonly property bool itemRtl: Boolean(itemData.isRtl)

                                            Layout.fillWidth: true
                                            layoutDirection: itemRtl ? Qt.RightToLeft : Qt.LeftToRight
                                            spacing: 6

                                            Text {
                                                Layout.alignment: Qt.AlignTop
                                                Layout.topMargin: 1
                                                text: listRow.itemData.marker || "•"
                                                font.family: theme.persianFontFamily
                                                font.pixelSize: 12
                                                font.weight: Font.Bold
                                                color: theme.accent
                                            }

                                            TextEdit {
                                                Layout.fillWidth: true
                                                readOnly: true
                                                selectByMouse: true
                                                wrapMode: TextEdit.Wrap
                                                textFormat: TextEdit.RichText
                                                text: listRow.itemData.html || ""
                                                font.family: theme.persianFontFamily
                                                font.pixelSize: 12
                                                color: theme.textPrimary
                                                selectionColor: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.35)
                                                selectedTextColor: theme.textPrimary
                                                horizontalAlignment: listRow.itemRtl ? TextEdit.AlignRight : TextEdit.AlignLeft
                                                onLinkActivated: (link) => Qt.openUrlExternally(link)
                                                onActiveFocusChanged: if (activeFocus) appController.activateWindow()
                                            }
                                        }
                                    }
                                }
                            }

                            Component {
                                id: hrComp
                                Item {
                                    width: blockLoader.width
                                    implicitHeight: 8
                                    Rectangle {
                                        anchors.verticalCenter: parent.verticalCenter
                                        anchors.left: parent.left
                                        anchors.right: parent.right
                                        height: 1
                                        color: theme.hairline
                                    }
                                }
                            }
                        }
                    }
                }

                // Error banner
                Rectangle {
                    visible: root.errorMessage.length > 0
                    Layout.fillWidth: true
                    implicitHeight: errText.implicitHeight + 12
                    radius: 8
                    color: Qt.rgba(theme.danger.r, theme.danger.g, theme.danger.b, 0.12)
                    border.width: 1
                    border.color: Qt.rgba(theme.danger.r, theme.danger.g, theme.danger.b, 0.38)

                    Text {
                        id: errText
                        anchors.fill: parent
                        anchors.margins: 6
                        wrapMode: Text.Wrap
                        text: root.errorMessage
                        font.family: theme.persianFontFamily
                        font.pixelSize: 11
                        color: theme.danger
                    }
                }

                // Assistant footer actions (Copy, Regenerate)
                RowLayout {
                    visible: !root.isStreaming
                    spacing: 5
                    opacity: bubbleHover.hovered || root.isLastAssistant || root.copiedMessage ? 1.0 : 0.0
                    Behavior on opacity { enabled: settings.animationsEnabled; NumberAnimation { duration: 110 } }

                    Rectangle {
                        visible: root.content.length > 0
                        Layout.preferredHeight: 21
                        Layout.preferredWidth: copyMsgRow.implicitWidth + 12
                        radius: 6
                        color: copyMsgHover.hovered ? theme.hover : "transparent"
                        border.width: 1
                        border.color: copyMsgHover.hovered ? theme.hairline : "transparent"
                        HoverHandler { id: copyMsgHover }

                        RowLayout {
                            id: copyMsgRow
                            anchors.centerIn: parent
                            spacing: 4
                            AtollIcon {
                                name: root.copiedMessage ? "check" : "copy"
                                width: 10; height: 10
                                color: root.copiedMessage ? theme.success : theme.textTertiary
                            }
                            Text {
                                text: root.copiedMessage ? i18n.s.copied : i18n.s.copy
                                font.family: theme.persianFontFamily
                                font.pixelSize: 10
                                color: root.copiedMessage ? theme.success : theme.textSecondary
                            }
                        }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                root.copyRequested(root.content)
                                root.copiedMessage = true
                                msgCopiedTimer.restart()
                            }
                        }
                    }

                    Rectangle {
                        visible: root.isLastAssistant && !root.appGenerating
                        Layout.preferredHeight: 21
                        Layout.preferredWidth: regenRow.implicitWidth + 12
                        radius: 6
                        color: regenHover.hovered ? theme.hover : "transparent"
                        border.width: 1
                        border.color: regenHover.hovered ? theme.hairline : "transparent"
                        HoverHandler { id: regenHover }

                        RowLayout {
                            id: regenRow
                            anchors.centerIn: parent
                            spacing: 4
                            AtollIcon { name: "refresh"; width: 10; height: 10; color: theme.textTertiary }
                            Text {
                                text: i18n.s.atenaRegenerate
                                font.family: theme.persianFontFamily
                                font.pixelSize: 10
                                color: theme.textSecondary
                            }
                        }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.regenerateRequested()
                        }
                    }

                    Item { Layout.fillWidth: true }
                }
            }
        }
    }
}
