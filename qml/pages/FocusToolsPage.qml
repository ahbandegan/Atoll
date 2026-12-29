import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../components"

Item {
    id: root

    LayoutMirroring.enabled: false
    LayoutMirroring.childrenInherit: false

    property string tab: "pomodoro" // pomodoro | timer | stopwatch | tools
    readonly property bool narrow: width < 530
    property string calcOutput: ""
    property var dateOutput: ({ valid: false })
    property string layoutOutput: ""

    function autoDetectToPersian(txt) {
        for (let i = 0; i < txt.length; ++i) {
            const c = txt.charCodeAt(i)
            if (c >= 0x0600 && c <= 0x06FF)
                return false
        }
        return true
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 9

        // =====================================================================
        // TOP TOOLBAR: Mode Switcher + Ambient Badge + Quick Caffeine / DND
        // =====================================================================
        RowLayout {
            Layout.fillWidth: true
            spacing: 6

            Rectangle {
                Layout.preferredHeight: 28
                Layout.preferredWidth: tabRow.implicitWidth + 6
                radius: 9
                color: theme.switchFill
                border.width: 1; border.color: theme.hairline

                Row {
                    id: tabRow
                    anchors.centerIn: parent
                    spacing: 2
                    Repeater {
                        model: [
                            { id: "pomodoro",  lbl: i18n.s.pomodoroTab },
                            { id: "timer",     lbl: i18n.s.timerTab },
                            { id: "stopwatch", lbl: i18n.s.stopwatchTab },
                            { id: "tools",     lbl: i18n.s.toolsTab }
                        ]
                        delegate: Rectangle {
                            height: 24
                            width: Math.max(66, tLbl.implicitWidth + 16)
                            radius: 7
                            color: root.tab === modelData.id ? theme.fillSelected : "transparent"
                            Text {
                                id: tLbl
                                anchors.centerIn: parent
                                text: modelData.lbl
                                font.pixelSize: 11
                                font.family: theme.persianFontFamily
                                color: root.tab === modelData.id ? theme.textPrimary : theme.textTertiary
                                font.weight: root.tab === modelData.id ? Font.DemiBold : Font.Normal
                            }
                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: root.tab = modelData.id }
                        }
                    }
                }
            }

            Item { Layout.fillWidth: true }

            // Active Ambient Sound Pill
            Rectangle {
                visible: focusToolsModule.ambientMode !== "off"
                Layout.preferredHeight: 25
                Layout.preferredWidth: ambPill.implicitWidth + 14
                radius: 8
                color: Qt.rgba(theme.success.r, theme.success.g, theme.success.b, 0.16)
                border.width: 1
                border.color: Qt.rgba(theme.success.r, theme.success.g, theme.success.b, 0.35)
                Text {
                    id: ambPill
                    anchors.centerIn: parent
                    text: "♪ " + focusToolsModule.ambientMode.toUpperCase()
                    color: theme.success
                    font.pixelSize: 10
                    font.weight: Font.DemiBold
                }
                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: focusToolsModule.ambientMode = "off" }
            }

            // Quick Keep-Awake (Caffeine) Toggle Pill
            Rectangle {
                Layout.preferredHeight: 25
                Layout.preferredWidth: cafRow.implicitWidth + 14
                radius: 8
                color: settings.keepAwake ? Qt.rgba(theme.caution.r, theme.caution.g, theme.caution.b, 0.16) : theme.fill
                border.width: 1
                border.color: settings.keepAwake ? Qt.rgba(theme.caution.r, theme.caution.g, theme.caution.b, 0.40) : theme.hairline
                Row {
                    id: cafRow
                    anchors.centerIn: parent
                    spacing: 4
                    AtollIcon { name: "coffee"; width: 12; height: 12; color: settings.keepAwake ? theme.caution : theme.textSecondary; anchors.verticalCenter: parent.verticalCenter }
                    Text { text: i18n.s.keepAwake; color: settings.keepAwake ? theme.caution : theme.textSecondary; font.pixelSize: 10; font.weight: settings.keepAwake ? Font.DemiBold : Font.Normal; font.family: theme.persianFontFamily; anchors.verticalCenter: parent.verticalCenter }
                }
                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: settings.keepAwake = !settings.keepAwake }
            }

            // Quick Do Not Disturb Toggle Pill
            Rectangle {
                Layout.preferredHeight: 25
                Layout.preferredWidth: dndRow.implicitWidth + 14
                radius: 8
                color: settings.doNotDisturb ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.16) : theme.fill
                border.width: 1
                border.color: settings.doNotDisturb ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.40) : theme.hairline
                Row {
                    id: dndRow
                    anchors.centerIn: parent
                    spacing: 4
                    AtollIcon { name: "moon"; width: 11.5; height: 11.5; color: settings.doNotDisturb ? theme.accent : theme.textSecondary; anchors.verticalCenter: parent.verticalCenter }
                    Text { text: i18n.s.dndMode; color: settings.doNotDisturb ? theme.accent : theme.textSecondary; font.pixelSize: 10; font.weight: settings.doNotDisturb ? Font.DemiBold : Font.Normal; font.family: theme.persianFontFamily; anchors.verticalCenter: parent.verticalCenter }
                }
                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: settings.doNotDisturb = !settings.doNotDisturb }
            }
        }

        // =====================================================================
        // TAB 1: POMODORO FOCUS STUDIO + PROCEDURAL AMBIENT SOUNDSCAPE
        // =====================================================================
        Flickable {
            id: pomoFlick
            visible: root.tab === "pomodoro"
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            interactive: root.narrow
            boundsBehavior: Flickable.StopAtBounds
            contentWidth: width
            contentHeight: root.narrow ? Math.max(height, 440) : height

            GridLayout {
                width: pomoFlick.width
                height: pomoFlick.contentHeight
                columns: root.narrow ? 1 : 2
                columnSpacing: 10
                rowSpacing: 10

                // Left Card: Circular Focus Ring
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredWidth: root.narrow ? pomoFlick.width : Math.round((pomoFlick.width - 10) * 0.48)
                    Layout.fillHeight: true
                    radius: 14
                    color: theme.fill
                    border.width: 1; border.color: theme.hairline

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 8

                    Row {
                        Layout.alignment: Qt.AlignHCenter
                        spacing: 5
                        Repeater {
                            model: [
                                { id: "focus", lbl: i18n.s.focusMode },
                                { id: "short", lbl: i18n.s.shortBreak },
                                { id: "long",  lbl: i18n.s.longBreak }
                            ]
                            delegate: Rectangle {
                                readonly property bool act: focusToolsModule.pomoPhase === modelData.id
                                height: 22
                                width: pTxt.implicitWidth + 14
                                radius: 7
                                color: act ? theme.fillSelected : theme.surface
                                border.width: 1
                                border.color: act ? theme.accent : theme.hairline
                                Text {
                                    id: pTxt
                                    anchors.centerIn: parent
                                    text: modelData.lbl
                                    color: act ? theme.textPrimary : theme.textSecondary
                                    font.pixelSize: 10
                                    font.weight: act ? Font.DemiBold : Font.Normal
                                    font.family: theme.persianFontFamily
                                }
                                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: focusToolsModule.setPomodoroPhase(modelData.id) }
                            }
                        }
                    }

                    Item { Layout.fillHeight: true }

                    Item {
                        Layout.alignment: Qt.AlignHCenter
                        Layout.preferredWidth: 118; Layout.preferredHeight: 118
                        ConcentricRing {
                            anchors.fill: parent
                            outerProgress: focusToolsModule.pomoProgress
                            outerColor: focusToolsModule.pomoPhase === "focus" ? theme.accent : theme.success
                            strokeWidth: 5.5
                        }
                        Column {
                            anchors.centerIn: parent
                            spacing: 2
                            Text {
                                anchors.horizontalCenter: parent.horizontalCenter
                                text: i18n.digits(focusToolsModule.pomoTimeText)
                                color: theme.textPrimary
                                font.pixelSize: 25
                                font.weight: Font.DemiBold
                                font.family: theme.persianFontFamily
                            }
                            Text {
                                anchors.horizontalCenter: parent.horizontalCenter
                                text: i18n.s.sessionsDone + ": " + i18n.digits(String(focusToolsModule.sessionsCompleted))
                                color: theme.textTertiary
                                font.pixelSize: 10
                                font.family: theme.persianFontFamily
                            }
                        }
                    }

                    Item { Layout.fillHeight: true }

                    Row {
                        Layout.alignment: Qt.AlignHCenter
                        spacing: 8
                        Rectangle {
                            height: 30; width: 94; radius: 15
                            color: theme.accent
                            Row {
                                anchors.centerIn: parent; spacing: 5
                                AtollIcon { name: focusToolsModule.pomoRunning ? "pause" : "play"; width: 11; height: 11; color: theme.onAccent; anchors.verticalCenter: parent.verticalCenter }
                                Text { text: focusToolsModule.pomoRunning ? i18n.s.pause : i18n.s.start; color: theme.onAccent; font.pixelSize: 11; font.weight: Font.DemiBold; font.family: theme.persianFontFamily; anchors.verticalCenter: parent.verticalCenter }
                            }
                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: focusToolsModule.togglePomodoro() }
                        }
                        Rectangle {
                            height: 30; width: 68; radius: 15
                            color: theme.surface
                            border.width: 1; border.color: theme.hairline
                            Text { anchors.centerIn: parent; text: i18n.s.reset; color: theme.textSecondary; font.pixelSize: 11; font.family: theme.persianFontFamily }
                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: focusToolsModule.resetPomodoro() }
                        }
                    }
                }
            }

            // Right Card: Procedural Ambient Soundscape Studio
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredWidth: root.narrow ? pomoFlick.width : Math.round((pomoFlick.width - 10) * 0.52)
                Layout.fillHeight: true
                radius: 14
                color: theme.fill
                border.width: 1; border.color: theme.hairline

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 10

                    Text {
                        text: i18n.s.ambientSounds
                        color: theme.textPrimary
                        font.pixelSize: 14
                        font.weight: Font.DemiBold
                        font.family: theme.persianFontFamily
                    }

                    GridLayout {
                        Layout.fillWidth: true
                        columns: 2
                        rowSpacing: 6
                        columnSpacing: 6
                        Repeater {
                            model: [
                                { id: "off",   icon: "volume-mute",  lbl: i18n.s.ambientOff },
                                { id: "rain",  icon: "weather-rain", lbl: i18n.s.ambientRain },
                                { id: "brown", icon: "media",        lbl: i18n.s.ambientBrown },
                                { id: "wind",  icon: "weather-fog",  lbl: i18n.s.ambientWind },
                                { id: "drone", icon: "sparkle",      lbl: i18n.s.ambientDrone }
                            ]
                            delegate: Rectangle {
                                readonly property bool act: focusToolsModule.ambientMode === modelData.id
                                Layout.fillWidth: true
                                Layout.preferredHeight: 34; radius: 9
                                color: act ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.16) : Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.50)
                                border.width: 1
                                border.color: act ? theme.accent : theme.hairline
                                Row {
                                    anchors.centerIn: parent
                                    spacing: 6
                                    AtollIcon { name: modelData.icon; width: 13; height: 13; color: act ? theme.accent : theme.textTertiary; anchors.verticalCenter: parent.verticalCenter }
                                    Text {
                                        text: modelData.lbl
                                        font.pixelSize: 11
                                        font.family: theme.persianFontFamily
                                        color: act ? theme.accent : theme.textSecondary
                                        font.weight: act ? Font.DemiBold : Font.Normal
                                        anchors.verticalCenter: parent.verticalCenter
                                    }
                                }
                                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: focusToolsModule.ambientMode = modelData.id }
                            }
                        }
                    }

                    Item { Layout.fillHeight: true }

                    // Custom LTR-Safe AtollSlider for Ambient Volume
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 34; radius: 9
                        color: Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.45)
                        border.width: 1; border.color: theme.hairline

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 10; anchors.rightMargin: 10
                            spacing: 8
                            AtollIcon {
                                name: focusToolsModule.ambientVolume <= 0.01 ? "volume-mute" : (focusToolsModule.ambientVolume < 0.5 ? "volume-low" : "volume")
                                width: 14; height: 14
                                color: theme.textSecondary
                            }
                            AtollSlider {
                                Layout.fillWidth: true
                                from: 0.0; to: 1.0
                                value: focusToolsModule.ambientVolume
                                wheelEnabled: true
                                onMoved: (v) => focusToolsModule.ambientVolume = v
                            }
                            Text {
                                text: i18n.digits(Math.round(focusToolsModule.ambientVolume * 100) + "%")
                                color: theme.textSecondary
                                font.pixelSize: 11
                                font.weight: Font.Medium
                                font.family: theme.persianFontFamily
                                Layout.preferredWidth: 32
                                horizontalAlignment: Text.AlignRight
                            }
                        }
                    }
                }
            }
            }
        }

        // =====================================================================
        // TAB 2: COUNTDOWN TIMER STUDIO CARD
        // =====================================================================
        Rectangle {
            visible: root.tab === "timer"
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: 14
            color: theme.fill
            border.width: 1; border.color: theme.hairline

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 14
                spacing: 12

                Item { Layout.fillHeight: true }

                Row {
                    Layout.alignment: Qt.AlignHCenter
                    spacing: 6
                    Repeater {
                        model: [1, 3, 5, 10, 15, 25, 45, 60]
                        delegate: Rectangle {
                            height: 26
                            width: presetTxt.implicitWidth + 14
                            radius: 8
                            color: prA.containsMouse ? theme.hover : Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.55)
                            border.width: 1; border.color: theme.hairline
                            Text {
                                id: presetTxt
                                anchors.centerIn: parent
                                text: i18n.digits(String(modelData)) + " " + i18n.s.minShort
                                color: theme.textPrimary
                                font.pixelSize: 11
                                font.family: theme.persianFontFamily
                            }
                            MouseArea { id: prA; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: focusToolsModule.setTimerMinutes(modelData) }
                        }
                    }
                }

                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: i18n.digits(focusToolsModule.timerText)
                    color: theme.textPrimary
                    font.pixelSize: 44
                    font.weight: Font.Light
                    font.family: theme.persianFontFamily
                }

                Rectangle {
                    Layout.alignment: Qt.AlignHCenter
                    Layout.preferredWidth: Math.min(320, root.width - 60)
                    Layout.preferredHeight: 6; radius: 3
                    color: theme.track
                    Rectangle {
                        height: parent.height; radius: 3
                        width: parent.width * Math.max(0, Math.min(1, focusToolsModule.timerProgress))
                        color: theme.accent
                    }
                }

                Row {
                    Layout.alignment: Qt.AlignHCenter
                    spacing: 10
                    Rectangle {
                        height: 32; width: 100; radius: 16
                        color: theme.accent
                        Row {
                            anchors.centerIn: parent; spacing: 5
                            AtollIcon { name: focusToolsModule.timerRunning ? "pause" : "play"; width: 11; height: 11; color: theme.onAccent; anchors.verticalCenter: parent.verticalCenter }
                            Text { text: focusToolsModule.timerRunning ? i18n.s.pause : i18n.s.start; color: theme.onAccent; font.pixelSize: 12; font.weight: Font.DemiBold; font.family: theme.persianFontFamily; anchors.verticalCenter: parent.verticalCenter }
                        }
                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: focusToolsModule.toggleTimer() }
                    }
                    Rectangle {
                        height: 32; width: 74; radius: 16
                        color: theme.surface
                        border.width: 1; border.color: theme.hairline
                        Text { anchors.centerIn: parent; text: i18n.s.reset; color: theme.textSecondary; font.pixelSize: 12; font.family: theme.persianFontFamily }
                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: focusToolsModule.resetTimer() }
                    }
                }

                Item { Layout.fillHeight: true }
            }
        }

        // =====================================================================
        // TAB 3: STOPWATCH WITH LAPS
        // =====================================================================
        Flickable {
            id: swFlick
            visible: root.tab === "stopwatch"
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            interactive: root.narrow
            boundsBehavior: Flickable.StopAtBounds
            contentWidth: width
            contentHeight: root.narrow ? Math.max(height, 400) : height

            GridLayout {
                width: swFlick.width
                height: swFlick.contentHeight
                columns: root.narrow ? 1 : 2
                columnSpacing: 10
                rowSpacing: 10

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredWidth: root.narrow ? swFlick.width : Math.round((swFlick.width - 10) * 0.52)
                    Layout.fillHeight: true
                    radius: 14
                    color: theme.fill
                    border.width: 1; border.color: theme.hairline

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 12
                    Item { Layout.fillHeight: true }
                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: i18n.digits(focusToolsModule.stopwatchText)
                        color: theme.textPrimary
                        font.pixelSize: 40
                        font.weight: Font.Light
                        font.family: theme.persianFontFamily
                    }
                    Row {
                        Layout.alignment: Qt.AlignHCenter
                        spacing: 8
                        Rectangle {
                            height: 30; width: 90; radius: 15
                            color: theme.accent
                            Text { anchors.centerIn: parent; text: focusToolsModule.stopwatchRunning ? i18n.s.pause : i18n.s.start; color: theme.onAccent; font.pixelSize: 11; font.weight: Font.DemiBold; font.family: theme.persianFontFamily }
                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: focusToolsModule.toggleStopwatch() }
                        }
                        Rectangle {
                            height: 30; width: 66; radius: 15
                            color: theme.fillSelected
                            border.width: 1; border.color: theme.outline
                            Text { anchors.centerIn: parent; text: i18n.s.lap; color: theme.textPrimary; font.pixelSize: 11; font.family: theme.persianFontFamily }
                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: focusToolsModule.lapStopwatch() }
                        }
                        Rectangle {
                            height: 30; width: 66; radius: 15
                            color: theme.surface
                            border.width: 1; border.color: theme.hairline
                            Text { anchors.centerIn: parent; text: i18n.s.reset; color: theme.textSecondary; font.pixelSize: 11; font.family: theme.persianFontFamily }
                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: focusToolsModule.resetStopwatch() }
                        }
                    }
                    Item { Layout.fillHeight: true }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredWidth: root.narrow ? swFlick.width : Math.round((swFlick.width - 10) * 0.48)
                Layout.fillHeight: true
                radius: 14
                color: theme.fill
                border.width: 1; border.color: theme.hairline

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 6
                    Text {
                        text: i18n.s.laps + " (" + i18n.digits(String(focusToolsModule.stopwatchLaps.length)) + ")"
                        color: theme.textSecondary
                        font.pixelSize: 12
                        font.weight: Font.DemiBold
                        font.family: theme.persianFontFamily
                    }
                    ListView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        spacing: 4
                        model: focusToolsModule.stopwatchLaps
                        delegate: Rectangle {
                            width: ListView.view.width
                            height: 26; radius: 7
                            color: Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.45)
                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                anchors.left: parent.left; anchors.leftMargin: 10
                                text: i18n.digits(modelData)
                                color: theme.textPrimary
                                font.pixelSize: 12
                                font.family: theme.persianFontFamily
                            }
                        }
                    }
                }
            }
            }
        }

        // =====================================================================
        // TAB 4: QUICK TOOLS (Calc/Units | Jalali↔Gregorian | Keyboard Fixer)
        // =====================================================================
        Rectangle {
            visible: root.tab === "tools"
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: 14
            color: theme.fill
            border.width: 1; border.color: theme.hairline

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 12
                spacing: 8

                // 1. Live Calculator & Unit Converter
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    Text {
                        text: i18n.s.calcTitle
                        color: theme.textSecondary
                        font.pixelSize: 11
                        font.family: theme.persianFontFamily
                        Layout.preferredWidth: 136
                        elide: Text.ElideRight
                    }
                    Rectangle {
                        Layout.fillWidth: true
                        height: 29; radius: 8
                        color: theme.inputBg
                        border.width: 1
                        border.color: calcIn.activeFocus ? theme.accent : theme.hairline
                        TextInput {
                            id: calcIn
                            anchors.fill: parent; anchors.margins: 6
                            color: theme.textPrimary
                            font.pixelSize: 12
                            selectByMouse: true
                            clip: true
                            onActiveFocusChanged: {
                                appController.textInputActive = activeFocus
                                if (activeFocus) appController.activateWindow()
                            }
                            Component.onDestruction: if (activeFocus) appController.textInputActive = false
                            onTextChanged: root.calcOutput = focusToolsModule.evaluateCalcOrUnit(text)
                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                text: i18n.s.calcPh
                                color: theme.textTertiary
                                font.pixelSize: 11
                                font.family: theme.persianFontFamily
                                visible: calcIn.text.length === 0
                            }
                        }
                    }
                    Rectangle {
                        visible: root.calcOutput.length > 0
                        height: 29
                        width: Math.max(78, calcOutTxt.implicitWidth + 18)
                        radius: 8
                        color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.18)
                        border.width: 1
                        border.color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.38)
                        Text {
                            id: calcOutTxt
                            anchors.centerIn: parent
                            text: "= " + root.calcOutput
                            color: theme.accent
                            font.pixelSize: 12
                            font.weight: Font.DemiBold
                        }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: focusToolsModule.copyToClipboard(root.calcOutput)
                        }
                    }
                }

                // 2. Jalali <-> Gregorian Date Converter
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    Text {
                        text: i18n.s.dateConvTitle
                        color: theme.textSecondary
                        font.pixelSize: 11
                        font.family: theme.persianFontFamily
                        Layout.preferredWidth: 136
                        elide: Text.ElideRight
                    }
                    Rectangle {
                        Layout.preferredWidth: 158
                        height: 29; radius: 8
                        color: theme.inputBg
                        border.width: 1
                        border.color: dtIn.activeFocus ? theme.accent : theme.hairline
                        TextInput {
                            id: dtIn
                            anchors.fill: parent; anchors.margins: 6
                            color: theme.textPrimary
                            font.pixelSize: 12
                            selectByMouse: true
                            clip: true
                            onActiveFocusChanged: {
                                appController.textInputActive = activeFocus
                                if (activeFocus) appController.activateWindow()
                            }
                            Component.onDestruction: if (activeFocus) appController.textInputActive = false
                            onTextChanged: root.dateOutput = focusToolsModule.convertDate(text)
                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                text: i18n.s.dateConvPh
                                color: theme.textTertiary
                                font.pixelSize: 11
                                font.family: theme.persianFontFamily
                                visible: dtIn.text.length === 0
                            }
                        }
                    }
                    Rectangle {
                        Layout.fillWidth: true
                        height: 29; radius: 8
                        color: Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.50)
                        border.width: 1; border.color: theme.hairline
                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            anchors.left: parent.left; anchors.right: parent.right; anchors.margins: 8
                            text: root.dateOutput.valid
                                  ? ((root.dateOutput.direction === "j2g" ? root.dateOutput.gregorianPretty : root.dateOutput.jalaliPretty)
                                     + (root.dateOutput.holiday && root.dateOutput.holiday.length > 0 ? (" · " + root.dateOutput.holiday) : ""))
                                  : "—"
                            color: root.dateOutput.valid ? theme.success : theme.textTertiary
                            font.pixelSize: 11
                            font.family: theme.persianFontFamily
                            elide: Text.ElideRight
                        }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: if (root.dateOutput.valid) focusToolsModule.copyToClipboard(root.dateOutput.direction === "j2g" ? root.dateOutput.gregorian : root.dateOutput.jalali)
                        }
                    }
                }

                // 3. Live Persian <-> English Keyboard Layout Fixer
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: 6

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6
                        Text {
                            text: i18n.s.layoutFixTitle
                            color: theme.textSecondary
                            font.pixelSize: 11
                            font.family: theme.persianFontFamily
                        }
                        Item { Layout.fillWidth: true }
                        Rectangle {
                            height: 23; width: 66; radius: 6
                            color: theme.accent
                            Text { anchors.centerIn: parent; text: i18n.s.toPersian; color: theme.onAccent; font.pixelSize: 10; font.weight: Font.DemiBold; font.family: theme.persianFontFamily }
                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: root.layoutOutput = focusToolsModule.fixKeyboardLayout(kbIn.text, true) }
                        }
                        Rectangle {
                            height: 23; width: 68; radius: 6
                            color: theme.fillSelected
                            border.width: 1; border.color: theme.hairline
                            Text { anchors.centerIn: parent; text: i18n.s.toEnglish; color: theme.textPrimary; font.pixelSize: 10; font.family: theme.persianFontFamily }
                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: root.layoutOutput = focusToolsModule.fixKeyboardLayout(kbIn.text, false) }
                        }
                        Rectangle {
                            visible: root.layoutOutput.length > 0
                            height: 23; width: cpLbl.implicitWidth + 14; radius: 6
                            color: theme.surface
                            border.width: 1; border.color: theme.accent
                            Text { id: cpLbl; anchors.centerIn: parent; text: i18n.s.copy; color: theme.accent; font.pixelSize: 10; font.weight: Font.DemiBold; font.family: theme.persianFontFamily }
                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: focusToolsModule.copyToClipboard(root.layoutOutput) }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        spacing: 8
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            radius: 9
                            color: theme.inputBg
                            border.width: 1
                            border.color: kbIn.activeFocus ? theme.accent : theme.hairline
                            TextArea {
                                id: kbIn
                                anchors.fill: parent; anchors.margins: 5
                                color: theme.textPrimary
                                font.pixelSize: 12
                                font.family: theme.persianFontFamily
                                placeholderText: i18n.s.layoutFixPh
                                placeholderTextColor: theme.textTertiary
                                wrapMode: TextArea.Wrap
                                background: null
                                selectByMouse: true
                                onActiveFocusChanged: {
                                    appController.textInputActive = activeFocus
                                    if (activeFocus) appController.activateWindow()
                                }
                                Component.onDestruction: if (activeFocus) appController.textInputActive = false
                                onTextChanged: {
                                    if (text.length === 0) root.layoutOutput = ""
                                    else root.layoutOutput = focusToolsModule.fixKeyboardLayout(text, root.autoDetectToPersian(text))
                                }
                            }
                        }
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            radius: 9
                            color: Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.50)
                            border.width: 1; border.color: theme.hairline
                            Text {
                                anchors.fill: parent; anchors.margins: 8
                                text: root.layoutOutput.length > 0 ? root.layoutOutput : "—"
                                color: root.layoutOutput.length > 0 ? theme.textPrimary : theme.textTertiary
                                font.pixelSize: 13
                                font.family: theme.persianFontFamily
                                wrapMode: Text.WordWrap
                            }
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: if (root.layoutOutput.length > 0) focusToolsModule.copyToClipboard(root.layoutOutput)
                            }
                        }
                    }
                }
            }
        }
    }
}
