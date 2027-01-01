import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../"

Rectangle {
    id: root

    property string thinkingText: ""
    property real durationMs: 0
    property bool isThinkingActive: false
    property bool expanded: false

    readonly property bool isRtl: atenaDirHelper.isRtl(thinkingText)
    readonly property string livePreviewLine: {
        if (!thinkingText || thinkingText.length === 0)
            return ""
        const lines = thinkingText.trim().split("\n")
        for (let i = lines.length - 1; i >= 0; --i) {
            const l = lines[i].trim()
            if (l.length > 0)
                return l
        }
        return ""
    }

    function formatDuration(ms) {
        if (ms <= 0)
            return "0.0s"
        const secs = ms / 1000.0
        if (secs < 60.0)
            return secs.toFixed(1) + "s"
        const mins = Math.floor(secs / 60)
        const rem = (secs % 60).toFixed(0)
        return mins + "m " + rem + "s"
    }

    implicitHeight: accordionColumn.implicitHeight + 2
    radius: 10
    color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, theme.isDark ? 0.08 : 0.07)
    border.width: 1
    border.color: isThinkingActive
                  ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.55)
                  : Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.25)

    ColumnLayout {
        id: accordionColumn
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 1
        spacing: 0

        // Clickable accordion header
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 30
            color: headerHover.hovered
                   ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.10)
                   : "transparent"
            topLeftRadius: 9
            topRightRadius: 9
            bottomLeftRadius: root.expanded ? 0 : 9
            bottomRightRadius: root.expanded ? 0 : 9

            HoverHandler { id: headerHover }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 10
                anchors.rightMargin: 10
                spacing: 6

                Rectangle {
                    Layout.preferredWidth: 6
                    Layout.preferredHeight: 6
                    radius: 3
                    color: theme.accent
                    opacity: root.isThinkingActive ? 1.0 : 0.65

                    SequentialAnimation on opacity {
                        running: root.isThinkingActive
                        loops: Animation.Infinite
                        NumberAnimation { from: 0.3; to: 1.0; duration: 550; easing.type: Easing.InOutSine }
                        NumberAnimation { from: 1.0; to: 0.3; duration: 550; easing.type: Easing.InOutSine }
                    }
                }

                Text {
                    text: root.isThinkingActive ? i18n.s.atenaThinkingActive : i18n.s.atenaThoughtProcess
                    font.family: theme.persianFontFamily
                    font.pixelSize: 11
                    font.weight: Font.Medium
                    color: theme.accent
                }

                Rectangle {
                    Layout.preferredHeight: 17
                    Layout.preferredWidth: timerLabel.implicitWidth + 10
                    radius: 8.5
                    color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.16)

                    Text {
                        id: timerLabel
                        anchors.centerIn: parent
                        text: root.formatDuration(root.durationMs)
                        font.family: "JetBrains Mono"
                        font.pixelSize: 10
                        color: theme.accent
                    }
                }

                Text {
                    visible: root.isThinkingActive && !root.expanded && root.livePreviewLine.length > 0
                    Layout.fillWidth: true
                    text: root.livePreviewLine
                    elide: Text.ElideRight
                    font.family: theme.persianFontFamily
                    font.pixelSize: 10
                    color: theme.textTertiary
                    horizontalAlignment: atenaDirHelper.isRtl(text) ? Text.AlignRight : Text.AlignLeft
                }

                Item {
                    visible: !(root.isThinkingActive && !root.expanded && root.livePreviewLine.length > 0)
                    Layout.fillWidth: true
                }

                AtollIcon {
                    name: root.expanded ? "chevron-down" : "chevron-right"
                    width: 11
                    height: 11
                    color: theme.textTertiary
                }
            }

            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: root.expanded = !root.expanded
            }
        }

        // Collapsible thought content
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: root.expanded ? Math.min(thoughtFlick.contentHeight + 18, 200) : 0
            opacity: root.expanded ? 1.0 : 0.0
            clip: true

            Behavior on Layout.preferredHeight {
                enabled: settings.animationsEnabled
                NumberAnimation { duration: 160; easing.type: Easing.OutCubic }
            }
            Behavior on opacity {
                enabled: settings.animationsEnabled
                NumberAnimation { duration: 120 }
            }

            Rectangle {
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.right: parent.right
                height: 1
                color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.22)
            }

            Flickable {
                id: thoughtFlick
                anchors.fill: parent
                anchors.margins: 9
                contentWidth: width
                contentHeight: thoughtEdit.implicitHeight
                clip: true
                boundsBehavior: Flickable.StopAtBounds

                ScrollBar.vertical: ScrollBar {
                    policy: thoughtFlick.contentHeight > thoughtFlick.height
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

                TextEdit {
                    id: thoughtEdit
                    width: thoughtFlick.width
                    readOnly: true
                    selectByMouse: true
                    wrapMode: TextEdit.Wrap
                    text: root.thinkingText
                    font.family: theme.persianFontFamily
                    font.pixelSize: 11
                    color: theme.textSecondary
                    selectionColor: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.30)
                    selectedTextColor: theme.textPrimary
                    horizontalAlignment: root.isRtl ? TextEdit.AlignRight : TextEdit.AlignLeft
                    onActiveFocusChanged: {
                        if (activeFocus) appController.activateWindow()
                    }
                }
            }
        }
    }
}
