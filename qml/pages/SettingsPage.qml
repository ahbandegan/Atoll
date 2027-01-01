import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../components"

Item {
    id: root

    LayoutMirroring.enabled: false
    LayoutMirroring.childrenInherit: false

    property string section: "general" // general | solar | music | appearance | bar | layout | modules | system
    property int previewIdx: 0
    readonly property bool compactRail: width < 550

    function pageLabel(pid) {
        const map = {
            ai:        i18n.s.pageAi,
            media:     i18n.s.pageMedia,
            monitor:   i18n.s.pageMonitor,
            devices:   i18n.s.pageDevices,
            clipboard: i18n.s.pageClipboard,
            notices:   i18n.s.pageNotices,
            planner:   i18n.s.pagePlanner,
            weather:   i18n.s.pageWeather,
            focus:     i18n.s.pageFocus,
            translate: i18n.s.pageTranslate,
            atena:     i18n.s.pageAtena
        }
        return map[pid] || pid
    }

    // Reusable clean toggle switch row
    component SettingToggle: RowLayout {
        property string label: ""
        property bool checked: false
        signal toggled(bool value)
        Layout.fillWidth: true
        spacing: 8
        Text {
            visible: label.length > 0
            text: label
            color: theme.textPrimary
            font.pixelSize: 11
            font.family: theme.persianFontFamily
            Layout.fillWidth: true
            elide: Text.ElideRight
        }
        Rectangle {
            width: 34; height: 19; radius: 9.5
            color: checked ? theme.accent : theme.track
            Behavior on color { enabled: settings.animationsEnabled; ColorAnimation { duration: 130 } }
            Rectangle {
                width: 15; height: 15; radius: 7.5
                anchors.verticalCenter: parent.verticalCenter
                x: checked ? parent.width - width - 2 : 2
                color: checked ? theme.onAccent : theme.textPrimary
                Behavior on x { enabled: settings.animationsEnabled; NumberAnimation { duration: 130; easing.type: Easing.OutCubic } }
            }
            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: toggled(!checked) }
        }
    }

    // Reusable choice chip
    component ChoiceChip: Rectangle {
        property string label: ""
        property bool active: false
        signal clicked()
        implicitHeight: 24
        implicitWidth: chipTxt.implicitWidth + 16
        height: implicitHeight
        width: implicitWidth
        radius: 7
        color: active ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.18)
                      : (chipMa.containsMouse ? theme.hover : Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.50))
        border.width: 1
        border.color: active ? theme.accent : theme.hairline
        Text {
            id: chipTxt
            anchors.centerIn: parent
            text: parent.label
            color: parent.active ? theme.textPrimary : theme.textSecondary
            font.pixelSize: 10
            font.family: theme.persianFontFamily
            font.weight: parent.active ? Font.DemiBold : Font.Normal
        }
        MouseArea { id: chipMa; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: parent.clicked() }
    }

    RowLayout {
        anchors.fill: parent
        spacing: 10

        // =====================================================================
        // LEFT NAVIGATION RAIL CARD (auto-compacts to icon rail below 550px!)
        // =====================================================================
        Rectangle {
            Layout.fillWidth: false
            Layout.minimumWidth: root.compactRail ? 44 : 146
            Layout.preferredWidth: root.compactRail ? 44 : 146
            Layout.maximumWidth: root.compactRail ? 44 : 146
            Layout.fillHeight: true
            radius: 14
            color: theme.fill
            border.width: 1; border.color: theme.hairline
            clip: true

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: root.compactRail ? 6 : 8
                spacing: 6

                Flickable {
                    id: settingsNavFlick
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    contentWidth: width
                    contentHeight: settingsNavCol.implicitHeight
                    clip: true
                    interactive: contentHeight > height
                    boundsBehavior: Flickable.StopAtBounds
                    ScrollBar.vertical: ScrollBar {
                        policy: settingsNavFlick.contentHeight > settingsNavFlick.height ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff
                        width: 4
                    }

                    Column {
                        id: settingsNavCol
                        width: settingsNavFlick.width
                        spacing: 3

                        Repeater {
                            model: [
                                { id: "general",    icon: "settings",   label: i18n.s.secGeneral },
                                { id: "solar",      icon: "planner",    label: i18n.s.secSolar },
                                { id: "music",      icon: "media",      label: i18n.s.secMusic },
                                { id: "appearance", icon: "sparkle",    label: i18n.s.secAppearance },
                                { id: "bar",        icon: "window",     label: i18n.s.secBar },
                                { id: "layout",     icon: "library",    label: i18n.s.secLayout },
                                { id: "modules",    icon: "monitor",    label: i18n.s.secModules },
                                { id: "system",     icon: "globe",      label: i18n.s.secSystem }
                            ]
                            delegate: Rectangle {
                                readonly property bool sel: root.section === modelData.id
                                width: settingsNavCol.width
                                height: 27; radius: 8
                                color: sel ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.16)
                                           : (navA.containsMouse ? theme.hover : "transparent")
                                border.width: sel ? 1 : 0
                                border.color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.38)

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: root.compactRail ? 0 : 8
                                    anchors.rightMargin: root.compactRail ? 0 : 8
                                    spacing: 7
                                    AtollIcon {
                                        Layout.alignment: root.compactRail ? Qt.AlignHCenter : Qt.AlignVCenter
                                        name: modelData.icon
                                        width: 13; height: 13
                                        color: sel ? theme.accent : theme.textTertiary
                                    }
                                    Text {
                                        visible: !root.compactRail
                                        Layout.fillWidth: true
                                        text: modelData.label
                                        color: sel ? theme.textPrimary : theme.textSecondary
                                        font.pixelSize: 11
                                        font.family: theme.persianFontFamily
                                        font.weight: sel ? Font.DemiBold : Font.Normal
                                        elide: Text.ElideRight
                                    }
                                }
                                MouseArea { id: navA; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: root.section = modelData.id }
                            }
                        }
                    }
                }

                Text {
                    visible: !root.compactRail && root.height >= 260
                    Layout.leftMargin: 6; Layout.rightMargin: 6
                    text: i18n.s.appName + " " + i18n.digits("1.1.0") + "\n" + platformBackend
                    color: theme.textTertiary
                    font.pixelSize: 10
                    font.family: theme.persianFontFamily
                    wrapMode: Text.Wrap
                    Layout.fillWidth: true
                }
            }
        }

        // =====================================================================
        // RIGHT SCROLLABLE SETTINGS STUDIO CARD
        // =====================================================================
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: 14
            color: theme.fill
            border.width: 1; border.color: theme.hairline

            Flickable {
                id: settingsFlick
                anchors.fill: parent
                anchors.margins: 12
                contentWidth: width
                contentHeight: sContent.implicitHeight + 12
                clip: true
                boundsBehavior: Flickable.StopAtBounds

                ColumnLayout {
                    id: sContent
                    width: settingsFlick.width - 4
                    spacing: 10

                    // =========================================================
                    // 1. GENERAL & LANGUAGE (EN / فارسی)
                    // =========================================================
                    ColumnLayout {
                        visible: root.section === "general"
                        Layout.fillWidth: true
                        spacing: 9

                        RowLayout {
                            Layout.fillWidth: true; spacing: 6
                            Text { text: i18n.s.languageLabel; color: theme.textSecondary; font.pixelSize: 11; font.family: theme.persianFontFamily; Layout.preferredWidth: 108 }
                            ChoiceChip { label: "English"; active: settings.language === "en"; onClicked: i18n.language = "en" }
                            ChoiceChip { label: "فارسی"; active: settings.language === "fa"; onClicked: i18n.language = "fa" }
                            Item { Layout.preferredWidth: 8 }
                            SettingToggle { visible: i18n.isPersian; label: i18n.s.persianDigitsLbl; checked: settings.persianDigits; onToggled: (v) => settings.persianDigits = v }
                        }

                        RowLayout {
                            Layout.fillWidth: true; spacing: 6
                            Text { text: i18n.s.collapsedStyle; color: theme.textSecondary; font.pixelSize: 11; font.family: theme.persianFontFamily; Layout.preferredWidth: 108 }
                            ChoiceChip { label: i18n.s.notchStyle; active: settings.collapsedStyle === "Notch"; onClicked: settings.collapsedStyle = "Notch" }
                            ChoiceChip { label: i18n.s.capsuleStyle; active: settings.collapsedStyle === "Capsule"; onClicked: settings.collapsedStyle = "Capsule" }
                            ChoiceChip { label: i18n.s.indicatorStyle; active: settings.collapsedStyle === "Indicator"; onClicked: settings.collapsedStyle = "Indicator" }
                        }

                        RowLayout {
                            Layout.fillWidth: true; spacing: 6
                            Text { text: i18n.s.position; color: theme.textSecondary; font.pixelSize: 11; font.family: theme.persianFontFamily; Layout.preferredWidth: 100 }
                            Flow {
                                Layout.fillWidth: true
                                spacing: 5
                                Repeater {
                                    model: [
                                        { id: "Top",     lbl: i18n.s.posTop },
                                        { id: "Bottom",  lbl: i18n.s.posBottom },
                                        { id: "Left",    lbl: i18n.s.posLeft },
                                        { id: "Right",   lbl: i18n.s.posRight },
                                        { id: "Taskbar", lbl: i18n.s.posTaskbar }
                                    ]
                                    delegate: ChoiceChip {
                                        label: modelData.lbl
                                        active: !settings.customPosition && settings.edgePlacement === modelData.id
                                        onClicked: {
                                            if (settings.customPosition) appController.resetCustomPosition()
                                            settings.edgePlacement = modelData.id
                                        }
                                    }
                                }
                                ChoiceChip {
                                    visible: settings.customPosition
                                    label: i18n.s.snapToEdge
                                    active: true
                                    onClicked: appController.resetCustomPosition()
                                }
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true; spacing: 6
                            Text { text: i18n.s.expandClock; color: theme.textSecondary; font.pixelSize: 11; font.family: theme.persianFontFamily; Layout.preferredWidth: 100 }
                            Flow {
                                Layout.fillWidth: true
                                spacing: 5
                                ChoiceChip { label: i18n.s.modeHover; active: settings.expandMode === "Hover"; onClicked: settings.expandMode = "Hover" }
                                ChoiceChip { label: i18n.s.modeClick; active: settings.expandMode === "Click"; onClicked: settings.expandMode = "Click" }
                                Repeater {
                                    model: [{ id: "Simple", lbl: "Simple" }, { id: "SevenSegment", lbl: "7-Seg" }, { id: "Serif", lbl: "Serif" }]
                                    delegate: ChoiceChip { label: modelData.lbl; active: settings.clockStyle === modelData.id; onClicked: settings.clockStyle = modelData.id }
                                }
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true; spacing: 6
                            Text { text: i18n.s.performance; color: theme.textSecondary; font.pixelSize: 11; font.family: theme.persianFontFamily; Layout.preferredWidth: 108 }
                            ChoiceChip { label: i18n.s.profSaver; active: settings.resourceProfile === "Saver"; onClicked: settings.resourceProfile = "Saver" }
                            ChoiceChip { label: i18n.s.profBalanced; active: settings.resourceProfile === "Balanced"; onClicked: settings.resourceProfile = "Balanced" }
                            ChoiceChip { label: i18n.s.profSmooth; active: settings.resourceProfile === "Smooth"; onClicked: settings.resourceProfile = "Smooth" }
                        }

                        RowLayout {
                            Layout.fillWidth: true; spacing: 10
                            Text { text: i18n.s.hoverDelay + " (" + i18n.digits(String(settings.hoverExpandDelayMs)) + "ms)"; color: theme.textSecondary; font.pixelSize: 10; font.family: theme.persianFontFamily; Layout.preferredWidth: 120 }
                            AtollSlider { Layout.fillWidth: true; from: 40; to: 500; stepSize: 20; wheelEnabled: true; value: settings.hoverExpandDelayMs; onMoved: (v) => settings.hoverExpandDelayMs = Math.round(v) }
                            Text { text: i18n.s.closeDelay + " (" + i18n.digits(String(settings.autoCollapseDelayMs)) + "ms)"; color: theme.textSecondary; font.pixelSize: 10; font.family: theme.persianFontFamily; Layout.preferredWidth: 100 }
                            AtollSlider { Layout.fillWidth: true; from: 120; to: 1200; stepSize: 40; wheelEnabled: true; value: settings.autoCollapseDelayMs; onMoved: (v) => settings.autoCollapseDelayMs = Math.round(v) }
                        }

                        Rectangle { Layout.fillWidth: true; height: 1; color: theme.hairline }

                        GridLayout {
                            Layout.fillWidth: true; columns: 2; columnSpacing: 20; rowSpacing: 7
                            SettingToggle { label: i18n.s.launchAtStartup; checked: settings.launchAtStartup; onToggled: (v) => settings.launchAtStartup = v }
                            SettingToggle { label: i18n.s.springAnimations; checked: settings.animationsEnabled; onToggled: (v) => settings.animationsEnabled = v }
                            SettingToggle { label: i18n.s.hideFullscreen; checked: settings.hideInFullscreen; onToggled: (v) => settings.hideInFullscreen = v }
                            SettingToggle { label: i18n.s.indicatorMaximized; checked: settings.indicatorOnMaximized; onToggled: (v) => settings.indicatorOnMaximized = v }
                            SettingToggle { label: i18n.s.oledShift; checked: settings.oledPixelShift; onToggled: (v) => settings.oledPixelShift = v }
                            SettingToggle { label: i18n.s.mousePassThrough; checked: settings.mousePassThrough; onToggled: (v) => appController.setMousePassThrough(v) }
                            SettingToggle { label: i18n.s.showDateClock; checked: settings.showDate; onToggled: (v) => settings.showDate = v }
                            SettingToggle { label: i18n.s.skydiveYield; checked: settings.skydiveYieldEnabled; onToggled: (v) => settings.skydiveYieldEnabled = v }
                        }
                    }

                    // =========================================================
                    // 2. SOLAR EXTRAS: IRANIAN CALENDAR + LIVE ALERTS
                    // =========================================================
                    ColumnLayout {
                        visible: root.section === "solar"
                        Layout.fillWidth: true
                        spacing: 8

                        Text { text: i18n.s.iranianCalendar; color: theme.accent; font.pixelSize: 12; font.weight: Font.DemiBold; font.family: theme.persianFontFamily }

                        RowLayout {
                            Layout.fillWidth: true; spacing: 6
                            ChoiceChip { label: i18n.s.solarHijri; active: settings.calendarType === "solar"; onClicked: settings.calendarType = "solar" }
                            ChoiceChip { label: i18n.s.gregorian; active: settings.calendarType === "gregorian"; onClicked: settings.calendarType = "gregorian" }
                            Item { Layout.preferredWidth: 10 }
                            ChoiceChip { label: i18n.s.saturday; active: settings.weekStartDay === "saturday"; onClicked: settings.weekStartDay = "saturday" }
                            ChoiceChip { label: i18n.s.monday; active: settings.weekStartDay === "monday"; onClicked: settings.weekStartDay = "monday" }
                            ChoiceChip { label: i18n.s.sunday; active: settings.weekStartDay === "sunday"; onClicked: settings.weekStartDay = "sunday" }
                        }

                        GridLayout {
                            Layout.fillWidth: true; columns: 2; columnSpacing: 20; rowSpacing: 6
                            SettingToggle { label: i18n.s.solarDualDateLbl; checked: settings.solarDualDate; onToggled: (v) => settings.solarDualDate = v }
                            SettingToggle { label: i18n.s.solarFridayLbl; checked: settings.solarFridayRed; onToggled: (v) => settings.solarFridayRed = v }
                            SettingToggle { label: i18n.s.solarHolidaysLbl; checked: settings.solarHolidays; onToggled: (v) => settings.solarHolidays = v }
                            SettingToggle { label: i18n.s.solarEventsLbl; checked: settings.solarEvents; onToggled: (v) => settings.solarEvents = v }
                            SettingToggle { label: i18n.s.solarNowruzLbl; checked: settings.solarNowruz; onToggled: (v) => settings.solarNowruz = v }
                            SettingToggle { label: i18n.s.solarNextHolidayLbl; checked: settings.solarNextHoliday; onToggled: (v) => settings.solarNextHoliday = v }
                        }

                        Rectangle { Layout.fillWidth: true; height: 1; color: theme.hairline }

                        RowLayout {
                            Layout.fillWidth: true; spacing: 8
                            Text { text: i18n.s.liveAlerts; color: theme.accent; font.pixelSize: 12; font.weight: Font.DemiBold; font.family: theme.persianFontFamily }
                            Item { Layout.fillWidth: true }
                            SettingToggle { label: ""; Layout.fillWidth: false; checked: settings.solarExtrasEnabled; onToggled: (v) => settings.solarExtrasEnabled = v }
                        }

                        // Sleek Scrollable Alert Preview Chips (replaces white ComboBox!)
                        RowLayout {
                            Layout.fillWidth: true; spacing: 6
                            Text { text: i18n.s.previewAlert; color: theme.textSecondary; font.pixelSize: 11; font.family: theme.persianFontFamily }
                            Flickable {
                                Layout.fillWidth: true
                                Layout.preferredHeight: 26
                                contentWidth: pvRow.implicitWidth
                                clip: true
                                boundsBehavior: Flickable.StopAtBounds
                                Row {
                                    id: pvRow
                                    spacing: 4
                                    Repeater {
                                        model: solarExtrasModule.previewSamples
                                        delegate: ChoiceChip {
                                            label: modelData.label
                                            active: root.previewIdx === index
                                            onClicked: {
                                                root.previewIdx = index
                                                solarExtrasModule.previewAlert(index)
                                            }
                                        }
                                    }
                                }
                            }
                            Rectangle {
                                Layout.preferredHeight: 25; Layout.preferredWidth: pvTxt.implicitWidth + 16; radius: 7; color: theme.accent
                                Text { id: pvTxt; anchors.centerIn: parent; text: i18n.s.preview; color: theme.onAccent; font.pixelSize: 10; font.weight: Font.DemiBold; font.family: theme.persianFontFamily }
                                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: solarExtrasModule.previewAlert(root.previewIdx) }
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true; spacing: 8
                            Text { text: i18n.s.alertDuration + " (" + i18n.digits((settings.alertDurationMs / 1000).toFixed(1)) + "s)"; color: theme.textSecondary; font.pixelSize: 11; font.family: theme.persianFontFamily; Layout.preferredWidth: 126 }
                            AtollSlider { Layout.fillWidth: true; from: 800; to: 4500; stepSize: 200; wheelEnabled: true; value: settings.alertDurationMs; onMoved: (v) => settings.alertDurationMs = Math.round(v) }
                        }

                        GridLayout {
                            Layout.fillWidth: true; columns: 2; columnSpacing: 20; rowSpacing: 6
                            SettingToggle { label: i18n.s.alertVolume; checked: settings.alertVolume; onToggled: (v) => settings.alertVolume = v }
                            SettingToggle { label: i18n.s.alertBrightness; checked: settings.alertBrightness; onToggled: (v) => settings.alertBrightness = v }
                            SettingToggle { label: i18n.s.alertCharging; checked: settings.alertCharger; onToggled: (v) => settings.alertCharger = v }
                            SettingToggle { label: i18n.s.alertUsbDrive; checked: settings.alertUsb; onToggled: (v) => settings.alertUsb = v }
                            SettingToggle { label: i18n.s.alertHeadset; checked: settings.alertHeadset; onToggled: (v) => settings.alertHeadset = v }
                            SettingToggle { label: i18n.s.alertCapsOn; checked: settings.alertCapsLock; onToggled: (v) => settings.alertCapsLock = v }
                            SettingToggle { label: i18n.s.alertLanguage; checked: settings.alertKeyboardLayout; onToggled: (v) => settings.alertKeyboardLayout = v }
                            SettingToggle { label: i18n.s.alertCopy; checked: settings.alertCopy; onToggled: (v) => settings.alertCopy = v }
                            SettingToggle { label: i18n.s.alertMicMuted; checked: settings.alertMicMute; onToggled: (v) => settings.alertMicMute = v }
                            SettingToggle { label: i18n.s.alertCameraOn; checked: settings.alertCameraPrivacy; onToggled: (v) => settings.alertCameraPrivacy = v }
                            SettingToggle { label: i18n.s.alertMicOn; checked: settings.alertMicPrivacy; onToggled: (v) => settings.alertMicPrivacy = v }
                            SettingToggle { label: i18n.s.pageMedia; checked: settings.alertPlayback; onToggled: (v) => settings.alertPlayback = v }
                        }
                    }

                    // =========================================================
                    // 3. LOCAL MUSIC LIBRARY & PLAYBACK
                    // =========================================================
                    ColumnLayout {
                        visible: root.section === "music"
                        Layout.fillWidth: true
                        spacing: 8

                        RowLayout {
                            Layout.fillWidth: true; spacing: 6
                            Text {
                                text: i18n.s.localFoldersTitle + " (" + i18n.digits(String(localMusicModule.trackCount)) + " " + i18n.s.tracksCount + ")"
                                color: theme.accent; font.pixelSize: 12; font.weight: Font.DemiBold; font.family: theme.persianFontFamily
                            }
                            Item { Layout.fillWidth: true }

                            Rectangle {
                                visible: localMusicModule.hasDefaultMusicDir && settings.localMusicFolders.indexOf(localMusicModule.defaultMusicDir) === -1
                                Layout.preferredHeight: 24; Layout.preferredWidth: impF.implicitWidth + 14; radius: 7
                                color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.16)
                                border.width: 1; border.color: theme.accent
                                Text { id: impF; anchors.centerIn: parent; text: i18n.s.importMusicDir; color: theme.accent; font.pixelSize: 10; font.weight: Font.DemiBold; font.family: theme.persianFontFamily }
                                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: localMusicModule.addDefaultMusicFolder() }
                            }

                            Rectangle {
                                Layout.preferredHeight: 24; Layout.preferredWidth: addF2.implicitWidth + 14; radius: 7; color: theme.accent
                                Text { id: addF2; anchors.centerIn: parent; text: i18n.s.addFolder; color: theme.onAccent; font.pixelSize: 10; font.weight: Font.DemiBold; font.family: theme.persianFontFamily }
                                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: localMusicModule.addFolderDialog() }
                            }

                            Rectangle {
                                Layout.preferredHeight: 24; Layout.preferredWidth: res2.implicitWidth + 14; radius: 7
                                color: Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.55)
                                border.width: 1; border.color: theme.hairline
                                Text { id: res2; anchors.centerIn: parent; text: i18n.s.rescan; color: theme.textPrimary; font.pixelSize: 10; font.family: theme.persianFontFamily }
                                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: localMusicModule.rescan() }
                            }
                        }

                        Repeater {
                            model: settings.localMusicFolders
                            delegate: Rectangle {
                                Layout.fillWidth: true; height: 28; radius: 8
                                color: Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.48)
                                border.width: 1; border.color: theme.hairline
                                RowLayout {
                                    anchors.fill: parent; anchors.leftMargin: 9; anchors.rightMargin: 9; spacing: 7
                                    AtollIcon { name: "folder"; width: 13; height: 13; color: theme.accent }
                                    Text { text: modelData; color: theme.textPrimary; font.pixelSize: 11; elide: Text.ElideMiddle; Layout.fillWidth: true }
                                    AtollIcon {
                                        name: "close"; width: 11; height: 11; color: theme.textTertiary
                                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: localMusicModule.removeFolder(modelData) }
                                    }
                                }
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true; spacing: 8
                            Text { text: i18n.s.crossfadeLbl + " (" + i18n.digits(String(settings.localMusicCrossfadeSec)) + "s)"; color: theme.textSecondary; font.pixelSize: 11; font.family: theme.persianFontFamily; Layout.preferredWidth: 140 }
                            AtollSlider { Layout.fillWidth: true; from: 0; to: 12; stepSize: 1; wheelEnabled: true; value: settings.localMusicCrossfadeSec; onMoved: (v) => settings.localMusicCrossfadeSec = Math.round(v) }
                        }

                        GridLayout {
                            Layout.fillWidth: true; columns: 2; columnSpacing: 20; rowSpacing: 7
                            SettingToggle { label: i18n.s.gaplessLbl; checked: settings.localMusicGapless; onToggled: (v) => settings.localMusicGapless = v }
                            SettingToggle { label: i18n.s.normalizeLbl; checked: settings.localMusicNormalize; onToggled: (v) => settings.localMusicNormalize = v }
                            SettingToggle { label: i18n.s.smartShuffleLbl; checked: settings.localMusicSmartShuffle; onToggled: (v) => settings.localMusicSmartShuffle = v }
                            SettingToggle { label: i18n.s.pauseUnplugLbl; checked: settings.localMusicPauseOnUnplug; onToggled: (v) => settings.localMusicPauseOnUnplug = v }
                            SettingToggle { label: i18n.s.pauseOtherLbl; checked: settings.localMusicPauseOnOtherApp; onToggled: (v) => settings.localMusicPauseOnOtherApp = v }
                            SettingToggle { label: i18n.s.skipShortLbl; checked: settings.localMusicSkipShort; onToggled: (v) => settings.localMusicSkipShort = v }
                            SettingToggle { label: i18n.s.recursiveLbl; checked: settings.localMusicRecursive; onToggled: (v) => settings.localMusicRecursive = v }
                            SettingToggle { label: i18n.s.dedupeLbl; checked: settings.localMusicDedupe; onToggled: (v) => settings.localMusicDedupe = v }
                            SettingToggle { label: i18n.s.resumeStateLbl; checked: settings.localMusicResumeState; onToggled: (v) => settings.localMusicResumeState = v }
                        }
                    }

                    // =========================================================
                    // 4. APPEARANCE & THEMES
                    // =========================================================
                    ColumnLayout {
                        visible: root.section === "appearance"
                        Layout.fillWidth: true
                        spacing: 9

                        GridLayout {
                            Layout.fillWidth: true
                            columns: Math.max(2, Math.floor(parent.width / 140))
                            columnSpacing: 7; rowSpacing: 7

                            Repeater {
                                model: theme.availableThemes
                                delegate: Rectangle {
                                    readonly property bool sel: theme.currentThemeId === modelData.id
                                    Layout.fillWidth: true; height: 42; radius: 10
                                    color: modelData.surface
                                    border.width: sel ? 2 : 1
                                    border.color: sel ? theme.accent : theme.outline
                                    RowLayout {
                                        anchors.fill: parent; anchors.margins: 8; spacing: 7
                                        Rectangle { width: 12; height: 12; radius: 6; color: modelData.accent }
                                        Column {
                                            Layout.fillWidth: true
                                            Text { text: modelData.name; color: modelData.textPrimary; font.pixelSize: 11; font.weight: Font.DemiBold; elide: Text.ElideRight; width: parent.width }
                                            Text { text: modelData.builtIn ? "Built-in" : "Custom"; color: modelData.textPrimary; opacity: 0.55; font.pixelSize: 9 }
                                        }
                                    }
                                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: theme.selectTheme(modelData.id) }
                                }
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true; spacing: 6
                            Text { text: i18n.s.accentColor; color: theme.textSecondary; font.pixelSize: 11; font.family: theme.persianFontFamily; Layout.preferredWidth: 88 }
                            ChoiceChip { label: "Theme"; active: settings.customAccent.length === 0; onClicked: settings.customAccent = "" }
                            Repeater {
                                model: ["#CBA6F7", "#89B4FA", "#74C7EC", "#94E2D5", "#A6E3A1", "#F9E2AF", "#FAB387", "#F38BA8", "#F5C2E7"]
                                delegate: Rectangle {
                                    readonly property bool sel: settings.customAccent.toLowerCase() === modelData.toLowerCase()
                                    width: 19; height: 19; radius: 9.5; color: modelData
                                    border.width: sel ? 2 : 0; border.color: theme.textPrimary
                                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: settings.customAccent = modelData }
                                }
                            }
                            Item { Layout.fillWidth: true }
                            ChoiceChip { label: i18n.s.reloadCustom; active: false; onClicked: theme.reloadCustomThemes() }
                        }

                        RowLayout {
                            Layout.fillWidth: true; spacing: 8
                            Text { text: i18n.s.opacity + " " + i18n.digits(Math.round(theme.backgroundOpacity * 100) + "%"); color: theme.textSecondary; font.pixelSize: 11; font.family: theme.persianFontFamily; Layout.preferredWidth: 86 }
                            AtollSlider { Layout.fillWidth: true; from: 0.60; to: 1.0; stepSize: 0.02; wheelEnabled: true; value: theme.backgroundOpacity; onMoved: (v) => theme.backgroundOpacity = v }
                            Text { text: i18n.s.radius + " " + i18n.digits(settings.cornerRadius + "px"); color: theme.textSecondary; font.pixelSize: 11; font.family: theme.persianFontFamily; Layout.preferredWidth: 78 }
                            AtollSlider { Layout.fillWidth: true; from: 8; to: 28; stepSize: 1; wheelEnabled: true; value: settings.cornerRadius; onMoved: (v) => settings.cornerRadius = Math.round(v) }
                        }

                        RowLayout {
                            Layout.fillWidth: true; spacing: 8
                            Text { text: i18n.s.border + " " + i18n.digits(settings.borderWidth.toFixed(1) + "px"); color: theme.textSecondary; font.pixelSize: 11; font.family: theme.persianFontFamily; Layout.preferredWidth: 86 }
                            AtollSlider { Layout.fillWidth: true; from: 0.0; to: 2.5; stepSize: 0.5; wheelEnabled: true; value: settings.borderWidth; onMoved: (v) => settings.borderWidth = v }
                            Text { text: i18n.s.scale + " " + i18n.digits(Math.round(settings.uiScale * 100) + "%"); color: theme.textSecondary; font.pixelSize: 11; font.family: theme.persianFontFamily; Layout.preferredWidth: 78 }
                            AtollSlider { Layout.fillWidth: true; from: 0.85; to: 1.25; stepSize: 0.05; wheelEnabled: true; value: settings.uiScale; onMoved: (v) => settings.uiScale = Math.round(v * 20) / 20.0 }
                        }

                        RowLayout {
                            Layout.fillWidth: true; spacing: 6
                            Text { text: i18n.s.font; color: theme.textSecondary; font.pixelSize: 11; font.family: theme.persianFontFamily; Layout.preferredWidth: 52 }
                            Repeater {
                                model: [
                                    { id: "", lbl: "Auto" },
                                    { id: "Estedad", lbl: "Estedad" },
                                    { id: "Vazirmatn", lbl: "Vazirmatn" },
                                    { id: "Inter", lbl: "Inter" },
                                    { id: "JetBrains Mono", lbl: "JetBrains" }
                                ]
                                delegate: ChoiceChip { label: modelData.lbl; active: settings.fontFamily === modelData.id; onClicked: theme.fontFamily = modelData.id }
                            }
                        }
                    }

                    // =========================================================
                    // 5. ISLAND BAR
                    // =========================================================
                    ColumnLayout {
                        visible: root.section === "bar"
                        Layout.fillWidth: true
                        spacing: 9

                        RowLayout {
                            Layout.fillWidth: true; spacing: 16
                            SettingToggle { label: i18n.s.autoWidthLbl; checked: settings.autoWidth; onToggled: (v) => settings.autoWidth = v }
                            SettingToggle {
                                label: i18n.s.showClockLbl
                                checked: settings.showClock && settings.collapsedSlots.indexOf("clock") !== -1
                                onToggled: (v) => {
                                    settings.showClock = v
                                    let slots = settings.collapsedSlots.slice()
                                    const idx = slots.indexOf("clock")
                                    if (v && idx === -1) { slots.push("clock"); settings.collapsedSlots = slots }
                                    else if (!v && idx !== -1) { slots.splice(idx, 1); settings.collapsedSlots = slots }
                                }
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true; spacing: 8
                            Text { text: i18n.s.barHeightLbl + " (" + i18n.digits(settings.collapsedHeight + "px") + ")"; color: theme.textSecondary; font.pixelSize: 11; font.family: theme.persianFontFamily; Layout.preferredWidth: 120 }
                            AtollSlider { Layout.fillWidth: true; from: 30; to: 48; stepSize: 2; wheelEnabled: true; value: settings.collapsedHeight; onMoved: (v) => settings.collapsedHeight = Math.round(v) }
                        }

                        RowLayout {
                            visible: !settings.autoWidth
                            Layout.fillWidth: true; spacing: 8
                            Text { text: i18n.s.fixedWidthLbl + " (" + i18n.digits(settings.collapsedWidth + "px") + ")"; color: theme.textSecondary; font.pixelSize: 11; font.family: theme.persianFontFamily; Layout.preferredWidth: 120 }
                            AtollSlider { Layout.fillWidth: true; from: 140; to: 620; stepSize: 10; wheelEnabled: true; value: settings.collapsedWidth; onMoved: (v) => settings.collapsedWidth = Math.round(v) }
                        }

                        Rectangle { Layout.fillWidth: true; height: 1; color: theme.hairline }
                        Text { text: i18n.s.collapsedItemsHint; color: theme.textSecondary; font.pixelSize: 11; font.weight: Font.DemiBold; font.family: theme.persianFontFamily }

                        ColumnLayout {
                            id: slotOrderCol
                            Layout.fillWidth: true; spacing: 5

                            function slotLabel(id) {
                                const map = {
                                    quota:   i18n.s.pageAi,
                                    media:   i18n.s.pageMedia,
                                    timer:   i18n.s.timerTab + " / " + i18n.s.pomodoroTab,
                                    cpu:     "CPU (%)",
                                    mem:     "RAM (%)",
                                    apps:    i18n.s.openApps,
                                    devices: i18n.s.pageDevices,
                                    files:   i18n.s.fileTransfer,
                                    notices: i18n.s.pageNotices,
                                    agenda:  i18n.s.pagePlanner,
                                    weather: i18n.s.pageWeather,
                                    clock:   i18n.s.showClockLbl
                                }
                                return map[id] || id
                            }

                            Repeater {
                                model: settings.collapsedSlotOrder
                                delegate: Rectangle {
                                    readonly property string sid: modelData
                                    readonly property bool isOn: sid === "clock"
                                        ? (settings.showClock && settings.collapsedSlots.indexOf("clock") !== -1)
                                        : (settings.collapsedSlots.indexOf(sid) !== -1)
                                    Layout.fillWidth: true; height: 28; radius: 7
                                    color: Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.42)
                                    border.width: 1; border.color: theme.hairline

                                    RowLayout {
                                        anchors.fill: parent; anchors.leftMargin: 9; anchors.rightMargin: 9; spacing: 8
                                        Text { text: slotOrderCol.slotLabel(sid); color: isOn ? theme.textPrimary : theme.textTertiary; font.pixelSize: 11; font.family: theme.persianFontFamily; Layout.fillWidth: true }
                                        Rectangle {
                                            visible: index > 0; width: 22; height: 19; radius: 5; color: theme.fill
                                            AtollIcon { anchors.centerIn: parent; name: "chevron-up"; width: 10; height: 10; color: theme.textSecondary }
                                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: { let o = settings.collapsedSlotOrder.slice(); let t = o[index - 1]; o[index - 1] = o[index]; o[index] = t; settings.collapsedSlotOrder = o } }
                                        }
                                        Rectangle {
                                            visible: index < settings.collapsedSlotOrder.length - 1; width: 22; height: 19; radius: 5; color: theme.fill
                                            AtollIcon { anchors.centerIn: parent; name: "chevron-down"; width: 10; height: 10; color: theme.textSecondary }
                                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: { let o = settings.collapsedSlotOrder.slice(); let t = o[index + 1]; o[index + 1] = o[index]; o[index] = t; settings.collapsedSlotOrder = o } }
                                        }
                                        Rectangle {
                                            width: 32; height: 18; radius: 9; color: isOn ? theme.accent : theme.track
                                            Rectangle { width: 14; height: 14; radius: 7; anchors.verticalCenter: parent.verticalCenter; x: isOn ? 16 : 2; color: isOn ? theme.onAccent : theme.textPrimary }
                                            MouseArea {
                                                anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                                                onClicked: {
                                                    let slots = settings.collapsedSlots.slice()
                                                    const idx = slots.indexOf(sid)
                                                    if (idx === -1) {
                                                        slots.push(sid)
                                                        if (sid === "clock") settings.showClock = true
                                                    } else {
                                                        slots.splice(idx, 1)
                                                        if (sid === "clock") settings.showClock = false
                                                    }
                                                    settings.collapsedSlots = slots
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }

                    // =========================================================
                    // 6. PAGES & SIZE
                    // =========================================================
                    ColumnLayout {
                        visible: root.section === "layout"
                        Layout.fillWidth: true
                        spacing: 8

                        RowLayout {
                            Layout.fillWidth: true; spacing: 10
                            Text { text: i18n.s.panelWidth + " (" + i18n.digits(settings.expandedWidth + "px") + ")"; color: theme.textSecondary; font.pixelSize: 11; font.family: theme.persianFontFamily; Layout.preferredWidth: 132 }
                            AtollSlider { Layout.fillWidth: true; from: 420; to: 1080; stepSize: 10; wheelEnabled: true; value: settings.expandedWidth; onMoved: (v) => settings.expandedWidth = Math.round(v) }
                        }
                        RowLayout {
                            Layout.fillWidth: true; spacing: 10
                            Text { text: i18n.s.panelHeight + " (" + i18n.digits(settings.expandedHeight + "px") + ")"; color: theme.textSecondary; font.pixelSize: 11; font.family: theme.persianFontFamily; Layout.preferredWidth: 132 }
                            AtollSlider { Layout.fillWidth: true; from: 260; to: 560; stepSize: 10; wheelEnabled: true; value: settings.expandedHeight; onMoved: (v) => settings.expandedHeight = Math.round(v) }
                        }

                        Rectangle { Layout.fillWidth: true; height: 1; color: theme.hairline }
                        Text { text: i18n.s.enabledPagesOrder; color: theme.textSecondary; font.pixelSize: 11; font.weight: Font.DemiBold; font.family: theme.persianFontFamily }

                        Repeater {
                            model: settings.pageOrder
                            delegate: Rectangle {
                                readonly property string pid: modelData
                                readonly property bool isOn: settings.enabledPages.indexOf(pid) !== -1
                                Layout.fillWidth: true; height: 29; radius: 7
                                color: Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.42)
                                border.width: 1; border.color: theme.hairline

                                RowLayout {
                                    anchors.fill: parent; anchors.leftMargin: 9; anchors.rightMargin: 9; spacing: 8
                                    AtollIcon { name: pid; width: 14; height: 14; color: isOn ? theme.accent : theme.textTertiary }
                                    Text { text: root.pageLabel(pid); color: isOn ? theme.textPrimary : theme.textTertiary; font.pixelSize: 11; font.family: theme.persianFontFamily; Layout.fillWidth: true }
                                    Rectangle {
                                        visible: index > 0; width: 22; height: 19; radius: 5; color: theme.fill
                                        AtollIcon { anchors.centerIn: parent; name: "chevron-up"; width: 10; height: 10; color: theme.textSecondary }
                                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: { let o = settings.pageOrder.slice(); let t = o[index - 1]; o[index - 1] = o[index]; o[index] = t; settings.pageOrder = o } }
                                    }
                                    Rectangle {
                                        visible: index < settings.pageOrder.length - 1; width: 22; height: 19; radius: 5; color: theme.fill
                                        AtollIcon { anchors.centerIn: parent; name: "chevron-down"; width: 10; height: 10; color: theme.textSecondary }
                                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: { let o = settings.pageOrder.slice(); let t = o[index + 1]; o[index + 1] = o[index]; o[index] = t; settings.pageOrder = o } }
                                    }
                                    Rectangle {
                                        width: 32; height: 18; radius: 9; color: isOn ? theme.accent : theme.track
                                        Rectangle { width: 14; height: 14; radius: 7; anchors.verticalCenter: parent.verticalCenter; x: isOn ? 16 : 2; color: isOn ? theme.onAccent : theme.textPrimary }
                                        MouseArea {
                                            anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                                            onClicked: {
                                                let list = settings.enabledPages.slice()
                                                const idx = list.indexOf(pid)
                                                if (idx === -1) list.push(pid); else if (list.length > 1) list.splice(idx, 1)
                                                settings.enabledPages = list
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }

                    // =========================================================
                    // 7. MODULES (Telemetry, Clipboard Retention, Pomodoro, Weather, Battery)
                    // =========================================================
                    ColumnLayout {
                        visible: root.section === "modules"
                        Layout.fillWidth: true
                        spacing: 9

                        GridLayout {
                            Layout.fillWidth: true; columns: 2; columnSpacing: 20; rowSpacing: 7
                            SettingToggle { label: i18n.s.quotaNoticesLbl; checked: settings.quotaAlertsEnabled; onToggled: (v) => settings.quotaAlertsEnabled = v }
                            SettingToggle { label: i18n.s.nestedRingsLbl; checked: settings.nestedQuotaRings; onToggled: (v) => settings.nestedQuotaRings = v }
                            SettingToggle { label: i18n.s.hwTempsLbl; checked: settings.showTemperatures; onToggled: (v) => settings.showTemperatures = v }
                            SettingToggle { label: i18n.s.recordClipLbl; checked: settings.clipboardRecordEnabled; onToggled: (v) => settings.clipboardRecordEnabled = v }
                            SettingToggle { label: i18n.s.batEstLbl; checked: settings.deviceTimeEstimates; onToggled: (v) => settings.deviceTimeEstimates = v }
                            SettingToggle { label: i18n.s.pomoDndLbl; checked: settings.pomodoroDnd; onToggled: (v) => settings.pomodoroDnd = v }
                        }

                        Rectangle { Layout.fillWidth: true; height: 1; color: theme.hairline }

                        RowLayout {
                            Layout.fillWidth: true; spacing: 6
                            Text { text: i18n.s.monitorPalLbl; color: theme.textSecondary; font.pixelSize: 11; font.family: theme.persianFontFamily; Layout.preferredWidth: 112 }
                            Repeater {
                                model: ["Theme", "Sea", "Graphite", "Warm"]
                                delegate: ChoiceChip { label: modelData; active: settings.monitorPalette === modelData; onClicked: settings.monitorPalette = modelData }
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true; spacing: 6
                            Text { text: i18n.s.cpuCoreViewLbl; color: theme.textSecondary; font.pixelSize: 11; font.family: theme.persianFontFamily; Layout.preferredWidth: 112 }
                            Repeater {
                                model: ["Auto", "Columns", "Matrix"]
                                delegate: ChoiceChip { label: modelData; active: settings.monitorCoreMode === modelData; onClicked: settings.monitorCoreMode = modelData }
                            }
                            Item { Layout.fillWidth: true }
                            Text { text: i18n.s.pageWeather; color: theme.textSecondary; font.pixelSize: 11; font.family: theme.persianFontFamily }
                            Repeater {
                                model: ["C", "F"]
                                delegate: ChoiceChip { label: "°" + modelData; active: settings.weatherUnit === modelData; onClicked: settings.weatherUnit = modelData }
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true; spacing: 6
                            Text { text: i18n.s.clipRetentionLbl; color: theme.textSecondary; font.pixelSize: 11; font.family: theme.persianFontFamily; Layout.preferredWidth: 112 }
                            Repeater {
                                model: [
                                    { id: "clear_on_exit", lbl: i18n.s.retExit },
                                    { id: "1d",            lbl: i18n.s.ret1d },
                                    { id: "7d",            lbl: i18n.s.ret7d },
                                    { id: "30d",           lbl: i18n.s.ret30d }
                                ]
                                delegate: ChoiceChip { label: modelData.lbl; active: settings.clipboardRetention === modelData.id; onClicked: settings.clipboardRetention = modelData.id }
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true; spacing: 8
                            Text { text: i18n.s.pomoDurLbl; color: theme.textSecondary; font.pixelSize: 11; font.family: theme.persianFontFamily; Layout.preferredWidth: 148; elide: Text.ElideRight }
                            Text { text: i18n.digits(settings.pomodoroFocusMin + "m"); color: theme.accent; font.pixelSize: 10; font.weight: Font.DemiBold }
                            AtollSlider { Layout.fillWidth: true; from: 10; to: 60; stepSize: 5; wheelEnabled: true; value: settings.pomodoroFocusMin; onMoved: (v) => settings.pomodoroFocusMin = Math.round(v) }
                            Text { text: i18n.digits(settings.pomodoroShortMin + "m"); color: theme.success; font.pixelSize: 10; font.weight: Font.DemiBold }
                            AtollSlider { Layout.fillWidth: true; from: 2; to: 15; stepSize: 1; wheelEnabled: true; value: settings.pomodoroShortMin; onMoved: (v) => settings.pomodoroShortMin = Math.round(v) }
                            Text { text: i18n.digits(settings.pomodoroLongMin + "m"); color: theme.working; font.pixelSize: 10; font.weight: Font.DemiBold }
                            AtollSlider { Layout.fillWidth: true; from: 10; to: 35; stepSize: 5; wheelEnabled: true; value: settings.pomodoroLongMin; onMoved: (v) => settings.pomodoroLongMin = Math.round(v) }
                        }

                        RowLayout {
                            Layout.fillWidth: true; spacing: 8
                            Text { text: i18n.s.batWarnLbl + " (" + i18n.digits(settings.deviceWarnThreshold + "%") + ")"; color: theme.textSecondary; font.pixelSize: 11; font.family: theme.persianFontFamily; Layout.preferredWidth: 112 }
                            AtollSlider { Layout.fillWidth: true; from: 10; to: 45; stepSize: 5; wheelEnabled: true; value: settings.deviceWarnThreshold; onMoved: (v) => settings.deviceWarnThreshold = Math.round(v) }
                            Text { text: i18n.s.batCritLbl + " (" + i18n.digits(settings.deviceCritThreshold + "%") + ")"; color: theme.textSecondary; font.pixelSize: 11; font.family: theme.persianFontFamily; Layout.preferredWidth: 78 }
                            AtollSlider { Layout.fillWidth: true; from: 5; to: 25; stepSize: 5; wheelEnabled: true; value: settings.deviceCritThreshold; onMoved: (v) => settings.deviceCritThreshold = Math.round(v) }
                        }
                    }

                    // =========================================================
                    // 8. ABOUT, PRESETS, SHORTCUTS, BACKUP & UPDATES
                    // =========================================================
                    ColumnLayout {
                        visible: root.section === "system"
                        Layout.fillWidth: true
                        spacing: 9

                        Text { text: i18n.s.presetsTitle; color: theme.accent; font.pixelSize: 12; font.weight: Font.DemiBold; font.family: theme.persianFontFamily }
                        RowLayout {
                            Layout.fillWidth: true; spacing: 6
                            ChoiceChip { label: i18n.s.presetMinimal; active: false; onClicked: settings.applyPreset("minimal") }
                            ChoiceChip { label: i18n.s.presetSolar; active: false; onClicked: settings.applyPreset("solar") }
                            ChoiceChip { label: i18n.s.presetMusic; active: false; onClicked: settings.applyPreset("music") }
                            ChoiceChip { label: i18n.s.presetProd; active: false; onClicked: settings.applyPreset("productivity") }
                        }

                        Rectangle { Layout.fillWidth: true; height: 1; color: theme.hairline }

                        // Editable Global Shortcuts
                        Text { text: i18n.s.hotkeysLbl; color: theme.accent; font.pixelSize: 12; font.weight: Font.DemiBold; font.family: theme.persianFontFamily }
                        RowLayout {
                            Layout.fillWidth: true; spacing: 8
                            Text { text: i18n.s.trayExpand; color: theme.textSecondary; font.pixelSize: 11; font.family: theme.persianFontFamily }
                            Rectangle {
                                Layout.preferredWidth: 112; height: 25; radius: 7; color: theme.inputBg
                                border.width: 1; border.color: hkToggleIn.activeFocus ? theme.accent : theme.hairline
                                TextInput {
                                    id: hkToggleIn
                                    anchors.fill: parent; anchors.margins: 4
                                    horizontalAlignment: TextInput.AlignHCenter
                                    text: settings.hotkeyToggle
                                    color: theme.textPrimary; font.pixelSize: 11
                                    selectByMouse: true; clip: true
                                    onActiveFocusChanged: { appController.textInputActive = activeFocus; if (activeFocus) appController.activateWindow() }
                                    Component.onDestruction: if (activeFocus) appController.textInputActive = false
                                    onEditingFinished: if (text.trim().length > 0) settings.hotkeyToggle = text.trim()
                                }
                            }
                            Item { Layout.preferredWidth: 8 }
                            Text { text: i18n.s.mousePassThrough; color: theme.textSecondary; font.pixelSize: 11; font.family: theme.persianFontFamily }
                            Rectangle {
                                Layout.preferredWidth: 112; height: 25; radius: 7; color: theme.inputBg
                                border.width: 1; border.color: hkPassIn.activeFocus ? theme.accent : theme.hairline
                                TextInput {
                                    id: hkPassIn
                                    anchors.fill: parent; anchors.margins: 4
                                    horizontalAlignment: TextInput.AlignHCenter
                                    text: settings.hotkeyPassThrough
                                    color: theme.textPrimary; font.pixelSize: 11
                                    selectByMouse: true; clip: true
                                    onActiveFocusChanged: { appController.textInputActive = activeFocus; if (activeFocus) appController.activateWindow() }
                                    Component.onDestruction: if (activeFocus) appController.textInputActive = false
                                    onEditingFinished: if (text.trim().length > 0) settings.hotkeyPassThrough = text.trim()
                                }
                            }
                        }

                        Rectangle { Layout.fillWidth: true; height: 1; color: theme.hairline }

                        Text { text: i18n.s.backupTitle; color: theme.accent; font.pixelSize: 12; font.weight: Font.DemiBold; font.family: theme.persianFontFamily }
                        RowLayout {
                            Layout.fillWidth: true; spacing: 7

                            Rectangle {
                                Layout.preferredHeight: 27; Layout.preferredWidth: expTxt.implicitWidth + 18; radius: 8
                                color: Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.55)
                                border.width: 1; border.color: theme.hairline
                                Text { id: expTxt; anchors.centerIn: parent; text: i18n.s.exportBackup; color: theme.textPrimary; font.pixelSize: 10; font.family: theme.persianFontFamily }
                                MouseArea {
                                    anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                                    onClicked: {
                                        const p = settings.exportBackup()
                                        if (p.length > 0) appController.showAlert(i18n.s.exportBackup, p, "info", 3500)
                                    }
                                }
                            }

                            Rectangle {
                                Layout.preferredHeight: 27; Layout.preferredWidth: impTxt.implicitWidth + 18; radius: 8
                                color: Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.55)
                                border.width: 1; border.color: theme.hairline
                                Text { id: impTxt; anchors.centerIn: parent; text: i18n.s.importBackup; color: theme.textPrimary; font.pixelSize: 10; font.family: theme.persianFontFamily }
                                MouseArea {
                                    anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                                    onClicked: {
                                        appController.dialogOpen = true
                                        const ok = settings.importBackupDialog()
                                        appController.dialogOpen = false
                                        if (ok) appController.showAlert(i18n.s.importBackup, i18n.s.backupImported, "info", 3500)
                                    }
                                }
                            }

                            Rectangle {
                                Layout.preferredHeight: 27; Layout.preferredWidth: updTxt.implicitWidth + 18; radius: 8; color: theme.accent
                                Text { id: updTxt; anchors.centerIn: parent; text: i18n.s.checkUpdates; color: theme.onAccent; font.pixelSize: 10; font.weight: Font.DemiBold; font.family: theme.persianFontFamily }
                                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: solarExtrasModule.checkForUpdates() }
                            }

                            Text {
                                visible: solarExtrasModule.updateStatus.length > 0
                                text: solarExtrasModule.updateStatus
                                color: theme.success; font.pixelSize: 10; font.family: theme.persianFontFamily
                                elide: Text.ElideRight; Layout.fillWidth: true
                            }
                        }

                        Rectangle { Layout.fillWidth: true; height: 1; color: theme.hairline }

                        Text {
                            text: "Secret Vault: " + vault.backendName + " · Config: " + settings.configDir
                            color: theme.textTertiary; font.pixelSize: 10; elide: Text.ElideMiddle; Layout.fillWidth: true
                        }

                        Rectangle {
                            height: 28; width: rstTxt.implicitWidth + 24; radius: 8
                            color: Qt.rgba(theme.danger.r, theme.danger.g, theme.danger.b, 0.14)
                            border.width: 1; border.color: theme.danger
                            Text { id: rstTxt; anchors.centerIn: parent; text: i18n.s.resetAll; color: theme.danger; font.pixelSize: 11; font.weight: Font.DemiBold; font.family: theme.persianFontFamily }
                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: settings.resetToDefaults() }
                        }
                    }
                }
            }
        }
    }
}
