import QtQuick
import QtQuick.Layouts
import "../"

Rectangle {
    id: root

    property string attachmentId: ""
    property string fileName: ""
    property string kind: "text" // "image" | "text"
    property string fileSizeFormatted: ""
    property string language: ""
    property string previewUrl: ""
    property bool removable: true

    signal removeRequested(string id)

    implicitWidth: Math.min(contentRow.implicitWidth + 14, 210)
    implicitHeight: kind === "image" ? 36 : 30
    radius: 8
    color: chipHover.hovered ? theme.hover : Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.55)
    border.width: 1
    border.color: chipHover.hovered ? theme.outline : theme.hairline

    Behavior on color { enabled: settings.animationsEnabled; ColorAnimation { duration: 110 } }

    HoverHandler { id: chipHover }

    RowLayout {
        id: contentRow
        anchors.fill: parent
        anchors.leftMargin: 6
        anchors.rightMargin: 6
        spacing: 6

        Rectangle {
            Layout.preferredWidth: root.kind === "image" ? 24 : 22
            Layout.preferredHeight: root.kind === "image" ? 24 : 20
            radius: 5
            color: root.kind === "image"
                   ? theme.surface
                   : Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.16)
            border.width: 1
            border.color: root.kind === "image"
                          ? theme.hairline
                          : Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.35)

            RoundedCover {
                anchors.fill: parent
                anchors.margins: 1
                visible: root.kind === "image" && root.previewUrl.length > 0
                source: root.kind === "image" ? root.previewUrl : ""
                radius: 4
            }

            Text {
                anchors.centerIn: parent
                visible: root.kind !== "image"
                text: {
                    const lang = root.language.toUpperCase()
                    return lang.length > 0 ? lang.slice(0, 3) : "TXT"
                }
                font.family: "JetBrains Mono"
                font.pixelSize: 8
                font.weight: Font.Bold
                color: theme.accent
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0

            Text {
                Layout.fillWidth: true
                Layout.maximumWidth: 120
                text: root.fileName
                elide: Text.ElideMiddle
                font.family: theme.persianFontFamily
                font.pixelSize: 10
                font.weight: Font.Medium
                color: theme.textPrimary
            }

            Text {
                visible: root.fileSizeFormatted.length > 0
                text: root.fileSizeFormatted
                font.family: theme.fontFamily
                font.pixelSize: 9
                color: theme.textTertiary
            }
        }

        Rectangle {
            visible: root.removable
            Layout.preferredWidth: 18
            Layout.preferredHeight: 18
            radius: 9
            color: removeArea.containsMouse ? Qt.rgba(theme.danger.r, theme.danger.g, theme.danger.b, 0.22) : "transparent"

            AtollIcon {
                anchors.centerIn: parent
                name: "close"
                width: 9
                height: 9
                color: removeArea.containsMouse ? theme.danger : theme.textTertiary
            }

            MouseArea {
                id: removeArea
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: root.removeRequested(root.attachmentId)
            }
        }
    }
}
