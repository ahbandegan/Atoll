import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../components"

Item {
    id: root

    LayoutMirroring.enabled: false
    LayoutMirroring.childrenInherit: false

    readonly property bool narrow: width < 580
    property bool searchVisible: false
    property bool addingPhrase: false

    ColumnLayout {
        anchors.fill: parent
        spacing: 8

        // Collapsible Unified Search Bar
        Rectangle {
            visible: root.searchVisible
            Layout.fillWidth: true
            height: 29; radius: 8
            color: theme.inputBg
            border.width: 1
            border.color: searchInput.activeFocus ? theme.accent : theme.outline

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 8; anchors.rightMargin: 8
                spacing: 6
                AtollIcon { name: "search"; width: 13; height: 13; color: theme.textTertiary }
                TextInput {
                    id: searchInput
                    Layout.fillWidth: true
                    color: theme.textPrimary
                    font.pixelSize: 12
                    font.family: theme.persianFontFamily
                    selectByMouse: true
                    clip: true
                    onActiveFocusChanged: {
                        appController.textInputActive = activeFocus
                        if (activeFocus) appController.activateWindow()
                    }
                    Component.onDestruction: if (activeFocus) appController.textInputActive = false
                    onTextChanged: clipboardModule.searchQuery = text
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: i18n.s.searchClipPh
                        color: theme.textTertiary
                        visible: searchInput.text.length === 0
                        font.pixelSize: 11
                        font.family: theme.persianFontFamily
                    }
                }
                AtollIcon {
                    name: "close"; width: 12; height: 12; color: theme.textTertiary
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            searchInput.text = ""
                            searchInput.focus = false
                            root.searchVisible = false
                        }
                    }
                }
            }
        }

        // Collapsible Quick Pin Phrase Bar
        Rectangle {
            visible: root.addingPhrase
            Layout.fillWidth: true
            height: 29; radius: 8
            color: theme.inputBg
            border.width: 1
            border.color: phraseInput.activeFocus ? theme.accent : theme.outline

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 8; anchors.rightMargin: 6
                spacing: 6
                AtollIcon { name: "pin"; width: 13; height: 13; color: theme.accent }
                TextInput {
                    id: phraseInput
                    Layout.fillWidth: true
                    color: theme.textPrimary
                    font.pixelSize: 12
                    font.family: theme.persianFontFamily
                    selectByMouse: true
                    clip: true
                    onActiveFocusChanged: {
                        appController.textInputActive = activeFocus
                        if (activeFocus) appController.activateWindow()
                    }
                    Component.onDestruction: if (activeFocus) appController.textInputActive = false
                    onAccepted: {
                        if (text.trim().length > 0) {
                            clipboardModule.addPhrase(text.trim())
                            text = ""
                            focus = false
                            root.addingPhrase = false
                        }
                    }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: i18n.s.pinPhrasePh
                        color: theme.textTertiary
                        visible: phraseInput.text.length === 0
                        font.pixelSize: 11
                        font.family: theme.persianFontFamily
                    }
                }
                Rectangle {
                    height: 21; width: pinAddLbl.implicitWidth + 14; radius: 6; color: theme.accent
                    Text { id: pinAddLbl; anchors.centerIn: parent; text: i18n.s.add; color: theme.onAccent; font.pixelSize: 10; font.weight: Font.DemiBold; font.family: theme.persianFontFamily }
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            if (phraseInput.text.trim().length > 0) {
                                clipboardModule.addPhrase(phraseInput.text.trim())
                                phraseInput.text = ""
                                phraseInput.focus = false
                                root.addingPhrase = false
                            }
                        }
                    }
                }
            }
        }

        // Two-Card 58/42 Studio Split (scrolls smoothly when stacked narrow)
        Flickable {
            id: clipSplitFlick
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            interactive: root.narrow
            boundsBehavior: Flickable.StopAtBounds
            contentWidth: width
            contentHeight: root.narrow ? Math.max(height, 470) : height

            GridLayout {
                width: clipSplitFlick.width
                height: clipSplitFlick.contentHeight
                columns: root.narrow ? 1 : 2
                columnSpacing: 10
                rowSpacing: 10

            // =================================================================
            // LEFT STUDIO CARD: Clipboard History (All, Favorites, Links, Code, Colors, Images)
            // =================================================================
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredWidth: root.narrow ? root.width : root.width * 0.58
                radius: 14
                color: theme.fill
                border.width: 1; border.color: theme.hairline

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 11
                    spacing: 7

                    // Header + Actions
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6

                        Text {
                            text: i18n.s.clipboard
                            color: theme.textPrimary
                            font.pixelSize: 14
                            font.weight: Font.DemiBold
                            font.family: theme.persianFontFamily
                        }

                        Item { Layout.fillWidth: true }

                        Rectangle {
                            width: 24; height: 24; radius: 7
                            color: root.addingPhrase ? theme.fillSelected : (pinBtnA.containsMouse ? theme.hover : "transparent")
                            AtollIcon { anchors.centerIn: parent; name: "plus"; width: 12.5; height: 12.5; color: root.addingPhrase ? theme.accent : theme.textSecondary }
                            MouseArea {
                                id: pinBtnA; anchors.fill: parent; hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    root.addingPhrase = !root.addingPhrase
                                    if (root.addingPhrase) phraseInput.forceActiveFocus()
                                    else phraseInput.focus = false
                                }
                            }
                        }

                        Rectangle {
                            width: 24; height: 24; radius: 7
                            color: root.searchVisible ? theme.fillSelected : (srchBtnA.containsMouse ? theme.hover : "transparent")
                            AtollIcon { anchors.centerIn: parent; name: "search"; width: 12.5; height: 12.5; color: root.searchVisible ? theme.accent : theme.textSecondary }
                            MouseArea {
                                id: srchBtnA; anchors.fill: parent; hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    root.searchVisible = !root.searchVisible
                                    if (root.searchVisible) searchInput.forceActiveFocus()
                                    else { searchInput.text = ""; searchInput.focus = false }
                                }
                            }
                        }

                        Rectangle {
                            width: 24; height: 24; radius: 7
                            color: clrClipA.containsMouse ? Qt.rgba(theme.danger.r, theme.danger.g, theme.danger.b, 0.16) : "transparent"
                            AtollIcon { anchors.centerIn: parent; name: "trash"; width: 12.5; height: 12.5; color: clrClipA.containsMouse ? theme.danger : theme.textTertiary }
                            MouseArea { id: clrClipA; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: clipboardModule.clearNonFavorites() }
                        }
                    }

                    // Complete 6-Filter Pill Strip
                    Flickable {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 23
                        contentWidth: clipFiltersRow.implicitWidth
                        clip: true
                        boundsBehavior: Flickable.StopAtBounds

                        Row {
                            id: clipFiltersRow
                            spacing: 4
                            Repeater {
                                model: [
                                    { id: "all",       label: i18n.s.all },
                                    { id: "favorites", label: i18n.s.favorites },
                                    { id: "link",      label: i18n.s.links },
                                    { id: "code",      label: i18n.s.code },
                                    { id: "color",     label: i18n.s.colors },
                                    { id: "image",     label: i18n.s.images }
                                ]
                                delegate: Rectangle {
                                    readonly property bool act: clipboardModule.clipFilter === modelData.id
                                    height: 22
                                    width: cfTxt.implicitWidth + 13
                                    radius: 7
                                    color: act ? theme.fillSelected : Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.45)
                                    border.width: 1
                                    border.color: act ? theme.accent : theme.hairline
                                    Text {
                                        id: cfTxt
                                        anchors.centerIn: parent
                                        text: modelData.label
                                        color: act ? theme.textPrimary : theme.textTertiary
                                        font.pixelSize: 10
                                        font.weight: act ? Font.DemiBold : Font.Normal
                                        font.family: theme.persianFontFamily
                                    }
                                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: clipboardModule.clipFilter = modelData.id }
                                }
                            }
                        }
                    }

                    // Clipboard Items List
                    ListView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        spacing: 3
                        model: clipboardModule.clips

                        delegate: Rectangle {
                            width: ListView.view.width
                            height: modelData.kind === "image" ? 42 : 32
                            radius: 8
                            color: clipHover.hovered ? theme.hover : Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.30)
                            HoverHandler { id: clipHover }

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 8; anchors.rightMargin: 6
                                spacing: 8

                                Rectangle {
                                    visible: modelData.kind === "color"
                                    width: 15; height: 15; radius: 4
                                    color: modelData.kind === "color" ? modelData.text.trim() : "transparent"
                                    border.width: 1; border.color: theme.outline
                                }

                                Rectangle {
                                    visible: modelData.kind === "image"
                                    Layout.preferredWidth: 38; Layout.preferredHeight: 30
                                    radius: 6; color: theme.surface
                                    RoundedCover { anchors.fill: parent; radius: 6; source: modelData.imageUrl || "" }
                                }

                                Text {
                                    Layout.fillWidth: true
                                    text: modelData.preview
                                    color: modelData.kind === "link" ? theme.accent : theme.textPrimary
                                    font.pixelSize: 12
                                    font.family: modelData.kind === "code" ? "monospace" : theme.persianFontFamily
                                    elide: Text.ElideRight
                                }

                                Text {
                                    visible: modelData.lineCount > 1 && !clipHover.hovered
                                    text: "+" + i18n.digits(String(modelData.lineCount - 1))
                                    color: theme.textTertiary
                                    font.pixelSize: 10
                                }

                                Text {
                                    visible: !clipHover.hovered
                                    text: i18n.digits(modelData.timeText)
                                    color: theme.textTertiary
                                    font.pixelSize: 10
                                }

                                // Favorite Heart / Pin Button
                                Rectangle {
                                    visible: modelData.favorite || clipHover.hovered
                                    width: 20; height: 20; radius: 5
                                    color: favClipA.containsMouse ? theme.fillSelected : "transparent"
                                    AtollIcon {
                                        anchors.centerIn: parent
                                        name: "heart"
                                        filled: modelData.favorite
                                        width: 11; height: 11
                                        color: modelData.favorite ? theme.liked : theme.textTertiary
                                    }
                                    MouseArea { id: favClipA; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: clipboardModule.toggleFavorite(modelData.id) }
                                }

                                Rectangle {
                                    visible: clipHover.hovered
                                    width: 20; height: 20; radius: 5
                                    color: delClipA.containsMouse ? Qt.rgba(theme.danger.r, theme.danger.g, theme.danger.b, 0.18) : "transparent"
                                    AtollIcon { anchors.centerIn: parent; name: "close"; width: 10.5; height: 10.5; color: delClipA.containsMouse ? theme.danger : theme.textTertiary }
                                    MouseArea { id: delClipA; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: clipboardModule.removeClip(modelData.id) }
                                }
                            }

                            MouseArea {
                                anchors.fill: parent
                                z: -1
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
                            text: i18n.s.copyHint
                            color: theme.textTertiary
                            font.pixelSize: 12
                            font.family: theme.persianFontFamily
                        }
                    }
                }
            }

            // =================================================================
            // RIGHT STUDIO CARD: File Drop Shelf & Quick Drag / Open Folder
            // =================================================================
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredWidth: root.narrow ? root.width : root.width * 0.42
                radius: 14
                color: shelfDropArea.containsDrag
                       ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.14)
                       : theme.fill
                border.width: 1
                border.color: shelfDropArea.containsDrag ? theme.accent : theme.hairline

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
                    anchors.margins: 11
                    spacing: 7

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6

                        Text {
                            text: i18n.s.fileTransfer
                            color: theme.textPrimary
                            font.pixelSize: 14
                            font.weight: Font.DemiBold
                            font.family: theme.persianFontFamily
                        }

                        Rectangle {
                            visible: clipboardModule.fileCount > 0
                            Layout.preferredHeight: 18; Layout.preferredWidth: fcTxt.implicitWidth + 10; radius: 6
                            color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.16)
                            Text { id: fcTxt; anchors.centerIn: parent; text: i18n.digits(String(clipboardModule.fileCount)); color: theme.accent; font.pixelSize: 10; font.weight: Font.DemiBold }
                        }

                        Item { Layout.fillWidth: true }

                        Rectangle {
                            visible: clipboardModule.fileCount > 0
                            Layout.preferredHeight: 22; Layout.preferredWidth: drgAllLbl.implicitWidth + 12; radius: 6
                            color: theme.surface
                            border.width: 1; border.color: theme.hairline
                            Text { id: drgAllLbl; anchors.centerIn: parent; text: i18n.s.dragAll; color: theme.textSecondary; font.pixelSize: 10; font.family: theme.persianFontFamily }
                            MouseArea { anchors.fill: parent; cursorShape: Qt.OpenHandCursor; onPressed: clipboardModule.startDragAllFiles() }
                        }

                        Rectangle {
                            visible: clipboardModule.fileCount > 0
                            Layout.preferredWidth: 22; Layout.preferredHeight: 22; radius: 6
                            color: clrFilesA.containsMouse ? Qt.rgba(theme.danger.r, theme.danger.g, theme.danger.b, 0.16) : "transparent"
                            AtollIcon { anchors.centerIn: parent; name: "trash"; width: 12; height: 12; color: clrFilesA.containsMouse ? theme.danger : theme.textTertiary }
                            MouseArea { id: clrFilesA; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: clipboardModule.clearFiles() }
                        }
                    }

                    // File Category Filter Strip
                    Flickable {
                        visible: clipboardModule.fileCount > 0
                        Layout.fillWidth: true
                        Layout.preferredHeight: 22
                        contentWidth: fileFilterRow.implicitWidth
                        clip: true
                        boundsBehavior: Flickable.StopAtBounds

                        Row {
                            id: fileFilterRow
                            spacing: 4
                            Repeater {
                                model: [
                                    { id: "all",      label: i18n.s.all },
                                    { id: "images",   label: i18n.s.images },
                                    { id: "docs",     label: i18n.s.docs },
                                    { id: "archives", label: i18n.s.archives },
                                    { id: "code",     label: i18n.s.code }
                                ]
                                delegate: Rectangle {
                                    readonly property bool act: clipboardModule.fileFilter === modelData.id
                                    height: 21; width: ffTxt.implicitWidth + 12; radius: 6
                                    color: act ? theme.fillSelected : Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.45)
                                    border.width: 1; border.color: act ? theme.accent : theme.hairline
                                    Text {
                                        id: ffTxt; anchors.centerIn: parent
                                        text: modelData.label
                                        color: act ? theme.textPrimary : theme.textTertiary
                                        font.pixelSize: 10; font.weight: act ? Font.DemiBold : Font.Normal
                                        font.family: theme.persianFontFamily
                                    }
                                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: clipboardModule.fileFilter = modelData.id }
                                }
                            }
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
                            height: 40; radius: 9
                            color: fileHover.hovered ? theme.hover : Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.32)
                            HoverHandler { id: fileHover }

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 7; anchors.rightMargin: 6
                                spacing: 8

                                // Drag Out Thumbnail / Icon
                                Rectangle {
                                    width: 28; height: 28; radius: 7
                                    color: theme.surface; clip: true
                                    border.width: 1; border.color: theme.hairline
                                    Image { visible: modelData.isImage; anchors.fill: parent; source: modelData.thumbnailUrl || ""; fillMode: Image.PreserveAspectCrop }
                                    AtollIcon { visible: !modelData.isImage; anchors.centerIn: parent; width: 14; height: 14; name: modelData.isDir ? "folder" : "file"; color: modelData.isDir ? theme.caution : theme.accent }
                                    MouseArea { anchors.fill: parent; cursorShape: Qt.OpenHandCursor; onPressed: clipboardModule.startDragFile(modelData.id) }
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 1
                                    Text {
                                        text: modelData.fileName
                                        color: modelData.exists ? theme.textPrimary : theme.danger
                                        font.pixelSize: 12
                                        font.weight: Font.Medium
                                        elide: Text.ElideMiddle
                                        Layout.fillWidth: true
                                    }
                                    Text {
                                        text: modelData.exists ? i18n.digits(modelData.sizeText) : i18n.s.missingFile
                                        color: modelData.exists ? theme.textTertiary : theme.danger
                                        font.pixelSize: 10
                                        font.family: theme.persianFontFamily
                                    }
                                }

                                // Open Containing Folder
                                Rectangle {
                                    visible: fileHover.hovered && modelData.exists
                                    width: 20; height: 20; radius: 5
                                    color: fldA.containsMouse ? theme.fillSelected : "transparent"
                                    AtollIcon { anchors.centerIn: parent; name: "folder"; width: 11; height: 11; color: theme.textSecondary }
                                    MouseArea { id: fldA; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: clipboardModule.showInFolder(modelData.id) }
                                }

                                Rectangle {
                                    visible: fileHover.hovered
                                    width: 20; height: 20; radius: 5
                                    color: rmFileA.containsMouse ? Qt.rgba(theme.danger.r, theme.danger.g, theme.danger.b, 0.18) : "transparent"
                                    AtollIcon { anchors.centerIn: parent; name: "close"; width: 10.5; height: 10.5; color: rmFileA.containsMouse ? theme.danger : theme.textTertiary }
                                    MouseArea { id: rmFileA; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: clipboardModule.removeFile(modelData.id) }
                                }
                            }

                            MouseArea {
                                anchors.fill: parent
                                z: -1
                                cursorShape: Qt.PointingHandCursor
                                onClicked: clipboardModule.copyFileToClipboard(modelData.id)
                                onDoubleClicked: clipboardModule.openFile(modelData.id)
                            }
                        }

                        // Empty Drop Zone
                        Column {
                            anchors.centerIn: parent
                            spacing: 6
                            visible: clipboardModule.fileCount === 0
                            AtollIcon { anchors.horizontalCenter: parent.horizontalCenter; name: "folder"; width: 24; height: 24; color: theme.textTertiary }
                            Text { anchors.horizontalCenter: parent.horizontalCenter; text: i18n.s.dropFilesHint; color: theme.textSecondary; font.pixelSize: 12; font.weight: Font.Medium; font.family: theme.persianFontFamily }
                            Text { anchors.horizontalCenter: parent.horizontalCenter; text: i18n.s.dropFilesSub; color: theme.textTertiary; font.pixelSize: 10; font.family: theme.persianFontFamily }
                        }
                    }
                }
            }
            }
        }
    }
}
