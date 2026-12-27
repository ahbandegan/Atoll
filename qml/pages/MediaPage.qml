import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../components"

Item {
    id: root

    readonly property bool compactMode: width < 580
    readonly property color accentTint: mediaModule.coverAccentColor.valid ? mediaModule.coverAccentColor : theme.accent

    // Soft Cover-Color Ambient Glow Backdrop
    Rectangle {
        anchors.fill: parent
        radius: 14
        visible: mediaModule.hasActivePlayer && mediaModule.backgroundStyle === "glow"
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0.0; color: Qt.rgba(root.accentTint.r, root.accentTint.g, root.accentTint.b, 0.20) }
            GradientStop { position: 0.55; color: Qt.rgba(root.accentTint.r, root.accentTint.g, root.accentTint.b, 0.05) }
            GradientStop { position: 1.0; color: "transparent" }
        }
    }

    // Gesture surface: drag left/right to skip track, up/down for volume
    MouseArea {
        anchors.fill: parent
        z: -1
        property real pressX: 0
        property real pressY: 0
        onPressed: (m) => { pressX = m.x; pressY = m.y }
        onReleased: (m) => {
            if (!mediaModule.hasActivePlayer) return
            const dx = m.x - pressX; const dy = m.y - pressY
            if (Math.abs(dx) > 65 && Math.abs(dx) > Math.abs(dy) * 1.5) {
                if (dx > 0) mediaModule.previousTrack(); else mediaModule.nextTrack()
            } else if (Math.abs(dy) > 55 && Math.abs(dy) > Math.abs(dx) * 1.5) {
                mediaModule.adjustVolume(dy < 0 ? 0.1 : -0.1)
            }
        }
    }

    // Clean Empty State
    Column {
        anchors.centerIn: parent
        spacing: 8
        visible: !mediaModule.hasActivePlayer
        AtollIcon { anchors.horizontalCenter: parent.horizontalCenter; name: "media"; width: 32; height: 32; color: theme.textTertiary }
        Text { anchors.horizontalCenter: parent.horizontalCenter; text: "Nothing is playing"; color: theme.textSecondary; font.pixelSize: 14; font.weight: Font.Medium }
        Text { anchors.horizontalCenter: parent.horizontalCenter; text: "Play music in Spotify, Firefox, Rhythmbox, or any MPRIS2/SMTC player"; color: theme.textTertiary; font.pixelSize: 10 }
    }

    // Active Music View (faithful to BrimDeck music.png)
    ColumnLayout {
        anchors.fill: parent
        spacing: 10
        visible: mediaModule.hasActivePlayer

        // Upper Split: Left Album Art + Title | Hairline | Right Multi-Line Synced Lyrics + Equalizer
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 18

            // LEFT: Album Cover & Centered Metadata
            ColumnLayout {
                Layout.fillWidth: root.compactMode
                Layout.preferredWidth: root.compactMode ? parent.width : Math.min(230, Math.round(parent.width * 0.35))
                Layout.maximumWidth: root.compactMode ? parent.width : 240
                Layout.fillHeight: true
                spacing: 6

                Item { Layout.fillHeight: true }

                Rectangle {
                    Layout.preferredWidth: Math.min(104, root.height * 0.40)
                    Layout.preferredHeight: Layout.preferredWidth
                    Layout.alignment: Qt.AlignHCenter
                    radius: 14
                    color: theme.fill
                    border.width: 1; border.color: theme.outline
                    clip: true

                    Image {
                        anchors.fill: parent
                        source: mediaModule.artUrl
                        fillMode: Image.PreserveAspectCrop
                        visible: status === Image.Ready
                    }
                    AtollIcon {
                        anchors.centerIn: parent; width: 34; height: 34; name: "media"; color: root.accentTint
                        visible: mediaModule.artUrl.length === 0
                    }
                }

                Text {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: mediaModule.title
                    color: theme.textPrimary
                    font.pixelSize: 17; font.weight: Font.DemiBold
                    elide: Text.ElideRight
                }
                Text {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: mediaModule.artist
                    color: theme.textSecondary
                    font.pixelSize: 12
                    elide: Text.ElideRight
                }
                Text {
                    visible: mediaModule.album.length > 0
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: mediaModule.album
                    color: theme.textTertiary
                    font.pixelSize: 11
                    elide: Text.ElideRight
                }

                Item { Layout.fillHeight: true }
            }

            // Crisp 1px Vertical Divider
            Rectangle {
                visible: !root.compactMode
                Layout.fillHeight: true
                Layout.topMargin: 8; Layout.bottomMargin: 8
                width: 1
                color: theme.hairline
            }

            // RIGHT: Player Pill + Equalizer + Synced Lyrics Stream
            ColumnLayout {
                visible: !root.compactMode
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 6

                // Top Row: Player switcher & top-right animated equalizer
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6

                    Repeater {
                        model: mediaModule.availablePlayers
                        delegate: Rectangle {
                            height: 20; width: plTxt.implicitWidth + 14; radius: 10
                            color: modelData.active ? theme.fillSelected : "transparent"
                            border.width: modelData.active ? 1 : 0; border.color: theme.outline
                            Text {
                                id: plTxt; anchors.centerIn: parent
                                text: modelData.playerName
                                color: modelData.active ? theme.textPrimary : theme.textTertiary
                                font.pixelSize: 10
                            }
                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: mediaModule.selectPlayer(modelData.playerId) }
                        }
                    }

                    Item { Layout.fillWidth: true }

                    // Sleek 6-bar animated equalizer
                    Row {
                        spacing: 3
                        height: 18
                        Repeater {
                            model: 6
                            Rectangle {
                                width: 3; radius: 1.5
                                anchors.verticalCenter: parent.verticalCenter
                                height: Math.max(4, Math.round((mediaModule.playing && mediaModule.equalizerBars.length > index ? mediaModule.equalizerBars[index] : 0.2) * 18))
                                color: root.accentTint
                                Behavior on height { enabled: settings.animationsEnabled; NumberAnimation { duration: 95 } }
                            }
                        }
                    }
                }

                Item { Layout.fillHeight: true }

                // Clean Borderless Multi-Line Lyrics
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 7

                    Text {
                        Layout.fillWidth: true
                        text: mediaModule.prevLyric
                        color: theme.textTertiary
                        font.pixelSize: 12
                        elide: Text.ElideRight
                        visible: text.length > 0
                    }
                    Text {
                        Layout.fillWidth: true
                        text: mediaModule.currentLyric.length > 0 ? mediaModule.currentLyric : "No synced lyrics available"
                        color: mediaModule.currentLyric.length > 0 ? root.accentTint : theme.textTertiary
                        font.pixelSize: mediaModule.currentLyric.length > 0 ? 16 : 12
                        font.weight: mediaModule.currentLyric.length > 0 ? Font.DemiBold : Font.Normal
                        wrapMode: Text.WordWrap
                        maximumLineCount: 2
                    }
                    Text {
                        Layout.fillWidth: true
                        text: mediaModule.nextLyric
                        color: theme.textSecondary
                        opacity: 0.78
                        font.pixelSize: 12
                        elide: Text.ElideRight
                        visible: text.length > 0
                    }
                }

                Item { Layout.fillHeight: true }

                // Subtle Lyric Offset Controls
                RowLayout {
                    Layout.fillWidth: true
                    visible: mediaModule.lyricSource.length > 0
                    Text { text: mediaModule.lyricSource; color: theme.textTertiary; font.pixelSize: 10 }
                    Item { Layout.fillWidth: true }
                    Text { text: "Sync " + (mediaModule.lyricOffsetSec >= 0 ? "+" : "") + mediaModule.lyricOffsetSec.toFixed(1) + "s"; color: theme.textTertiary; font.pixelSize: 10 }
                    Text { text: "−"; color: theme.textSecondary; font.pixelSize: 12; MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: mediaModule.lyricOffsetSec -= 0.1 } }
                    Text { text: "+"; color: theme.textSecondary; font.pixelSize: 12; MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: mediaModule.lyricOffsetSec += 0.1 } }
                }
            }
        }

        // Bottom: Full-Width Slim Seek Bar + Timestamps
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 3

            Item {
                Layout.fillWidth: true
                height: 12

                Rectangle {
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width
                    height: seekArea.containsMouse ? 5 : 3.5
                    radius: height / 2
                    color: theme.seekRail

                    Rectangle {
                        height: parent.height; radius: parent.radius
                        width: mediaModule.durationSec > 0 ? parent.width * Math.min(1, mediaModule.positionSec / mediaModule.durationSec) : 0
                        color: root.accentTint
                    }
                }

                MouseArea {
                    id: seekArea
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: mediaModule.canSeek ? Qt.PointingHandCursor : Qt.ArrowCursor
                    onClicked: (m) => {
                        if (mediaModule.canSeek && mediaModule.durationSec > 0)
                            mediaModule.seekTo((m.x / width) * mediaModule.durationSec)
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Text { text: mediaModule.positionText; color: theme.textTertiary; font.pixelSize: 10 }
                Item { Layout.fillWidth: true }
                Text { text: mediaModule.durationText; color: theme.textTertiary; font.pixelSize: 10 }
            }
        }

        // Large Crisp Playback Transport Row
        RowLayout {
            Layout.fillWidth: true
            Layout.bottomMargin: 2

            Item { Layout.fillWidth: true }

            Rectangle {
                width: 32; height: 32; radius: 16
                color: shufA.containsMouse ? theme.hover : "transparent"
                AtollIcon { anchors.centerIn: parent; width: 16; height: 16; name: "shuffle"; color: mediaModule.shuffle ? root.accentTint : theme.textSecondary }
                MouseArea { id: shufA; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: mediaModule.toggleShuffle() }
            }

            Item { Layout.fillWidth: true }

            Rectangle {
                width: 36; height: 36; radius: 18
                color: prevA.containsMouse ? theme.hover : "transparent"
                AtollIcon { anchors.centerIn: parent; width: 20; height: 20; name: "prev"; color: theme.textPrimary }
                MouseArea { id: prevA; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: mediaModule.previousTrack() }
            }

            Item { Layout.preferredWidth: 22 }

            Rectangle {
                width: 42; height: 42; radius: 21
                color: playA.containsMouse ? theme.fillSelected : theme.fill
                AtollIcon { anchors.centerIn: parent; width: 22; height: 22; name: mediaModule.playing ? "pause" : "play"; color: theme.textPrimary }
                MouseArea { id: playA; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: mediaModule.playPause() }
            }

            Item { Layout.preferredWidth: 22 }

            Rectangle {
                width: 36; height: 36; radius: 18
                color: nextA.containsMouse ? theme.hover : "transparent"
                AtollIcon { anchors.centerIn: parent; width: 20; height: 20; name: "next"; color: theme.textPrimary }
                MouseArea { id: nextA; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: mediaModule.nextTrack() }
            }

            Item { Layout.fillWidth: true }

            Rectangle {
                width: 32; height: 32; radius: 16
                color: loopA.containsMouse ? theme.hover : "transparent"
                AtollIcon { anchors.centerIn: parent; width: 16; height: 16; name: "repeat"; color: mediaModule.loopStatus !== "None" ? root.accentTint : theme.textSecondary }
                MouseArea { id: loopA; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: mediaModule.cycleLoop() }
            }

            Item { Layout.fillWidth: true }
        }
    }
}
