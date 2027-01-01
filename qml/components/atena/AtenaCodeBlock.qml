import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../"

Rectangle {
    id: root

    property string language: "text"
    property string rawCode: ""
    property string highlightedHtml: ""
    property bool copied: false

    signal copyRequested(string text)

    // Code is strictly LTR regardless of surrounding Persian RTL paragraphs
    LayoutMirroring.enabled: false
    LayoutMirroring.childrenInherit: true

    implicitHeight: codeColumn.implicitHeight + 2
    radius: 10
    color: "#11111b"
    border.width: 1
    border.color: theme.isDark ? theme.hairline : "#313244"

    Timer {
        id: copiedTimer
        interval: 1700
        onTriggered: root.copied = false
    }

    ColumnLayout {
        id: codeColumn
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 1
        spacing: 0

        // Compact top language & copy bar
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 28
            color: "#181825"
            topLeftRadius: 9
            topRightRadius: 9
            bottomLeftRadius: 0
            bottomRightRadius: 0

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 10
                anchors.rightMargin: 8
                spacing: 6

                Rectangle {
                    Layout.preferredWidth: 6
                    Layout.preferredHeight: 6
                    radius: 3
                    color: theme.accent
                }

                Text {
                    text: root.language.length > 0 ? root.language.toLowerCase() : "text"
                    font.family: "JetBrains Mono"
                    font.pixelSize: 10
                    font.weight: Font.Medium
                    color: "#a6adc8"
                }

                Item { Layout.fillWidth: true }

                Rectangle {
                    Layout.preferredHeight: 20
                    Layout.preferredWidth: copyRow.implicitWidth + 12
                    radius: 6
                    color: root.copied
                           ? Qt.rgba(0.651, 0.890, 0.631, 0.18)
                           : (copyHover.hovered ? "#313244" : "transparent")
                    border.width: 1
                    border.color: root.copied ? "#a6e3a1" : (copyHover.hovered ? "#45475a" : "transparent")

                    HoverHandler { id: copyHover }

                    RowLayout {
                        id: copyRow
                        anchors.centerIn: parent
                        spacing: 4

                        AtollIcon {
                            name: root.copied ? "check" : "copy"
                            width: 10
                            height: 10
                            color: root.copied ? "#a6e3a1" : "#bac2de"
                        }

                        Text {
                            text: root.copied ? i18n.s.copied : i18n.s.copy
                            font.family: theme.persianFontFamily
                            font.pixelSize: 10
                            font.weight: Font.Medium
                            color: root.copied ? "#a6e3a1" : "#cdd6f4"
                        }
                    }

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            root.copyRequested(root.rawCode)
                            root.copied = true
                            copiedTimer.restart()
                        }
                    }
                }
            }

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: 1
                color: "#313244"
            }
        }

        // Horizontally scrollable code viewport
        Flickable {
            id: codeFlickable
            Layout.fillWidth: true
            Layout.preferredHeight: Math.max(30, codeEdit.implicitHeight + 18)
            contentWidth: Math.max(width, codeEdit.implicitWidth + 20)
            contentHeight: codeEdit.implicitHeight + 18
            clip: true
            flickableDirection: Flickable.HorizontalFlick
            boundsBehavior: Flickable.StopAtBounds

            ScrollBar.horizontal: ScrollBar {
                policy: codeFlickable.contentWidth > codeFlickable.width
                        ? ScrollBar.AsNeeded
                        : ScrollBar.AlwaysOff
                implicitHeight: 5
                contentItem: Rectangle {
                    implicitHeight: 5
                    radius: 2.5
                    color: parent.pressed ? theme.accent : "#45475a"
                }
                background: Item {}
            }

            TextEdit {
                id: codeEdit
                x: 10
                y: 9
                readOnly: true
                selectByMouse: true
                textFormat: TextEdit.RichText
                text: root.highlightedHtml
                font.family: "JetBrains Mono"
                font.pixelSize: 12
                color: "#cdd6f4"
                selectionColor: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.35)
                selectedTextColor: "#cdd6f4"
                horizontalAlignment: TextEdit.AlignLeft
                wrapMode: TextEdit.NoWrap
                onActiveFocusChanged: {
                    if (activeFocus) appController.activateWindow()
                }
            }
        }
    }
}
