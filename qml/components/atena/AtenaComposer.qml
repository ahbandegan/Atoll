import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../"

Rectangle {
    id: root

    property bool isGenerating: false
    property bool thinkingEnabled: true
    property bool hasModel: false
    property var pendingAttachments: []
    property int attachmentCount: 0
    property string draftText: ""

    signal sendRequested(string text)
    signal stopRequested()
    signal attachClicked()
    signal removeAttachmentRequested(string id)
    signal thinkingToggled(bool enabled)
    signal draftEdited(string text)

    readonly property bool isInputRtl: atenaDirHelper.isRtl(inputArea.text)
    readonly property bool canSend: !isGenerating && hasModel &&
                                    (inputArea.text.trim().length > 0 || attachmentCount > 0)
    readonly property bool compactBar: width < 480

    function focusInput() {
        appController.activateWindow()
        inputArea.forceActiveFocus()
    }

    function submitCurrentText() {
        if (!canSend)
            return
        const payload = inputArea.text
        inputArea.clear()
        root.draftEdited("")
        root.sendRequested(payload)
    }

    implicitHeight: composerColumn.implicitHeight + 12
    radius: 12
    color: theme.fill
    border.width: 1
    border.color: inputArea.activeFocus
                  ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.60)
                  : theme.hairline

    Behavior on border.color { enabled: settings.animationsEnabled; ColorAnimation { duration: 120 } }

    ColumnLayout {
        id: composerColumn
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.topMargin: 6
        anchors.leftMargin: 9
        anchors.rightMargin: 9
        spacing: 5

        // Pending attachment chips
        Flow {
            visible: root.attachmentCount > 0
            Layout.fillWidth: true
            spacing: 5

            Repeater {
                model: root.pendingAttachments
                delegate: AtenaAttachmentChip {
                    required property var modelData
                    attachmentId: modelData.id || ""
                    fileName: modelData.fileName || ""
                    kind: modelData.kind || "text"
                    fileSizeFormatted: modelData.fileSizeFormatted || ""
                    language: modelData.language || ""
                    previewUrl: modelData.previewUrl || ""
                    removable: true
                    onRemoveRequested: (id) => root.removeAttachmentRequested(id)
                }
            }
        }

        // Auto-growing scrollable multi-line BiDi input
        Flickable {
            id: inputFlick
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(Math.max(inputArea.implicitHeight, 30), 92)
            contentWidth: width
            contentHeight: inputArea.implicitHeight
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            ScrollBar.vertical: ScrollBar {
                policy: inputFlick.contentHeight > inputFlick.height
                        ? ScrollBar.AsNeeded
                        : ScrollBar.AlwaysOff
                implicitWidth: 5
                contentItem: Rectangle {
                    implicitWidth: 5
                    radius: 2.5
                    color: parent.pressed ? theme.accent : theme.outline
                }
                background: Item {}
            }

            TextArea {
                id: inputArea
                width: inputFlick.width
                wrapMode: TextEdit.Wrap
                selectByMouse: true
                text: root.draftText
                font.family: theme.persianFontFamily
                font.pixelSize: 12
                color: theme.textPrimary
                selectionColor: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.35)
                selectedTextColor: theme.textPrimary
                leftPadding: 3
                rightPadding: 3
                topPadding: 4
                bottomPadding: 4
                horizontalAlignment: root.isInputRtl ? TextEdit.AlignRight : TextEdit.AlignLeft
                background: null

                onActiveFocusChanged: {
                    appController.textInputActive = activeFocus
                    if (activeFocus) appController.activateWindow()
                }
                Component.onDestruction: if (activeFocus) appController.textInputActive = false

                onTextChanged: {
                    if (text !== root.draftText)
                        root.draftEdited(text)
                }

                Text {
                    visible: inputArea.text.length === 0
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.leftMargin: 3
                    anchors.rightMargin: 3
                    text: root.hasModel ? i18n.s.atenaComposerPh : i18n.s.atenaComposerOfflinePh
                    font.family: theme.persianFontFamily
                    font.pixelSize: 12
                    color: theme.textTertiary
                    horizontalAlignment: i18n.isPersian ? Text.AlignRight : Text.AlignLeft
                    elide: Text.ElideRight
                }

                Keys.onPressed: (event) => {
                    if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                        if (event.modifiers & Qt.ShiftModifier)
                            return
                        event.accepted = true
                        root.submitCurrentText()
                    } else if (event.key === Qt.Key_Escape && root.isGenerating) {
                        root.stopRequested()
                        event.accepted = true
                    }
                }
            }
        }

        // Bottom controls bar
        RowLayout {
            Layout.fillWidth: true
            spacing: 6

            // Attach file/image button
            Rectangle {
                Layout.preferredHeight: 24
                Layout.preferredWidth: attachRow.implicitWidth + 14
                radius: 7
                color: attachHover.hovered ? theme.hover : Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.55)
                border.width: 1
                border.color: attachHover.hovered ? theme.outline : theme.hairline

                HoverHandler { id: attachHover }

                RowLayout {
                    id: attachRow
                    anchors.centerIn: parent
                    spacing: 4

                    AtollIcon {
                        name: "paperclip"
                        width: 11
                        height: 11
                        color: theme.accent
                    }
                    Text {
                        visible: !root.compactBar
                        text: i18n.s.atenaAttach
                        font.family: theme.persianFontFamily
                        font.pixelSize: 10
                        font.weight: Font.Medium
                        color: theme.textSecondary
                    }
                }

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.attachClicked()
                }
            }

            // Thinking mode toggle pill
            Rectangle {
                Layout.preferredHeight: 24
                Layout.preferredWidth: thinkRow.implicitWidth + 14
                radius: 7
                color: root.thinkingEnabled
                       ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, thinkHover.hovered ? 0.24 : 0.16)
                       : (thinkHover.hovered ? theme.hover : Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.55))
                border.width: 1
                border.color: root.thinkingEnabled
                              ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.45)
                              : theme.hairline

                HoverHandler { id: thinkHover }

                RowLayout {
                    id: thinkRow
                    anchors.centerIn: parent
                    spacing: 4

                    AtollIcon {
                        name: "brain"
                        width: 11
                        height: 11
                        color: root.thinkingEnabled ? theme.accent : theme.textTertiary
                    }
                    Text {
                        visible: !root.compactBar
                        text: root.thinkingEnabled ? i18n.s.atenaThinkingOn : i18n.s.atenaThinkingOff
                        font.family: theme.persianFontFamily
                        font.pixelSize: 10
                        font.weight: root.thinkingEnabled ? Font.DemiBold : Font.Normal
                        color: root.thinkingEnabled ? theme.accent : theme.textTertiary
                    }
                }

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.thinkingToggled(!root.thinkingEnabled)
                }
            }

            Item { Layout.fillWidth: true }

            // Send / Stop button
            Rectangle {
                Layout.preferredHeight: 26
                Layout.preferredWidth: root.isGenerating ? (stopRow.implicitWidth + 16) : 30
                radius: 8
                color: {
                    if (root.isGenerating)
                        return actionHover.hovered ? Qt.lighter(theme.danger, 1.08) : theme.danger
                    if (root.canSend)
                        return actionHover.hovered ? Qt.lighter(theme.accent, 1.08) : theme.accent
                    return theme.switchFill
                }

                Behavior on color { enabled: settings.animationsEnabled; ColorAnimation { duration: 110 } }
                Behavior on Layout.preferredWidth { enabled: settings.animationsEnabled; NumberAnimation { duration: 120 } }

                HoverHandler { id: actionHover }

                RowLayout {
                    id: stopRow
                    anchors.centerIn: parent
                    spacing: 4

                    AtollIcon {
                        name: root.isGenerating ? "stop" : "send"
                        width: root.isGenerating ? 10 : 12
                        height: root.isGenerating ? 10 : 12
                        color: (root.isGenerating || root.canSend) ? theme.onAccent : theme.textTertiary
                    }

                    Text {
                        visible: root.isGenerating
                        text: i18n.s.stop
                        font.family: theme.persianFontFamily
                        font.pixelSize: 10
                        font.weight: Font.DemiBold
                        color: theme.onAccent
                    }
                }

                MouseArea {
                    anchors.fill: parent
                    cursorShape: (root.isGenerating || root.canSend) ? Qt.PointingHandCursor : Qt.ArrowCursor
                    onClicked: {
                        if (root.isGenerating)
                            root.stopRequested()
                        else
                            root.submitCurrentText()
                    }
                }
            }
        }
    }
}
