import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../components"

Item {
    id: root

    // Keep spatial media coordinates strictly consistent across EN & FA
    LayoutMirroring.enabled: false
    LayoutMirroring.childrenInherit: false

    property string viewMode: "player"   // player | queue | lyrics | library
    property string sideMode: "queue"    // queue | lyrics
    property bool showRemaining: false
    property bool showSleepMenu: false
    property bool showOutputMenu: false
    property string playlistPickerTrackId: ""

    readonly property bool wideLayout: width >= 600
    readonly property bool compactToolbar: width < 530
    onWideLayoutChanged: {
        if (wideLayout && viewMode === "queue") {
            sideMode = "queue"
            viewMode = "player"
        }
    }
    readonly property color accentTint: theme.accent

    function dg(val) {
        void(i18n.isPersian); void(i18n.persianDigits)
        return i18n.digits(val)
    }

    function formatSec(sec) {
        const total = Math.max(0, Math.floor(sec || 0))
        const hrs = Math.floor(total / 3600)
        const mins = Math.floor((total % 3600) / 60)
        const s = total % 60
        const pad = (n) => (n < 10 ? "0" + n : String(n))
        const raw = hrs > 0 ? (hrs + ":" + pad(mins) + ":" + pad(s)) : (mins + ":" + pad(s))
        return root.dg(raw)
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 8

        // =====================================================================
        // TOP STUDIO TOOLBAR: Source Switcher | Mode Tabs | Sleep | Output
        // =====================================================================
        RowLayout {
            Layout.fillWidth: true
            spacing: 6

            // Active Player Source Pills (MPD, MPRIS players, Local Music)
            Flickable {
                id: srcFlick
                Layout.fillWidth: true
                Layout.preferredHeight: 26
                contentWidth: sourcesRow.implicitWidth
                contentHeight: height
                clip: true
                boundsBehavior: Flickable.StopAtBounds

                Row {
                    id: sourcesRow
                    height: srcFlick.height
                    spacing: 5

                    Repeater {
                        model: mediaModule.availablePlayers
                        delegate: Rectangle {
                            height: 26
                            width: spInner.implicitWidth + 16
                            radius: 9
                            color: modelData.active
                                   ? Qt.rgba(root.accentTint.r, root.accentTint.g, root.accentTint.b, 0.18)
                                   : (spArea.containsMouse ? theme.hover : theme.fill)
                            border.width: 1
                            border.color: modelData.active
                                          ? Qt.rgba(root.accentTint.r, root.accentTint.g, root.accentTint.b, 0.45)
                                          : theme.hairline

                            Row {
                                id: spInner
                                anchors.centerIn: parent
                                spacing: 5

                                Rectangle {
                                    width: 6; height: 6; radius: 3
                                    anchors.verticalCenter: parent.verticalCenter
                                    color: modelData.playing ? theme.success : (modelData.active ? root.accentTint : theme.textTertiary)
                                    opacity: modelData.playing ? 1.0 : 0.55
                                }

                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: modelData.playerName
                                    color: modelData.active ? theme.textPrimary : theme.textSecondary
                                    font.pixelSize: 11
                                    font.weight: modelData.active ? Font.DemiBold : Font.Normal
                                    font.family: theme.persianFontFamily
                                }
                            }

                            MouseArea {
                                id: spArea
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    mediaModule.selectPlayer(modelData.playerId)
                                    if (modelData.playerId === "local" && !localMusicModule.hasCurrentTrack && localMusicModule.hasLibrary)
                                        root.viewMode = "library"
                                }
                            }
                        }
                    }

                    // Pin active source button
                    Rectangle {
                        visible: mediaModule.availablePlayers.length > 1 && mediaModule.hasActivePlayer
                        width: 26; height: 26; radius: 8
                        color: mediaModule.pinnedPlayerId === mediaModule.playerId
                               ? Qt.rgba(root.accentTint.r, root.accentTint.g, root.accentTint.b, 0.20)
                               : (pinA.containsMouse ? theme.hover : theme.fill)
                        border.width: 1
                        border.color: mediaModule.pinnedPlayerId === mediaModule.playerId ? root.accentTint : theme.hairline
                        AtollIcon {
                            anchors.centerIn: parent; width: 12; height: 12; name: "pin"
                            color: mediaModule.pinnedPlayerId === mediaModule.playerId ? root.accentTint : theme.textTertiary
                        }
                        MouseArea { id: pinA; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: mediaModule.togglePinCurrentPlayer() }
                    }

                    // Quick 1-click Import ~/Music or + Add Folder when local library is empty
                    Rectangle {
                        visible: !localMusicModule.hasLibrary && !root.compactToolbar
                        height: 26
                        width: quickImportLbl.implicitWidth + 16
                        radius: 9
                        color: qiA.containsMouse ? theme.hover : theme.fill
                        border.width: 1
                        border.color: theme.hairline
                        Text {
                            id: quickImportLbl
                            anchors.centerIn: parent
                            text: localMusicModule.hasDefaultMusicDir ? ("+ " + i18n.s.importMusicDir) : i18n.s.addFolder
                            color: theme.accent
                            font.pixelSize: 10
                            font.weight: Font.Medium
                            font.family: theme.persianFontFamily
                        }
                        MouseArea {
                            id: qiA; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                if (localMusicModule.hasDefaultMusicDir)
                                    localMusicModule.addDefaultMusicFolder()
                                else
                                    localMusicModule.addFolderDialog()
                            }
                        }
                    }
                }
            }

            // Segmented View Switcher: Player | (Queue when narrow) | Lyrics | Library
            Rectangle {
                Layout.preferredHeight: 26
                Layout.preferredWidth: modeRow.implicitWidth + 6
                radius: 9
                color: theme.switchFill
                border.width: 1
                border.color: theme.hairline

                Row {
                    id: modeRow
                    anchors.centerIn: parent
                    spacing: 2

                    Repeater {
                        model: root.wideLayout
                            ? [
                                { id: "player",  icon: "media",   lbl: i18n.s.nowPlaying, dot: false },
                                { id: "lyrics",  icon: "lyrics",  lbl: i18n.s.lyrics,     dot: mediaModule.hasLyrics },
                                { id: "library", icon: "library", lbl: i18n.s.library,    dot: false }
                              ]
                            : [
                                { id: "player",  icon: "media",   lbl: i18n.s.nowPlaying, dot: false },
                                { id: "queue",   icon: "queue",   lbl: i18n.s.queue,      dot: mediaModule.activeQueueCount > 0 },
                                { id: "lyrics",  icon: "lyrics",  lbl: i18n.s.lyrics,     dot: mediaModule.hasLyrics },
                                { id: "library", icon: "library", lbl: i18n.s.library,    dot: false }
                              ]
                        delegate: Rectangle {
                            readonly property bool active: root.viewMode === modelData.id
                            readonly property bool showTabText: active || !root.compactToolbar
                            height: 22
                            width: showTabText ? (vmInner.implicitWidth + 14) : 28
                            radius: 7
                            color: active ? theme.fillSelected : (vmA.containsMouse ? theme.hover : "transparent")

                            Row {
                                id: vmInner
                                anchors.centerIn: parent
                                spacing: 4
                                AtollIcon {
                                    width: 12; height: 12; name: modelData.icon
                                    color: active ? root.accentTint : theme.textSecondary
                                    anchors.verticalCenter: parent.verticalCenter
                                }
                                Text {
                                    visible: showTabText
                                    text: modelData.lbl
                                    color: active ? theme.textPrimary : theme.textSecondary
                                    font.pixelSize: 10
                                    font.weight: active ? Font.DemiBold : Font.Normal
                                    font.family: theme.persianFontFamily
                                    anchors.verticalCenter: parent.verticalCenter
                                }
                                Rectangle {
                                    visible: modelData.dot && !active && showTabText
                                    width: 4.5; height: 4.5; radius: 2.25
                                    color: root.accentTint
                                    anchors.verticalCenter: parent.verticalCenter
                                }
                            }
                            MouseArea {
                                id: vmA; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    root.showSleepMenu = false
                                    root.showOutputMenu = false
                                    root.viewMode = modelData.id
                                }
                            }
                        }
                    }
                }
            }

            // Sleep Timer Button
            Rectangle {
                Layout.preferredHeight: 26
                Layout.preferredWidth: localMusicModule.sleepActive ? (slpRow.implicitWidth + 14) : 28
                radius: 8
                color: localMusicModule.sleepActive
                       ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.22)
                       : (root.showSleepMenu ? theme.fillSelected : (slpA.containsMouse ? theme.hover : theme.fill))
                border.width: 1
                border.color: localMusicModule.sleepActive ? theme.accent : theme.hairline

                Row {
                    id: slpRow; anchors.centerIn: parent; spacing: 4
                    AtollIcon {
                        name: "timer"; width: 13; height: 13
                        color: localMusicModule.sleepActive ? theme.accent : theme.textSecondary
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    Text {
                        visible: localMusicModule.sleepActive
                        text: root.dg(localMusicModule.sleepRemainingText)
                        color: theme.accent; font.pixelSize: 10; font.weight: Font.DemiBold; font.family: theme.fontFamily
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }
                MouseArea {
                    id: slpA; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                    onClicked: { root.showSleepMenu = !root.showSleepMenu; root.showOutputMenu = false }
                }
            }

            // Audio Output Switcher Button
            Rectangle {
                Layout.preferredHeight: 26
                Layout.preferredWidth: 28
                radius: 8
                color: root.showOutputMenu ? theme.fillSelected : (outA.containsMouse ? theme.hover : theme.fill)
                border.width: 1; border.color: root.showOutputMenu ? theme.accent : theme.hairline
                AtollIcon {
                    anchors.centerIn: parent; name: "headset"; width: 13; height: 13
                    color: root.showOutputMenu ? theme.accent : theme.textSecondary
                }
                MouseArea {
                    id: outA; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        localMusicModule.refreshAudioOutputs()
                        root.showOutputMenu = !root.showOutputMenu
                        root.showSleepMenu = false
                    }
                }
            }
        }

        // Inline Sleep Timer Drawer
        Rectangle {
            visible: root.showSleepMenu
            Layout.fillWidth: true; height: 34; radius: 10
            color: theme.fill; border.width: 1; border.color: theme.outline
            Flickable {
                anchors.fill: parent; anchors.leftMargin: 8; anchors.rightMargin: 8
                contentWidth: slpItems.implicitWidth; contentHeight: height; clip: true
                Row {
                    id: slpItems; anchors.verticalCenter: parent.verticalCenter; spacing: 5
                    Text {
                        text: i18n.s.sleepTimer + ":"
                        color: theme.textSecondary; font.pixelSize: 10; font.family: theme.persianFontFamily
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    Rectangle {
                        visible: localMusicModule.sleepActive
                        height: 22; width: cslpTxt.implicitWidth + 12; radius: 6; color: Qt.rgba(theme.danger.r, theme.danger.g, theme.danger.b, 0.22)
                        Text { id: cslpTxt; anchors.centerIn: parent; text: i18n.s.cancelTimer; color: theme.danger; font.pixelSize: 10; font.family: theme.persianFontFamily }
                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: { localMusicModule.cancelSleep(); root.showSleepMenu = false } }
                    }
                    Repeater {
                        model: [5, 10, 15, 20, 30, 45, 60, 90]
                        delegate: Rectangle {
                            height: 22; width: mTxt.implicitWidth + 12; radius: 6; color: theme.fillSelected
                            Text { id: mTxt; anchors.centerIn: parent; text: root.dg(String(modelData)) + " " + i18n.s.minShort; color: theme.textPrimary; font.pixelSize: 10; font.family: theme.persianFontFamily }
                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: { localMusicModule.startSleepMinutes(modelData); root.showSleepMenu = false } }
                        }
                    }
                    Repeater {
                        model: mediaModule.isLocalActive ? [
                            { id: "Track", lbl: i18n.s.endOfTrack },
                            { id: "Album", lbl: i18n.s.endOfAlbum },
                            { id: "Queue", lbl: i18n.s.endOfQueue }
                        ] : []
                        delegate: Rectangle {
                            height: 22; width: emTxt.implicitWidth + 12; radius: 6
                            color: localMusicModule.sleepMode === modelData.id ? theme.accent : theme.fillSelected
                            Text { id: emTxt; anchors.centerIn: parent; text: modelData.lbl; color: localMusicModule.sleepMode === modelData.id ? theme.onAccent : theme.textPrimary; font.pixelSize: 10; font.family: theme.persianFontFamily }
                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: { localMusicModule.startSleepMode(modelData.id); root.showSleepMenu = false } }
                        }
                    }
                }
            }
        }

        // Inline Audio Output Device Switcher Drawer
        Rectangle {
            visible: root.showOutputMenu
            Layout.fillWidth: true; height: 34; radius: 10
            color: theme.fill; border.width: 1; border.color: theme.outline
            Flickable {
                anchors.fill: parent; anchors.leftMargin: 8; anchors.rightMargin: 8
                contentWidth: outItems.implicitWidth; contentHeight: height; clip: true
                Row {
                    id: outItems; anchors.verticalCenter: parent.verticalCenter; spacing: 6
                    Text {
                        text: i18n.s.audioOutput + ":"
                        color: theme.textSecondary; font.pixelSize: 10; font.family: theme.persianFontFamily
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    Repeater {
                        model: localMusicModule.audioOutputs
                        delegate: Rectangle {
                            height: 22; width: Math.min(220, aoTxt.implicitWidth + 18); radius: 6
                            color: modelData.active ? theme.accent : theme.fillSelected
                            Text {
                                id: aoTxt; anchors.centerIn: parent; width: Math.min(implicitWidth, parent.width - 12)
                                text: modelData.name; elide: Text.ElideRight
                                color: modelData.active ? theme.onAccent : theme.textPrimary
                                font.pixelSize: 10; font.weight: modelData.active ? Font.DemiBold : Font.Normal
                                font.family: theme.fontFamily
                            }
                            MouseArea {
                                anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                                onClicked: { localMusicModule.selectAudioOutput(modelData.id); root.showOutputMenu = false }
                            }
                        }
                    }
                }
            }
        }

        // =====================================================================
        // VIEW 1: FLAGSHIP TWO-ZONE NOW PLAYING STUDIO (Responsive Wide & Compact)
        // =====================================================================
        Item {
            visible: root.viewMode === "player" || root.viewMode === "queue"
            Layout.fillWidth: true
            Layout.fillHeight: true

            // Empty State Card (when nothing is playing anywhere)
            Rectangle {
                visible: !mediaModule.hasActivePlayer
                anchors.fill: parent
                radius: 14
                color: theme.fill
                border.width: 1
                border.color: theme.hairline

                Column {
                    anchors.centerIn: parent
                    spacing: 10

                    Rectangle {
                        width: 56; height: 56; radius: 18
                        anchors.horizontalCenter: parent.horizontalCenter
                        color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.14)
                        border.width: 1; border.color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.3)
                        AtollIcon { anchors.centerIn: parent; name: "media"; width: 26; height: 26; color: theme.accent }
                    }
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: i18n.s.nothingPlaying
                        color: theme.textPrimary; font.pixelSize: 15; font.weight: Font.DemiBold; font.family: theme.persianFontFamily
                    }
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: i18n.s.nothingPlayingSub
                        color: theme.textTertiary; font.pixelSize: 11; font.family: theme.persianFontFamily
                    }
                    Row {
                        anchors.horizontalCenter: parent.horizontalCenter
                        spacing: 8
                        Rectangle {
                            visible: localMusicModule.hasLibrary
                            height: 30; width: openLibTxt.implicitWidth + 24; radius: 15; color: theme.accent
                            Text { id: openLibTxt; anchors.centerIn: parent; text: i18n.s.library; color: theme.onAccent; font.pixelSize: 11; font.weight: Font.DemiBold; font.family: theme.persianFontFamily }
                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: root.viewMode = "library" }
                        }
                        Rectangle {
                            visible: !localMusicModule.hasLibrary && localMusicModule.hasDefaultMusicDir
                            height: 30; width: impDefTxt.implicitWidth + 24; radius: 15; color: theme.accent
                            Text { id: impDefTxt; anchors.centerIn: parent; text: i18n.s.importMusicDir; color: theme.onAccent; font.pixelSize: 11; font.weight: Font.DemiBold; font.family: theme.persianFontFamily }
                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: { localMusicModule.addDefaultMusicFolder(); root.viewMode = "library" } }
                        }
                        Rectangle {
                            height: 30; width: addFldTxt.implicitWidth + 22; radius: 15
                            color: localMusicModule.hasLibrary || localMusicModule.hasDefaultMusicDir ? theme.fillSelected : theme.accent
                            Text {
                                id: addFldTxt; anchors.centerIn: parent; text: i18n.s.addFolder
                                color: localMusicModule.hasLibrary || localMusicModule.hasDefaultMusicDir ? theme.textPrimary : theme.onAccent
                                font.pixelSize: 11; font.weight: Font.DemiBold; font.family: theme.persianFontFamily
                            }
                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: localMusicModule.addFolderDialog() }
                        }
                    }
                }
            }

            // Active Two-Column Studio Layout (Left Hero Deck + Right Up-Next / Lyrics Companion)
            RowLayout {
                visible: mediaModule.hasActivePlayer
                anchors.fill: parent
                spacing: 12

                // -------------------------------------------------------------
                // LEFT: HERO PLAYER DECK CARD
                // -------------------------------------------------------------
                Rectangle {
                    id: heroCard
                    visible: root.wideLayout || root.viewMode === "player"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    radius: 14
                    color: theme.fill
                    border.width: 1
                    border.color: theme.hairline

                    readonly property int responsiveCoverSize: Math.round(
                        Math.max(76, Math.min(134, Math.min(height - 102, width * 0.30))))
                    readonly property bool tightDeck: width < 400 || height < 210

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: heroCard.tightDeck ? 10 : 14
                        spacing: heroCard.tightDeck ? 8 : 12

                        // Top Row: Responsive Album Cover Squircle + Track Metadata
                        RowLayout {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            spacing: heroCard.tightDeck ? 10 : 14

                            // Clean Album Art Squircle
                            Item {
                                Layout.preferredWidth: heroCard.responsiveCoverSize
                                Layout.preferredHeight: heroCard.responsiveCoverSize
                                Layout.alignment: Qt.AlignVCenter

                                Rectangle {
                                    id: coverFrame
                                    anchors.fill: parent
                                    radius: 14
                                    color: theme.inputBg
                                    border.width: 1
                                    border.color: mediaModule.playing
                                                  ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.45)
                                                  : theme.outline

                                    RoundedCover {
                                        id: heroCoverImg
                                        anchors.fill: parent
                                        anchors.margins: 1
                                        radius: 13
                                        source: mediaModule.artUrl
                                    }

                                    // Stylish Vinyl / Disc Fallback when cover art is absent
                                    Item {
                                        anchors.fill: parent
                                        visible: heroCoverImg.status !== Image.Ready

                                        Rectangle {
                                            anchors.fill: parent
                                            anchors.margins: 1
                                            radius: 13
                                            gradient: Gradient {
                                                GradientStop { position: 0.0; color: Qt.rgba(root.accentTint.r, root.accentTint.g, root.accentTint.b, 0.25) }
                                                GradientStop { position: 1.0; color: theme.inputBg }
                                            }
                                        }
                                        Rectangle {
                                            anchors.centerIn: parent
                                            width: 68; height: 68; radius: 34
                                            color: Qt.rgba(0, 0, 0, 0.28)
                                            border.width: 1
                                            border.color: Qt.rgba(root.accentTint.r, root.accentTint.g, root.accentTint.b, 0.38)
                                            AtollIcon {
                                                anchors.centerIn: parent
                                                width: 26; height: 26
                                                name: "media"
                                                color: root.accentTint
                                            }
                                        }
                                    }

                                    MouseArea {
                                        anchors.fill: parent
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: {
                                            mediaModule.equalizerMode = (mediaModule.equalizerMode === "reactive" ? "spectrum" : "reactive")
                                        }
                                    }
                                }
                            }

                            // Adjacent Track Metadata, Quality Badge, Waveform & Live Lyric Pill
                            ColumnLayout {
                                Layout.fillWidth: true
                                Layout.alignment: Qt.AlignVCenter
                                spacing: 5

                                // Badges + Equalizer + Heart Row
                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 6

                                    // Source chip
                                    Rectangle {
                                        Layout.preferredHeight: 19
                                        Layout.preferredWidth: srcTagTxt.implicitWidth + 12
                                        radius: 6
                                        color: Qt.rgba(root.accentTint.r, root.accentTint.g, root.accentTint.b, 0.16)
                                        Text {
                                            id: srcTagTxt
                                            anchors.centerIn: parent
                                            text: mediaModule.playerName
                                            color: root.accentTint
                                            font.pixelSize: 10
                                            font.weight: Font.DemiBold
                                            font.family: theme.persianFontFamily
                                        }
                                    }

                                    // Audio quality badge (e.g. "320 kbps · 44.1 kHz" or "FLAC")
                                    Rectangle {
                                        visible: mediaModule.qualityText.length > 0
                                        Layout.preferredHeight: 19
                                        Layout.preferredWidth: qualTxt.implicitWidth + 10
                                        radius: 6
                                        color: theme.switchFill
                                        border.width: 1
                                        border.color: theme.hairline
                                        Text {
                                            id: qualTxt
                                            anchors.centerIn: parent
                                            text: mediaModule.qualityText
                                            color: theme.textTertiary
                                            font.pixelSize: 9
                                            font.family: theme.fontFamily
                                        }
                                    }

                                    Item { Layout.fillWidth: true }

                                    // 6-bar Live Waveform Visualizer
                                    Row {
                                        spacing: 2.2
                                        height: 15
                                        Repeater {
                                            model: 6
                                            Rectangle {
                                                width: 2.6; radius: 1.3
                                                anchors.verticalCenter: parent.verticalCenter
                                                color: root.accentTint
                                                height: {
                                                    if (!mediaModule.playing) return 3.5
                                                    const bars = mediaModule.equalizerBars
                                                    return (bars && bars.length > index) ? Math.max(3.5, Math.round(bars[index] * 15)) : 4
                                                }
                                                Behavior on height { enabled: settings.animationsEnabled; NumberAnimation { duration: 90 } }
                                            }
                                        }
                                    }

                                    // Favorite Heart Button (Local Music)
                                    Rectangle {
                                        visible: mediaModule.isLocalActive
                                        width: 24; height: 24; radius: 12
                                        color: hrtA.containsMouse ? theme.hover : "transparent"
                                        AtollIcon {
                                            anchors.centerIn: parent; width: 14; height: 14
                                            name: "heart"; filled: mediaModule.liked
                                            color: mediaModule.liked ? theme.liked : theme.textSecondary
                                        }
                                        MouseArea { id: hrtA; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: mediaModule.toggleLike() }
                                    }
                                }

                                // Track Title
                                Text {
                                    Layout.fillWidth: true
                                    text: mediaModule.title.length > 0 ? mediaModule.title : mediaModule.playerName
                                    color: theme.textPrimary
                                    font.pixelSize: heroCard.tightDeck ? 15 : 17
                                    font.weight: Font.DemiBold
                                    font.family: theme.persianFontFamily
                                    elide: Text.ElideRight
                                    maximumLineCount: 1
                                }

                                // Artist · Album
                                Text {
                                    Layout.fillWidth: true
                                    text: mediaModule.artist + (mediaModule.album.length > 0 && mediaModule.album !== mediaModule.title ? ("  ·  " + mediaModule.album) : "")
                                    color: theme.textSecondary
                                    font.pixelSize: 12
                                    font.family: theme.persianFontFamily
                                    elide: Text.ElideRight
                                    maximumLineCount: 1
                                }

                                // Inline Live Lyric Pill (click to open full Karaoke Lyrics)
                                Rectangle {
                                    visible: mediaModule.title.length > 0 && (mediaModule.currentLyric.length > 0 || mediaModule.nextLyric.length > 0)
                                    Layout.fillWidth: true
                                    height: 24
                                    radius: 8
                                    color: lyrPillA.containsMouse ? theme.hover : Qt.rgba(root.accentTint.r, root.accentTint.g, root.accentTint.b, 0.09)
                                    border.width: 1
                                    border.color: Qt.rgba(root.accentTint.r, root.accentTint.g, root.accentTint.b, 0.22)

                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.leftMargin: 8
                                        anchors.rightMargin: 8
                                        spacing: 6

                                        AtollIcon { name: "lyrics"; width: 11; height: 11; color: root.accentTint }
                                        Text {
                                            Layout.fillWidth: true
                                            text: mediaModule.currentLyric.length > 0 ? mediaModule.currentLyric : mediaModule.nextLyric
                                            color: mediaModule.currentLyric.length > 0 ? theme.textPrimary : theme.textSecondary
                                            font.pixelSize: 11
                                            font.family: theme.persianFontFamily
                                            elide: Text.ElideRight
                                        }
                                    }

                                    MouseArea {
                                        id: lyrPillA
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: root.viewMode = "lyrics"
                                    }
                                }
                            }
                        }

                        // Scrubbing Seek Slider + Elapsed / Total Duration
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 3

                            AtollSlider {
                                id: seekSlider
                                Layout.fillWidth: true
                                Layout.preferredHeight: 16
                                from: 0.0
                                to: Math.max(1.0, mediaModule.durationSec)
                                value: mediaModule.positionSec
                                interactive: mediaModule.canSeek && mediaModule.durationSec > 0
                                liveUpdate: false
                                railHeight: 5
                                activeRailHeight: 7
                                accentColor: root.accentTint
                                trackColor: theme.seekRail
                                onMoved: (val) => mediaModule.seekTo(val)
                            }

                            RowLayout {
                                Layout.fillWidth: true

                                Text {
                                    text: seekSlider.dragging
                                          ? root.formatSec(seekSlider.dragValue)
                                          : root.dg(mediaModule.positionText)
                                    color: seekSlider.dragging ? root.accentTint : theme.textTertiary
                                    font.pixelSize: 11
                                    font.weight: seekSlider.dragging ? Font.DemiBold : Font.Normal
                                    font.family: theme.fontFamily
                                }

                                Item { Layout.fillWidth: true }

                                Text {
                                    text: root.showRemaining
                                          ? root.dg(mediaModule.remainingText)
                                          : root.dg(mediaModule.durationText)
                                    color: theme.textTertiary
                                    font.pixelSize: 11
                                    font.family: theme.fontFamily

                                    MouseArea {
                                        anchors.fill: parent
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: root.showRemaining = !root.showRemaining
                                    }
                                }
                            }
                        }

                                // Bottom Tactile Transport & Volume Deck (clean grounded bar)
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 48
                            radius: 11
                            color: Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.45)
                            border.width: 1
                            border.color: theme.hairline

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 8
                                anchors.rightMargin: 10
                                spacing: 8

                            // Shuffle & Repeat Pills
                            Row {
                                spacing: 4
                                Rectangle {
                                    width: 30; height: 30; radius: 9
                                    color: mediaModule.shuffle
                                           ? Qt.rgba(root.accentTint.r, root.accentTint.g, root.accentTint.b, 0.20)
                                           : (shA.containsMouse ? theme.hover : "transparent")
                                    border.width: mediaModule.shuffle ? 1 : 0
                                    border.color: Qt.rgba(root.accentTint.r, root.accentTint.g, root.accentTint.b, 0.45)
                                    AtollIcon {
                                        anchors.centerIn: parent; width: 14; height: 14; name: "shuffle"
                                        color: mediaModule.shuffle ? root.accentTint : theme.textSecondary
                                    }
                                    MouseArea { id: shA; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: mediaModule.toggleShuffle() }
                                }

                                Rectangle {
                                    width: 30; height: 30; radius: 9
                                    color: mediaModule.loopStatus !== "None"
                                           ? Qt.rgba(root.accentTint.r, root.accentTint.g, root.accentTint.b, 0.20)
                                           : (rpA.containsMouse ? theme.hover : "transparent")
                                    border.width: mediaModule.loopStatus !== "None" ? 1 : 0
                                    border.color: Qt.rgba(root.accentTint.r, root.accentTint.g, root.accentTint.b, 0.45)
                                    AtollIcon {
                                        anchors.centerIn: parent; width: 14; height: 14
                                        name: mediaModule.loopStatus === "Track" ? "repeat-1" : "repeat"
                                        color: mediaModule.loopStatus !== "None" ? root.accentTint : theme.textSecondary
                                    }
                                    MouseArea { id: rpA; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: mediaModule.cycleLoop() }
                                }
                            }

                            Item { Layout.fillWidth: true }

                            // Center Transport Cluster: Prev | Hero Play/Pause | Next
                            Row {
                                spacing: 10

                                Rectangle {
                                    width: 34; height: 34; radius: 17
                                    anchors.verticalCenter: parent.verticalCenter
                                    color: prA.containsMouse ? theme.fillSelected : theme.switchFill
                                    border.width: 1; border.color: theme.hairline
                                    AtollIcon { anchors.centerIn: parent; width: 15; height: 15; name: "prev"; color: theme.textPrimary }
                                    MouseArea { id: prA; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: mediaModule.previousTrack() }
                                }

                                Rectangle {
                                    width: 42; height: 42; radius: 21
                                    anchors.verticalCenter: parent.verticalCenter
                                    color: plA.pressed ? Qt.darker(root.accentTint, 1.15)
                                                       : (plA.containsMouse ? Qt.lighter(root.accentTint, 1.08) : root.accentTint)
                                    AtollIcon {
                                        anchors.centerIn: parent
                                        width: 18; height: 18
                                        name: mediaModule.playing ? "pause" : "play"
                                        color: "#11111B"
                                    }
                                    MouseArea { id: plA; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: mediaModule.playPause() }
                                }

                                Rectangle {
                                    width: 34; height: 34; radius: 17
                                    anchors.verticalCenter: parent.verticalCenter
                                    color: nxA.containsMouse ? theme.fillSelected : theme.switchFill
                                    border.width: 1; border.color: theme.hairline
                                    AtollIcon { anchors.centerIn: parent; width: 15; height: 15; name: "next"; color: theme.textPrimary }
                                    MouseArea { id: nxA; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: mediaModule.nextTrack() }
                                }
                            }

                            Item { Layout.fillWidth: true }

                            // Volume Mute + Fluid Responsive Volume Slider
                            RowLayout {
                                spacing: 5
                                Rectangle {
                                    width: 26; height: 26; radius: 8
                                    color: muteA.containsMouse ? theme.hover : "transparent"
                                    AtollIcon {
                                        anchors.centerIn: parent; width: 14; height: 14
                                        name: mediaModule.muted ? "volume-mute" : (mediaModule.volume < 0.45 ? "volume-low" : "volume")
                                        color: mediaModule.muted ? theme.danger : theme.textSecondary
                                    }
                                    MouseArea { id: muteA; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: mediaModule.toggleMute() }
                                }

                                AtollSlider {
                                    Layout.fillWidth: true
                                    Layout.minimumWidth: 42
                                    Layout.preferredWidth: 74
                                    Layout.maximumWidth: 96
                                    Layout.preferredHeight: 16
                                    from: 0.0; to: 1.0
                                    value: mediaModule.volume
                                    liveUpdate: true
                                    wheelEnabled: true
                                    wheelStep: 0.05
                                    railHeight: 4
                                    activeRailHeight: 5.5
                                    accentColor: root.accentTint
                                    onMoved: (v) => mediaModule.setVolume(v)
                                }

                                Text {
                                    visible: !heroCard.tightDeck
                                    text: root.dg(Math.round(mediaModule.volume * 100) + "%")
                                    color: theme.textTertiary
                                    font.pixelSize: 10
                                    font.family: theme.fontFamily
                                    Layout.preferredWidth: 28
                                    horizontalAlignment: Text.AlignRight
                                }
                            }
                            }
                        }
                    }
                }

                // -------------------------------------------------------------
                // RIGHT: COMPANION UP-NEXT QUEUE & LIVE LYRICS SIDE CARD
                // (Works natively with BOTH MPD's live queue AND Local Music;
                //  side-by-side in wide mode, full-width tab in compact mode!)
                // -------------------------------------------------------------
                Rectangle {
                    visible: root.wideLayout || root.viewMode === "queue"
                    Layout.fillWidth: !root.wideLayout
                    Layout.preferredWidth: root.wideLayout ? Math.min(270, Math.max(210, Math.round(root.width * 0.34))) : root.width
                    Layout.fillHeight: true
                    radius: 14
                    color: theme.fill
                    border.width: 1
                    border.color: theme.hairline

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 10
                        spacing: 7

                        // Companion Header Switcher: Up Next (Queue) | Lyrics
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 4

                            Rectangle {
                                height: 24
                                Layout.fillWidth: true
                                radius: 7
                                color: theme.switchFill
                                border.width: 1; border.color: theme.hairline

                                RowLayout {
                                    anchors.fill: parent; anchors.margins: 2; spacing: 2

                                    Rectangle {
                                        Layout.fillWidth: true; Layout.fillHeight: true; radius: 5
                                        color: root.sideMode === "queue" ? theme.fillSelected : "transparent"
                                        Row {
                                            anchors.centerIn: parent
                                            spacing: 5
                                            Text {
                                                anchors.verticalCenter: parent.verticalCenter
                                                text: i18n.s.upNext
                                                color: root.sideMode === "queue" ? theme.textPrimary : theme.textTertiary
                                                font.pixelSize: 10; font.weight: root.sideMode === "queue" ? Font.DemiBold : Font.Normal
                                                font.family: theme.persianFontFamily
                                            }
                                            Rectangle {
                                                visible: mediaModule.activeQueueCount > 0
                                                anchors.verticalCenter: parent.verticalCenter
                                                height: 14; width: qCntTxt.implicitWidth + 8; radius: 4
                                                color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.18)
                                                Text {
                                                    id: qCntTxt; anchors.centerIn: parent
                                                    text: root.dg(String(mediaModule.activeQueueCount))
                                                    color: theme.accent
                                                    font.pixelSize: 9; font.weight: Font.DemiBold
                                                    font.family: theme.persianFontFamily
                                                }
                                            }
                                        }
                                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: root.sideMode = "queue" }
                                    }

                                    Rectangle {
                                        Layout.fillWidth: true; Layout.fillHeight: true; radius: 5
                                        color: root.sideMode === "lyrics" ? theme.fillSelected : "transparent"
                                        Text {
                                            anchors.centerIn: parent
                                            text: i18n.s.lyrics
                                            color: root.sideMode === "lyrics" ? theme.textPrimary : theme.textTertiary
                                            font.pixelSize: 10; font.weight: root.sideMode === "lyrics" ? Font.DemiBold : Font.Normal
                                            font.family: theme.persianFontFamily
                                        }
                                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: root.sideMode = "lyrics" }
                                    }
                                }
                            }
                        }

                        // Side Tab 1: Scrollable Live Queue (MPD + Local Music!)
                        Item {
                            visible: root.sideMode === "queue"
                            Layout.fillWidth: true
                            Layout.fillHeight: true

                            ListView {
                                id: sideQueueView
                                anchors.fill: parent
                                clip: true
                                spacing: 4
                                model: mediaModule.activeQueue

                                delegate: Rectangle {
                                    width: ListView.view.width
                                    height: 38
                                    radius: 8
                                    color: modelData.isCurrent
                                           ? Qt.rgba(root.accentTint.r, root.accentTint.g, root.accentTint.b, 0.16)
                                           : (sqHover.hovered ? theme.hover : "transparent")
                                    border.width: modelData.isCurrent ? 1 : 0
                                    border.color: Qt.rgba(root.accentTint.r, root.accentTint.g, root.accentTint.b, 0.40)

                                    HoverHandler { id: sqHover }

                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.leftMargin: 6
                                        anchors.rightMargin: 6
                                        spacing: 7

                                        Rectangle {
                                            Layout.preferredWidth: 28; Layout.preferredHeight: 28; radius: 7; color: theme.inputBg
                                            RoundedCover {
                                                id: qThumb
                                                anchors.fill: parent; radius: 7; source: modelData.artUrl || ""
                                            }
                                            AtollIcon {
                                                anchors.centerIn: parent; width: 11; height: 11; name: "media"
                                                color: modelData.isCurrent ? root.accentTint : theme.textTertiary
                                                visible: qThumb.status !== Image.Ready
                                            }
                                        }

                                        ColumnLayout {
                                            Layout.fillWidth: true; spacing: 0
                                            Text {
                                                text: modelData.title
                                                color: modelData.isCurrent ? root.accentTint : theme.textPrimary
                                                font.pixelSize: 11
                                                font.weight: modelData.isCurrent ? Font.DemiBold : Font.Normal
                                                font.family: theme.persianFontFamily
                                                elide: Text.ElideRight; Layout.fillWidth: true
                                            }
                                            Text {
                                                text: modelData.artist || ""
                                                color: theme.textTertiary; font.pixelSize: 9
                                                font.family: theme.persianFontFamily
                                                elide: Text.ElideRight; Layout.fillWidth: true
                                                visible: text.length > 0
                                            }
                                        }

                                        Text {
                                            visible: !(mediaModule.isLocalActive && sqHover.hovered)
                                            text: root.dg(modelData.durationText || "")
                                            color: theme.textTertiary; font.pixelSize: 9; font.family: theme.fontFamily
                                        }

                                        Rectangle {
                                            visible: mediaModule.isLocalActive && sqHover.hovered
                                            width: 18; height: 18; radius: 5
                                            color: rmQA.containsMouse ? Qt.rgba(theme.danger.r, theme.danger.g, theme.danger.b, 0.2) : "transparent"
                                            AtollIcon { anchors.centerIn: parent; width: 10; height: 10; name: "close"; color: theme.danger }
                                            MouseArea { id: rmQA; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: localMusicModule.removeFromQueue(modelData.queueIndex) }
                                        }
                                    }

                                    MouseArea {
                                        anchors.fill: parent
                                        anchors.rightMargin: (mediaModule.isLocalActive && sqHover.hovered) ? 24 : 0
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: mediaModule.playActiveQueueIndex(modelData.queueIndex)
                                    }
                                }
                            }

                            // Empty queue hint (e.g. external browser MPRIS player without queue API)
                            Column {
                                visible: mediaModule.activeQueue.length === 0
                                anchors.centerIn: parent
                                spacing: 6
                                AtollIcon { anchors.horizontalCenter: parent.horizontalCenter; name: "queue"; width: 20; height: 20; color: theme.textTertiary }
                                Text {
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    text: localMusicModule.hasLibrary ? i18n.s.library : i18n.s.emptyQueue
                                    color: theme.textTertiary; font.pixelSize: 11; font.family: theme.persianFontFamily
                                }
                                Rectangle {
                                    visible: localMusicModule.hasLibrary
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    height: 24; width: brwLibTxt.implicitWidth + 16; radius: 12; color: theme.fillSelected
                                    Text { id: brwLibTxt; anchors.centerIn: parent; text: i18n.s.browseTracks; color: theme.accent; font.pixelSize: 10; font.family: theme.persianFontFamily }
                                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: root.viewMode = "library" }
                                }
                            }
                        }

                        // Side Tab 2: Live Auto-Scrolling Mini Lyrics
                        Item {
                            visible: root.sideMode === "lyrics"
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true

                            ListView {
                                anchors.fill: parent
                                spacing: 8
                                model: mediaModule.lyricsLines
                                highlightMoveDuration: settings.animationsEnabled ? 240 : 0
                                preferredHighlightBegin: height * 0.35
                                preferredHighlightEnd: height * 0.55
                                highlightRangeMode: ListView.StrictlyEnforceRange
                                currentIndex: Math.max(0, mediaModule.currentLyricIndex)

                                delegate: Text {
                                    readonly property bool isActive: index === mediaModule.currentLyricIndex
                                    width: ListView.view.width - 8
                                    x: 4
                                    text: modelData.text.length > 0 ? modelData.text : "♪"
                                    color: isActive ? root.accentTint : theme.textSecondary
                                    opacity: isActive ? 1.0 : 0.45
                                    font.pixelSize: isActive ? 13 : 11
                                    font.weight: isActive ? Font.DemiBold : Font.Normal
                                    font.family: theme.persianFontFamily
                                    horizontalAlignment: modelData.isRtl ? Text.AlignRight : Text.AlignLeft
                                    wrapMode: Text.WordWrap
                                    MouseArea {
                                        anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                                        onClicked: if (modelData.time >= 0) mediaModule.seekTo(modelData.time)
                                    }
                                }
                            }

                            Text {
                                anchors.centerIn: parent
                                visible: mediaModule.lyricsLines.length === 0
                                text: i18n.s.noSyncedLyrics
                                color: theme.textTertiary; font.pixelSize: 11; font.family: theme.persianFontFamily
                            }
                        }
                    }
                }
            }
        }

        // =====================================================================
        // VIEW 2: FULL KARAOKE SYNCED LYRICS STUDIO
        // =====================================================================
        RowLayout {
            visible: root.viewMode === "lyrics"
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 12

            // Left Compact Track & Sync Card
            Rectangle {
                visible: root.wideLayout
                Layout.preferredWidth: 196
                Layout.fillHeight: true
                radius: 14
                color: theme.fill
                border.width: 1
                border.color: theme.hairline

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 8

                    Rectangle {
                        Layout.alignment: Qt.AlignHCenter
                        Layout.preferredWidth: 104; Layout.preferredHeight: 104; radius: 14
                        color: theme.inputBg; border.width: 1; border.color: theme.outline
                        RoundedCover { id: lyrCover; anchors.fill: parent; anchors.margins: 1; radius: 13; source: mediaModule.artUrl }
                        AtollIcon { anchors.centerIn: parent; width: 28; height: 28; name: "media"; color: root.accentTint; visible: lyrCover.status !== Image.Ready }
                    }

                    Text {
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        text: mediaModule.title
                        color: theme.textPrimary; font.pixelSize: 13; font.weight: Font.DemiBold; font.family: theme.persianFontFamily
                        elide: Text.ElideRight
                    }
                    Text {
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        text: mediaModule.artist
                        color: theme.textSecondary; font.pixelSize: 11; font.family: theme.persianFontFamily
                        elide: Text.ElideRight
                    }

                    Item { Layout.fillHeight: true }

                    // Mini transport
                    Row {
                        Layout.alignment: Qt.AlignHCenter
                        spacing: 10
                        Rectangle {
                            width: 28; height: 28; radius: 14; color: theme.switchFill
                            AtollIcon { anchors.centerIn: parent; width: 13; height: 13; name: "prev"; color: theme.textPrimary }
                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: mediaModule.previousTrack() }
                        }
                        Rectangle {
                            width: 34; height: 34; radius: 17; color: root.accentTint
                            AtollIcon { anchors.centerIn: parent; width: 15; height: 15; name: mediaModule.playing ? "pause" : "play"; color: "#11111B" }
                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: mediaModule.playPause() }
                        }
                        Rectangle {
                            width: 28; height: 28; radius: 14; color: theme.switchFill
                            AtollIcon { anchors.centerIn: parent; width: 13; height: 13; name: "next"; color: theme.textPrimary }
                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: mediaModule.nextTrack() }
                        }
                    }

                    // Lyric timing offset controls (-0.1s / 0.0s / +0.1s)
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 4
                        Rectangle {
                            width: 24; height: 22; radius: 6; color: theme.switchFill
                            Text { anchors.centerIn: parent; text: "−"; color: theme.textPrimary; font.pixelSize: 12 }
                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: mediaModule.lyricOffsetSec -= 0.1 }
                        }
                        Text {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignHCenter
                            text: i18n.s.syncOffset + " " + (mediaModule.lyricOffsetSec >= 0 ? "+" : "") + mediaModule.lyricOffsetSec.toFixed(1) + "s"
                            color: theme.textTertiary; font.pixelSize: 10; font.family: theme.fontFamily
                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: mediaModule.lyricOffsetSec = 0.0 }
                        }
                        Rectangle {
                            width: 24; height: 22; radius: 6; color: theme.switchFill
                            Text { anchors.centerIn: parent; text: "+"; color: theme.textPrimary; font.pixelSize: 12 }
                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: mediaModule.lyricOffsetSec += 0.1 }
                        }
                    }
                }
            }

            // Right Full Karaoke Stage
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: 14
                color: theme.fill
                border.width: 1
                border.color: theme.hairline
                clip: true

                ListView {
                    id: lyricsListView
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 12
                    model: mediaModule.lyricsLines
                    highlightMoveDuration: settings.animationsEnabled ? 260 : 0
                    preferredHighlightBegin: height * 0.36
                    preferredHighlightEnd: height * 0.56
                    highlightRangeMode: ListView.StrictlyEnforceRange
                    currentIndex: Math.max(0, mediaModule.currentLyricIndex)

                    delegate: Text {
                        readonly property bool isActive: index === mediaModule.currentLyricIndex
                        width: ListView.view.width - 16
                        x: 8
                        text: modelData.text.length > 0 ? modelData.text : "♪"
                        color: isActive ? root.accentTint : theme.textSecondary
                        opacity: isActive ? 1.0 : (Math.abs(index - mediaModule.currentLyricIndex) <= 1 ? 0.62 : 0.32)
                        font.pixelSize: isActive ? 17 : 14
                        font.weight: isActive ? Font.DemiBold : Font.Normal
                        font.family: theme.persianFontFamily
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.WordWrap
                        Behavior on opacity { enabled: settings.animationsEnabled; NumberAnimation { duration: 160 } }
                        MouseArea {
                            anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                            onClicked: if (modelData.time >= 0) mediaModule.seekTo(modelData.time)
                        }
                    }

                    Column {
                        anchors.centerIn: parent
                        visible: mediaModule.lyricsLines.length === 0
                        spacing: 6
                        AtollIcon { anchors.horizontalCenter: parent.horizontalCenter; name: "lyrics"; width: 26; height: 26; color: theme.textTertiary }
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: i18n.s.noSyncedLyrics
                            color: theme.textTertiary; font.pixelSize: 12; font.family: theme.persianFontFamily
                        }
                    }
                }
            }
        }

        // =====================================================================
        // VIEW 3: FULL LOCAL MUSIC LIBRARY, DRILL-DOWN GROUPS & PLAYLISTS
        // =====================================================================
        ColumnLayout {
            visible: root.viewMode === "library"
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 7

            // Library Search & Folder Management Strip
            RowLayout {
                Layout.fillWidth: true
                spacing: 6

                Rectangle {
                    Layout.fillWidth: true; height: 28; radius: 8; color: theme.inputBg
                    border.width: 1; border.color: libSearch.activeFocus ? theme.accent : theme.hairline
                    RowLayout {
                        anchors.fill: parent; anchors.leftMargin: 8; anchors.rightMargin: 8; spacing: 6
                        AtollIcon { name: "search"; width: 12; height: 12; color: theme.textTertiary }
                        TextInput {
                            id: libSearch; Layout.fillWidth: true
                            color: theme.textPrimary; font.pixelSize: 12; font.family: theme.persianFontFamily; clip: true
                            selectByMouse: true
                            onActiveFocusChanged: appController.textInputActive = activeFocus
                            onTextChanged: localMusicModule.searchQuery = text
                            Text {
                                text: i18n.s.searchLibraryPh; color: theme.textTertiary; font.pixelSize: 11
                                font.family: theme.persianFontFamily; visible: libSearch.text.length === 0
                            }
                        }
                        AtollIcon {
                            visible: libSearch.text.length > 0
                            name: "close"; width: 11; height: 11; color: theme.textTertiary
                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: libSearch.text = "" }
                        }
                    }
                }

                Rectangle {
                    visible: !localMusicModule.hasLibrary && localMusicModule.hasDefaultMusicDir
                    height: 28; width: impMusicTxt.implicitWidth + 16; radius: 8; color: theme.accent
                    Text { id: impMusicTxt; anchors.centerIn: parent; text: i18n.s.importMusicDir; color: theme.onAccent; font.pixelSize: 10; font.weight: Font.DemiBold; font.family: theme.persianFontFamily }
                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: localMusicModule.addDefaultMusicFolder() }
                }

                Rectangle {
                    height: 28; width: afTxt.implicitWidth + 16; radius: 8; color: theme.fill; border.width: 1; border.color: theme.hairline
                    Text { id: afTxt; anchors.centerIn: parent; text: i18n.s.addFolder; color: theme.accent; font.pixelSize: 10; font.weight: Font.Medium; font.family: theme.persianFontFamily }
                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: localMusicModule.addFolderDialog() }
                }

                Rectangle {
                    height: 28; width: 28; radius: 8; color: theme.fill; border.width: 1; border.color: theme.hairline
                    AtollIcon { anchors.centerIn: parent; name: "refresh"; width: 12; height: 12; color: localMusicModule.scanning ? theme.accent : theme.textSecondary }
                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: localMusicModule.rescan() }
                }
            }

            // Inline Add-To-Playlist Picker Bar (when user clicks '+' on any track!)
            Rectangle {
                visible: root.playlistPickerTrackId.length > 0
                Layout.fillWidth: true; height: 32; radius: 8
                color: theme.fillSelected; border.width: 1; border.color: theme.accent

                RowLayout {
                    anchors.fill: parent; anchors.leftMargin: 8; anchors.rightMargin: 8; spacing: 6
                    Text { text: i18n.s.addToPlaylist + ":"; color: theme.textPrimary; font.pixelSize: 10; font.weight: Font.DemiBold; font.family: theme.persianFontFamily }

                    Flickable {
                        Layout.fillWidth: true; Layout.fillHeight: true
                        contentWidth: plPickRow.implicitWidth; contentHeight: height; clip: true
                        Row {
                            id: plPickRow; anchors.verticalCenter: parent.verticalCenter; spacing: 5
                            Repeater {
                                model: localMusicModule.playlists
                                delegate: Rectangle {
                                    height: 22; width: plpTxt.implicitWidth + 14; radius: 6; color: theme.accent
                                    Text { id: plpTxt; anchors.centerIn: parent; text: modelData.name; color: theme.onAccent; font.pixelSize: 10; font.weight: Font.DemiBold; font.family: theme.persianFontFamily }
                                    MouseArea {
                                        anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                                        onClicked: {
                                            localMusicModule.addTrackToPlaylist(modelData.name, root.playlistPickerTrackId)
                                            root.playlistPickerTrackId = ""
                                        }
                                    }
                                }
                            }
                            Rectangle {
                                visible: localMusicModule.playlists.length === 0
                                height: 22; width: mkDefPl.implicitWidth + 14; radius: 6; color: theme.accent
                                Text { id: mkDefPl; anchors.centerIn: parent; text: "+ My Mix"; color: theme.onAccent; font.pixelSize: 10; font.weight: Font.DemiBold }
                                MouseArea {
                                    anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                                    onClicked: {
                                        localMusicModule.createPlaylist("My Mix")
                                        localMusicModule.addTrackToPlaylist("My Mix", root.playlistPickerTrackId)
                                        root.playlistPickerTrackId = ""
                                    }
                                }
                            }
                        }
                    }

                    AtollIcon {
                        name: "close"; width: 12; height: 12; color: theme.textSecondary
                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: root.playlistPickerTrackId = "" }
                    }
                }
            }

            // Main Split: Left Category Sidebar | Right Content Card
            RowLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 10

                // Category Rail (scrollable on overflow, never clips into mini-player!)
                Rectangle {
                    Layout.preferredWidth: 112
                    Layout.fillHeight: true
                    radius: 12
                    color: theme.fill
                    border.width: 1
                    border.color: theme.hairline
                    clip: true

                    Flickable {
                        id: libCatFlick
                        anchors.fill: parent
                        anchors.margins: 6
                        contentWidth: width
                        contentHeight: libCatCol.implicitHeight
                        clip: true
                        interactive: contentHeight > height
                        boundsBehavior: Flickable.StopAtBounds
                        ScrollBar.vertical: ScrollBar {
                            policy: libCatFlick.contentHeight > libCatFlick.height ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff
                            width: 4
                        }

                        Column {
                            id: libCatCol
                            width: libCatFlick.width
                            spacing: 2
                            Repeater {
                                model: [
                                    { id: "songs",     lbl: i18n.s.songs },
                                    { id: "albums",    lbl: i18n.s.albums },
                                    { id: "artists",   lbl: i18n.s.artists },
                                    { id: "folders",   lbl: i18n.s.folders },
                                    { id: "favorites", lbl: i18n.s.favorites },
                                    { id: "playlists", lbl: i18n.s.playlists },
                                    { id: "mixes",     lbl: i18n.s.smartMixes },
                                    { id: "recap",     lbl: i18n.s.solarRecap }
                                ]
                                delegate: Rectangle {
                                    readonly property bool active: localMusicModule.activeCategory === modelData.id
                                    width: libCatCol.width
                                    height: 24
                                    radius: 7
                                    color: active ? Qt.rgba(root.accentTint.r, root.accentTint.g, root.accentTint.b, 0.18)
                                                  : (catA.containsMouse ? theme.hover : "transparent")
                                    Text {
                                        anchors.verticalCenter: parent.verticalCenter
                                        anchors.left: parent.left; anchors.leftMargin: 8
                                        anchors.right: parent.right; anchors.rightMargin: 8
                                        text: modelData.lbl; font.pixelSize: 11; font.family: theme.persianFontFamily
                                        color: active ? theme.textPrimary : theme.textSecondary
                                        font.weight: active ? Font.DemiBold : Font.Normal
                                        elide: Text.ElideRight
                                    }
                                    MouseArea {
                                        id: catA; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                                        onClicked: {
                                            localMusicModule.activeCategory = modelData.id
                                            localMusicModule.activeGroup = ""
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                // Right Library Content Card
                Rectangle {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    radius: 12
                    color: theme.fill
                    border.width: 1
                    border.color: theme.hairline

                    Item {
                        anchors.fill: parent
                        anchors.margins: 8

                        // 1. SMART MIXES
                        GridLayout {
                            visible: localMusicModule.activeCategory === "mixes"
                            anchors.fill: parent; columns: 2; rowSpacing: 8; columnSpacing: 8
                            Repeater {
                                model: [
                                    { id: "most_played",    lbl: i18n.s.mostPlayed,    col: theme.accent },
                                    { id: "recently_added", lbl: i18n.s.recentlyAdded, col: theme.working },
                                    { id: "unplayed",       lbl: i18n.s.unplayedGems,  col: theme.success },
                                    { id: "favorites_mix",  lbl: i18n.s.favoritesMix,  col: theme.liked }
                                ]
                                delegate: Rectangle {
                                    Layout.fillWidth: true; Layout.fillHeight: true; radius: 10
                                    color: Qt.rgba(modelData.col.r, modelData.col.g, modelData.col.b, 0.14)
                                    border.width: 1; border.color: Qt.rgba(modelData.col.r, modelData.col.g, modelData.col.b, 0.35)
                                    Column {
                                        anchors.centerIn: parent; spacing: 5
                                        AtollIcon { anchors.horizontalCenter: parent.horizontalCenter; name: "sparkle"; width: 18; height: 18; color: modelData.col }
                                        Text { anchors.horizontalCenter: parent.horizontalCenter; text: modelData.lbl; color: theme.textPrimary; font.pixelSize: 12; font.weight: Font.DemiBold; font.family: theme.persianFontFamily }
                                    }
                                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: { localMusicModule.playSmartMix(modelData.id); root.viewMode = "player" } }
                                }
                            }
                        }

                        // 2. SOLAR RECAP STATS
                        ColumnLayout {
                            visible: localMusicModule.activeCategory === "recap"
                            anchors.fill: parent; spacing: 8
                            RowLayout {
                                Layout.fillWidth: true; spacing: 8
                                Repeater {
                                    model: [
                                        { lbl: i18n.s.totalPlays,    val: root.dg(String(localMusicModule.recapStats.totalPlays || 0)) },
                                        { lbl: i18n.s.listeningTime, val: root.dg(String(localMusicModule.recapStats.totalMinutes || 0)) + " " + i18n.s.minShort },
                                        { lbl: i18n.s.songs,         val: root.dg(String(localMusicModule.recapStats.trackCount || 0)) }
                                    ]
                                    delegate: Rectangle {
                                        Layout.fillWidth: true; height: 48; radius: 9; color: theme.switchFill; border.width: 1; border.color: theme.hairline
                                        Column {
                                            anchors.centerIn: parent; spacing: 2
                                            Text { anchors.horizontalCenter: parent.horizontalCenter; text: modelData.val; color: theme.accent; font.pixelSize: 15; font.weight: Font.DemiBold; font.family: theme.persianFontFamily }
                                            Text { anchors.horizontalCenter: parent.horizontalCenter; text: modelData.lbl; color: theme.textTertiary; font.pixelSize: 10; font.family: theme.persianFontFamily }
                                        }
                                    }
                                }
                            }
                            Text { text: i18n.s.topTracks; color: theme.textSecondary; font.pixelSize: 11; font.weight: Font.Medium; font.family: theme.persianFontFamily }
                            ListView {
                                Layout.fillWidth: true; Layout.fillHeight: true; clip: true; spacing: 4
                                model: localMusicModule.recapStats.topTracks || []
                                delegate: RowLayout {
                                    width: ListView.view.width; height: 26; spacing: 8
                                    Text { text: root.dg(String(index + 1)); color: theme.accent; font.pixelSize: 11; font.weight: Font.DemiBold; Layout.preferredWidth: 16 }
                                    Text { text: modelData.title + " — " + modelData.artist; color: theme.textPrimary; font.pixelSize: 11; font.family: theme.persianFontFamily; elide: Text.ElideRight; Layout.fillWidth: true }
                                    Text { text: root.dg(String(modelData.plays)) + "×"; color: theme.textTertiary; font.pixelSize: 10 }
                                }
                            }
                        }

                        // 3. ALBUMS GRID (Click cover to browse tracks, or click Play badge to play album!)
                        GridView {
                            visible: localMusicModule.activeCategory === "albums" && localMusicModule.activeGroup.length === 0
                            anchors.fill: parent; clip: true
                            cellWidth: Math.max(96, Math.floor(width / Math.max(2, Math.floor(width / 104))))
                            cellHeight: 102
                            model: localMusicModule.albums
                            delegate: Item {
                                width: GridView.view.cellWidth; height: GridView.view.cellHeight
                                Rectangle {
                                    anchors.fill: parent; anchors.margins: 3; radius: 10
                                    color: albHover.hovered ? theme.hover : "transparent"
                                    HoverHandler { id: albHover }

                                    Column {
                                        anchors.centerIn: parent; spacing: 4; width: parent.width - 10
                                        Item {
                                            anchors.horizontalCenter: parent.horizontalCenter; width: 60; height: 60
                                            Rectangle {
                                                anchors.fill: parent; radius: 10; color: theme.inputBg; border.width: 1; border.color: theme.hairline
                                                RoundedCover { id: albImg; anchors.fill: parent; anchors.margins: 1; radius: 9; source: modelData.artUrl || "" }
                                                AtollIcon { anchors.centerIn: parent; width: 20; height: 20; name: "media"; color: theme.textTertiary; visible: albImg.status !== Image.Ready }
                                            }
                                            Rectangle {
                                                visible: albHover.hovered
                                                width: 24; height: 24; radius: 12; anchors.right: parent.right; anchors.bottom: parent.bottom; anchors.margins: 3
                                                color: root.accentTint
                                                AtollIcon { anchors.centerIn: parent; width: 11; height: 11; name: "play"; color: "#11111B" }
                                                MouseArea {
                                                    anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                                                    onClicked: { localMusicModule.playAlbum(modelData.key); root.viewMode = "player" }
                                                }
                                            }
                                        }
                                        Text { width: parent.width; horizontalAlignment: Text.AlignHCenter; text: modelData.album; color: theme.textPrimary; font.pixelSize: 10; font.family: theme.persianFontFamily; elide: Text.ElideRight }
                                    }

                                    MouseArea {
                                        anchors.fill: parent; z: -1; cursorShape: Qt.PointingHandCursor
                                        onClicked: localMusicModule.activeGroup = modelData.key
                                    }
                                }
                            }
                        }

                        // 4. ARTISTS / FOLDERS / PLAYLISTS GROUP LISTS (with drill-down + play + delete!)
                        ColumnLayout {
                            visible: (localMusicModule.activeCategory === "artists" || localMusicModule.activeCategory === "folders" || localMusicModule.activeCategory === "playlists")
                                     && localMusicModule.activeGroup.length === 0
                            anchors.fill: parent; spacing: 6

                            RowLayout {
                                visible: localMusicModule.activeCategory === "playlists"
                                Layout.fillWidth: true; spacing: 6
                                Rectangle {
                                    Layout.fillWidth: true; height: 26; radius: 7; color: theme.inputBg
                                    border.width: 1; border.color: newPlIn.activeFocus ? theme.accent : theme.hairline
                                    TextInput {
                                        id: newPlIn; anchors.fill: parent; anchors.margins: 5; color: theme.textPrimary; font.pixelSize: 11; font.family: theme.persianFontFamily
                                        onActiveFocusChanged: appController.textInputActive = activeFocus
                                        onAccepted: { localMusicModule.createPlaylist(text); text = "" }
                                        Text { text: i18n.s.newPlaylistPh; color: theme.textTertiary; font.pixelSize: 10; font.family: theme.persianFontFamily; visible: newPlIn.text.length === 0 }
                                    }
                                }
                                Rectangle {
                                    height: 26; width: 54; radius: 7; color: theme.accent
                                    Text { anchors.centerIn: parent; text: i18n.s.add; color: theme.onAccent; font.pixelSize: 10; font.weight: Font.DemiBold; font.family: theme.persianFontFamily }
                                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: { localMusicModule.createPlaylist(newPlIn.text); newPlIn.text = "" } }
                                }
                            }

                            ListView {
                                Layout.fillWidth: true; Layout.fillHeight: true; clip: true; spacing: 3
                                model: localMusicModule.activeCategory === "artists" ? localMusicModule.artists
                                       : (localMusicModule.activeCategory === "folders" ? localMusicModule.folders : localMusicModule.playlists)
                                delegate: Rectangle {
                                    width: ListView.view.width; height: 34; radius: 8
                                    color: grpHover.hovered ? theme.hover : "transparent"
                                    HoverHandler { id: grpHover }

                                    RowLayout {
                                        anchors.fill: parent; anchors.leftMargin: 8; anchors.rightMargin: 8; spacing: 8
                                        AtollIcon {
                                            name: localMusicModule.activeCategory === "folders" ? "folder" : "media"
                                            width: 13; height: 13; color: theme.accent
                                        }
                                        Text { text: modelData.name; color: theme.textPrimary; font.pixelSize: 12; font.family: theme.persianFontFamily; elide: Text.ElideRight; Layout.fillWidth: true }
                                        Text { text: root.dg(String(modelData.count)) + " " + i18n.s.tracksCount; color: theme.textTertiary; font.pixelSize: 10; font.family: theme.persianFontFamily }

                                        // Play whole group immediately
                                        Rectangle {
                                            visible: modelData.count > 0
                                            width: 24; height: 24; radius: 12; color: theme.fillSelected
                                            AtollIcon { anchors.centerIn: parent; width: 11; height: 11; name: "play"; color: theme.accent }
                                            MouseArea {
                                                anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                                                onClicked: {
                                                    if (localMusicModule.activeCategory === "artists") localMusicModule.playArtist(modelData.name)
                                                    else if (localMusicModule.activeCategory === "folders") localMusicModule.playFolder(modelData.path)
                                                    else localMusicModule.playPlaylist(modelData.name)
                                                    root.viewMode = "player"
                                                }
                                            }
                                        }

                                        // Delete playlist button
                                        Rectangle {
                                            visible: localMusicModule.activeCategory === "playlists"
                                            width: 24; height: 24; radius: 6; color: "transparent"
                                            AtollIcon { anchors.centerIn: parent; width: 12; height: 12; name: "trash"; color: theme.danger }
                                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: localMusicModule.deletePlaylist(modelData.name) }
                                        }
                                    }

                                    MouseArea {
                                        anchors.fill: parent; z: -1; cursorShape: Qt.PointingHandCursor
                                        onClicked: {
                                            localMusicModule.activeGroup = (localMusicModule.activeCategory === "folders") ? modelData.path : modelData.name
                                        }
                                    }
                                }
                            }
                        }

                        // 5. TRACKS LIST (Songs / Favorites / Selected Album / Artist / Folder / Playlist!)
                        ColumnLayout {
                            visible: localMusicModule.activeCategory === "songs"
                                     || localMusicModule.activeCategory === "favorites"
                                     || localMusicModule.activeGroup.length > 0
                            anchors.fill: parent
                            spacing: 5

                            // Drill-down Breadcrumb Bar
                            RowLayout {
                                visible: localMusicModule.activeGroup.length > 0
                                Layout.fillWidth: true; spacing: 8
                                Rectangle {
                                    height: 24; width: bGrpRow.implicitWidth + 12; radius: 7; color: theme.switchFill
                                    Row {
                                        id: bGrpRow; anchors.centerIn: parent; spacing: 4
                                        AtollIcon { name: "chevron-left"; width: 11; height: 11; color: theme.textPrimary; anchors.verticalCenter: parent.verticalCenter }
                                        Text { text: i18n.s.back; color: theme.textPrimary; font.pixelSize: 10; font.family: theme.persianFontFamily; anchors.verticalCenter: parent.verticalCenter }
                                    }
                                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: localMusicModule.activeGroup = "" }
                                }
                                Text {
                                    text: localMusicModule.activeGroup
                                    color: theme.textPrimary; font.pixelSize: 12; font.weight: Font.DemiBold; font.family: theme.persianFontFamily
                                    elide: Text.ElideMiddle; Layout.fillWidth: true
                                }
                                Rectangle {
                                    visible: localMusicModule.filteredTracks.length > 0
                                    height: 24; width: paTxt.implicitWidth + 16; radius: 7; color: theme.accent
                                    Text { id: paTxt; anchors.centerIn: parent; text: i18n.s.playAll; color: theme.onAccent; font.pixelSize: 10; font.weight: Font.DemiBold; font.family: theme.persianFontFamily }
                                    MouseArea {
                                        anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                                        onClicked: {
                                            localMusicModule.playTrack(localMusicModule.filteredTracks[0].id)
                                            root.viewMode = "player"
                                        }
                                    }
                                }
                            }

                            ListView {
                                Layout.fillWidth: true; Layout.fillHeight: true; clip: true; spacing: 3
                                model: localMusicModule.filteredTracks

                                Text {
                                    anchors.centerIn: parent
                                    visible: localMusicModule.filteredTracks.length === 0
                                    text: localMusicModule.scanning ? localMusicModule.statusText : i18n.s.emptyLibrary
                                    color: theme.textTertiary; font.pixelSize: 12; font.family: theme.persianFontFamily
                                }

                                delegate: Rectangle {
                                    width: ListView.view.width; height: 38; radius: 8
                                    color: modelData.isCurrent
                                           ? Qt.rgba(root.accentTint.r, root.accentTint.g, root.accentTint.b, 0.16)
                                           : (trHover.hovered ? theme.hover : "transparent")
                                    HoverHandler { id: trHover }

                                    RowLayout {
                                        anchors.fill: parent; anchors.leftMargin: 6; anchors.rightMargin: 6; spacing: 8
                                        Rectangle {
                                            Layout.preferredWidth: 28; Layout.preferredHeight: 28; radius: 7; color: theme.inputBg
                                            RoundedCover { id: trArt; anchors.fill: parent; radius: 7; source: modelData.artUrl || "" }
                                            AtollIcon { anchors.centerIn: parent; width: 12; height: 12; name: "media"; color: theme.textTertiary; visible: trArt.status !== Image.Ready }
                                        }
                                        ColumnLayout {
                                            Layout.fillWidth: true; spacing: 0
                                            Text { text: modelData.title; color: modelData.isCurrent ? root.accentTint : theme.textPrimary; font.pixelSize: 11; font.weight: modelData.isCurrent ? Font.DemiBold : Font.Normal; font.family: theme.persianFontFamily; elide: Text.ElideRight; Layout.fillWidth: true }
                                            Text { text: modelData.artist + " · " + modelData.album; color: theme.textTertiary; font.pixelSize: 10; font.family: theme.persianFontFamily; elide: Text.ElideRight; Layout.fillWidth: true }
                                        }

                                        // Hover quick actions: Play Next + Add/Remove Playlist
                                        Row {
                                            visible: trHover.hovered
                                            spacing: 4
                                            Rectangle {
                                                width: 22; height: 22; radius: 6; color: theme.fillSelected
                                                AtollIcon { anchors.centerIn: parent; width: 12; height: 12; name: "queue"; color: theme.accent }
                                                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: localMusicModule.enqueueNext(modelData.id) }
                                            }
                                            Rectangle {
                                                width: 22; height: 22; radius: 6; color: theme.fillSelected
                                                AtollIcon {
                                                    anchors.centerIn: parent; width: 12; height: 12
                                                    name: (localMusicModule.activeCategory === "playlists" && localMusicModule.activeGroup.length > 0) ? "close" : "playlist-add"
                                                    color: (localMusicModule.activeCategory === "playlists" && localMusicModule.activeGroup.length > 0) ? theme.danger : theme.textPrimary
                                                }
                                                MouseArea {
                                                    anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                                                    onClicked: {
                                                        if (localMusicModule.activeCategory === "playlists" && localMusicModule.activeGroup.length > 0)
                                                            localMusicModule.removeTrackFromPlaylist(localMusicModule.activeGroup, modelData.id)
                                                        else
                                                            root.playlistPickerTrackId = (root.playlistPickerTrackId === modelData.id ? "" : modelData.id)
                                                    }
                                                }
                                            }
                                        }

                                        Text {
                                            visible: !trHover.hovered
                                            text: root.dg(modelData.durationText)
                                            color: theme.textTertiary; font.pixelSize: 10; font.family: theme.fontFamily
                                        }

                                        AtollIcon {
                                            name: "heart"; width: 14; height: 14; filled: modelData.favorite
                                            color: modelData.favorite ? theme.liked : theme.textTertiary
                                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: localMusicModule.toggleFavorite(modelData.id) }
                                        }
                                    }

                                    MouseArea {
                                        anchors.fill: parent; anchors.rightMargin: trHover.hovered ? 84 : 26
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: { localMusicModule.playTrack(modelData.id); root.viewMode = "player" }
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // Docked Bottom Mini-Player Bar inside Library
            Rectangle {
                visible: mediaModule.hasActivePlayer
                Layout.fillWidth: true; height: 38; radius: 10
                color: theme.fill; border.width: 1; border.color: theme.hairline
                RowLayout {
                    anchors.fill: parent; anchors.leftMargin: 8; anchors.rightMargin: 10; spacing: 8
                    Rectangle {
                        Layout.preferredWidth: 26; Layout.preferredHeight: 26; radius: 7; color: theme.inputBg
                        RoundedCover { id: miniLibArt; anchors.fill: parent; radius: 7; source: mediaModule.artUrl || "" }
                        AtollIcon { anchors.centerIn: parent; width: 12; height: 12; name: "media"; color: root.accentTint; visible: miniLibArt.status !== Image.Ready }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true; spacing: 0
                        Text { text: mediaModule.title; color: theme.textPrimary; font.pixelSize: 11; font.weight: Font.DemiBold; font.family: theme.persianFontFamily; elide: Text.ElideRight; Layout.fillWidth: true }
                        Text { text: mediaModule.artist; color: theme.textTertiary; font.pixelSize: 10; font.family: theme.persianFontFamily; elide: Text.ElideRight; Layout.fillWidth: true }
                    }
                    Text { text: root.dg(mediaModule.positionText) + " / " + root.dg(mediaModule.durationText); color: theme.textTertiary; font.pixelSize: 10; font.family: theme.fontFamily }
                    AtollIcon { name: "prev"; width: 14; height: 14; color: theme.textPrimary; MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: mediaModule.previousTrack() } }
                    Rectangle {
                        width: 26; height: 26; radius: 13; color: root.accentTint
                        AtollIcon { anchors.centerIn: parent; name: mediaModule.playing ? "pause" : "play"; width: 13; height: 13; color: "#11111B" }
                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: mediaModule.playPause() }
                    }
                    AtollIcon { name: "next"; width: 14; height: 14; color: theme.textPrimary; MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: mediaModule.nextTrack() } }
                }
            }
        }
    }
}
