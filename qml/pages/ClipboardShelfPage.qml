import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../components"

Item {
    id: root

    readonly property bool narrow: width < 580
    property bool searchVisible: false

    ColumnLayout {
        anchors.fill: parent
        spacing: 8

        // Collapsible Unified Search Bar
        Rectangle {
            visible: root.searchVisible
            Layout.fillWidth: true
            height: 28; radius: 8
            color: theme.inputBg; border.width: 1; border.color: theme.outline

            RowLayout {
                anchors.fill: parent; anchors.leftMargin: 8; anchors.rightMargin: 8; spacing: 6
                AtollIcon { name: "search"; width: 13; height: 13; color: theme.textTertiary }
                TextInput {
                    id: searchInput
                    Layout.fillWidth: true
                    color: theme.textPrimary; font.pixelSize: 12
                    onTextChanged: clipboardModule.searchQuery = text
                    Text { text: "Search clipboard history and held files..."; color: theme.textTertiary; visible: searchInput.text.length === 0; font.pixelSize: 12 }
                }
                AtollIcon {
                    name: "close"; width: 12; height: 12; color: theme.textTertiary
                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: { searchInput.text = ""; root.searchVisible = false } }
                }
            }
        }

        // Borderless 60/40 Split (stacks cleanly when narrow)
        GridLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            columns: root.narrow ? 1 : 3
            columnSpacing: 14
            rowSpacing: 10

            // LEFT: Clipboard History
            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredWidth: root.narrow ? parent.width : parent.width * 0.58
                spacing: 8

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12
                    Text { text: "Clipboard"; color: theme.textPrimary; font.pixelSize: 14; font.weight: Font.DemiBold }

                    Repeater {
                        model: [
                            { id: "all", label: "All" },
                            { id: "favorites", label: "Favorites" },
                            { id: "link", label: "Links" },
                            { id: "code", label: "Code" }
                        ]
                        delegate: Item {
                            width: flCol.implicitWidth
                            height: flCol.implicitHeight
                            Column {
                                id: flCol
                                spacing: 3
                                Text {
                                    text: modelData.label
                                    color: clipboardModule.clipFilter === modelData.id ? theme.textPrimary : theme.textTertiary
                                    font.pixelSize: 11; font.weight: clipboardModule.clipFilter === modelData.id ? Font.Medium : Font.Normal
                                }
                                Rectangle {
                                    width: parent.width; height: 2; radius: 1
                                    color: theme.accent
                                    visible: clipboardModule.clipFilter === modelData.id
                                }
                            }
                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: clipboardModule.clipFilter = modelData.id }
                        }
                    }

                    Item { Layout.fillWidth: true }

                    AtollIcon {
                        name: "search"; width: 14; height: 14; color: root.searchVisible ? theme.accent : theme.textTertiary
                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: root.searchVisible = !root.searchVisible }
                    }
                    AtollIcon {
                        name: "trash"; width: 14; height: 14; color: theme.textTertiary
                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: clipboardModule.clearNonFavorites() }
                    }
                }

                ListView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: 2
                    model: clipboardModule.clips

                    delegate: Rectangle {
                        width: ListView.view.width
                        height: modelData.kind === "image" ? 40 : 32
                        radius: 8
                        color: clipRowA.containsMouse ? theme.hover : "transparent"

                        RowLayout {
                            anchors.fill: parent; anchors.leftMargin: 6; anchors.rightMargin: 6; spacing: 8

                            // Color square / Image thumbnail
                            Rectangle {
                                visible: modelData.kind === "color"
                                width: 14; height: 14; radius: 3.5
                                color: modelData.kind === "color" ? modelData.text.trim() : "transparent"
                                border.width: 1; border.color: theme.outline
                            }
                            Rectangle {
                                visible: modelData.kind === "image"
                                Layout.preferredWidth: 36; Layout.preferredHeight: 28; radius: 5; clip: true; color: theme.fill
                                Image { anchors.fill: parent; source: modelData.imageUrl || ""; fillMode: Image.PreserveAspectCrop }
                            }

                            Text {
                                Layout.fillWidth: true
                                text: modelData.preview
                                color: modelData.kind === "link" ? theme.accent : theme.textPrimary
                                font.pixelSize: 12
                                font.family: modelData.kind === "code" ? "monospace" : theme.fontFamily
                                elide: Text.ElideRight
                            }

                            Text {
                                visible: modelData.lineCount > 1
                                text: "+" + (modelData.lineCount - 1) + " lines"
                                color: theme.textTertiary; font.pixelSize: 10
                            }

                            Rectangle {
                                visible: modelData.favorite
                                width: 6; height: 6; radius: 3; color: theme.caution
                            }

                            Text {
                                text: modelData.timeText
                                color: theme.textTertiary; font.pixelSize: 10
                            }

                            AtollIcon {
                                visible: clipRowA.containsMouse
                                name: "close"; width: 12; height: 12; color: theme.textTertiary
                                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: clipboardModule.removeClip(modelData.id) }
                            }
                        }

                        MouseArea {
                            id: clipRowA
                            anchors.fill: parent; hoverEnabled: true; z: -1
                            cursorShape: Qt.PointingHandCursor
                            acceptedButtons: Qt.LeftButton | Qt.RightButton
                            onClicked: (m) => {
                                if (m.button === Qt.RightButton) clipboardModule.toggleFavorite(modelData.id)
                                else clipboardModule.copyClip(modelData.id)
                            }
                        }
                    }

                    Text {
                        anchors.centerIn: parent
                        visible: clipboardModule.clips.length === 0
                        text: "Copy text, links, code, colors, or images"
                        color: theme.textTertiary; font.pixelSize: 12
                    }
                }
            }

            // Center 1px Hairline Divider
            Rectangle {
                visible: !root.narrow
                Layout.fillHeight: true
                Layout.topMargin: 4; Layout.bottomMargin: 4
                width: 1
                color: theme.hairline
            }

            // RIGHT: File Drop Shelf (paths only)
            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredWidth: root.narrow ? parent.width : parent.width * 0.38

                DropArea {
                    id: shelfDropArea
                    anchors.fill: parent
                    onDropped: (drop) => {
                        if (drop.hasUrls) {
                            clipboardModule.addDroppedUrls(drop.urls)
                            drop.acceptProposedAction()
                        }
                    }
                }

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 8

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10
                        Text { text: "File transfer"; color: theme.textPrimary; font.pixelSize: 14; font.weight: Font.DemiBold }
                        Text { visible: clipboardModule.fileCount > 0; text: String(clipboardModule.fileCount); color: theme.accent; font.pixelSize: 11; font.weight: Font.DemiBold }
                        Item { Layout.fillWidth: true }
                        Text {
                            visible: clipboardModule.fileCount > 0
                            text: "Drag all"
                            color: theme.textSecondary; font.pixelSize: 10
                            MouseArea { anchors.fill: parent; cursorShape: Qt.OpenHandCursor; onPressed: clipboardModule.startDragAllFiles() }
                        }
                        AtollIcon {
                            visible: clipboardModule.fileCount > 0
                            name: "trash"; width: 14; height: 14; color: theme.textTertiary
                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: clipboardModule.clearFiles() }
                        }
                    }

                    ListView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        spacing: 4
                        model: clipboardModule.files

                        delegate: Rectangle {
                            width: ListView.view.width
                            height: 40
                            radius: 8
                            color: fileRowA.containsMouse ? theme.hover : "transparent"

                            RowLayout {
                                anchors.fill: parent; anchors.leftMargin: 6; anchors.rightMargin: 6; spacing: 10

                                Rectangle {
                                    width: 28; height: 28; radius: 7; color: theme.fill; clip: true
                                    Image { visible: modelData.isImage; anchors.fill: parent; source: modelData.thumbnailUrl || ""; fillMode: Image.PreserveAspectCrop }
                                    AtollIcon { visible: !modelData.isImage; anchors.centerIn: parent; width: 15; height: 15; name: modelData.isDir ? "folder" : "file"; color: modelData.isDir ? theme.caution : theme.accent }
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true; spacing: 1
                                    Text { text: modelData.fileName; color: modelData.exists ? theme.textPrimary : theme.danger; font.pixelSize: 12; elide: Text.ElideMiddle; Layout.fillWidth: true }
                                    Text { text: modelData.exists ? modelData.sizeText : "Missing file"; color: modelData.exists ? theme.textTertiary : theme.danger; font.pixelSize: 10 }
                                }

                                AtollIcon {
                                    visible: fileRowA.containsMouse
                                    name: "close"; width: 12; height: 12; color: theme.textTertiary
                                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: clipboardModule.removeFile(modelData.id) }
                                }
                            }

                            MouseArea {
                                id: fileRowA
                                anchors.fill: parent; hoverEnabled: true; z: -1
                                cursorShape: Qt.PointingHandCursor
                                onClicked: clipboardModule.copyFileToClipboard(modelData.id)
                                onDoubleClicked: clipboardModule.openFile(modelData.id)
                            }
                        }

                        // Clean Drop Hint
                        Rectangle {
                            anchors.fill: parent
                            visible: clipboardModule.files.length === 0
                            radius: 10
                            color: shelfDropArea.containsDrag ? theme.fill : "transparent"
                            border.width: 1; border.color: shelfDropArea.containsDrag ? theme.accent : theme.hairline

                            Column {
                                anchors.centerIn: parent; spacing: 5
                                AtollIcon { anchors.horizontalCenter: parent.horizontalCenter; name: "folder"; width: 22; height: 22; color: theme.textTertiary }
                                Text { anchors.horizontalCenter: parent.horizontalCenter; text: "Drop files onto notch or here"; color: theme.textSecondary; font.pixelSize: 11 }
                                Text { anchors.horizontalCenter: parent.horizontalCenter; text: "Paths only · Click to copy · Dbl-click to open"; color: theme.textTertiary; font.pixelSize: 10 }
                            }
                        }
                    }
                }
            }
        }
    }
}
