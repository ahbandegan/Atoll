import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../components"

Item {
    id: root

    property string section: "general" // general | appearance | bar | layout | modules | system

    // Reusable clean toggle switch row
    component SettingToggle: RowLayout {
        property string label: ""
        property bool checked: false
        signal toggled(bool value)
        Layout.fillWidth: true
        Text { text: label; color: theme.textPrimary; font.pixelSize: 11; Layout.fillWidth: true; elide: Text.ElideRight }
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
        height: 23
        width: chipTxt.implicitWidth + 16
        radius: 7
        color: active ? theme.fillSelected : theme.fill
        border.width: active ? 1 : 0
        border.color: theme.accent
        Text {
            id: chipTxt
            anchors.centerIn: parent
            text: parent.label
            color: parent.active ? theme.textPrimary : theme.textSecondary
            font.pixelSize: 10
            font.weight: parent.active ? Font.DemiBold : Font.Normal
        }
        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: parent.clicked() }
    }

    RowLayout {
        anchors.fill: parent
        spacing: 14

        // Left borderless navigation rail (strictly fixed width so it NEVER crushes right content)
        ColumnLayout {
            Layout.fillWidth: false
            Layout.minimumWidth: 122
            Layout.preferredWidth: 122
            Layout.maximumWidth: 122
            Layout.fillHeight: true
            spacing: 3

            Repeater {
                model: [
                    { id: "general",    label: "General" },
                    { id: "appearance", label: "Appearance" },
                    { id: "bar",        label: "Island Bar" },
                    { id: "layout",     label: "Pages & Size" },
                    { id: "modules",    label: "Modules" },
                    { id: "system",     label: "Shortcuts" }
                ]
                delegate: Rectangle {
                    Layout.fillWidth: true
                    height: 27; radius: 7
                    color: root.section === modelData.id ? theme.fillSelected : (navA.containsMouse ? theme.hover : "transparent")
                    Text {
                        anchors.verticalCenter: parent.verticalCenter; anchors.left: parent.left; anchors.leftMargin: 10
                        text: modelData.label
                        color: root.section === modelData.id ? theme.textPrimary : theme.textSecondary
                        font.pixelSize: 12; font.weight: root.section === modelData.id ? Font.DemiBold : Font.Normal
                    }
                    MouseArea { id: navA; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: root.section = modelData.id }
                }
            }

            Item { Layout.fillHeight: true }

            Text {
                Layout.leftMargin: 10
                text: "Atoll 0.2.0\n" + platformBackend
                color: theme.textTertiary; font.pixelSize: 10
                wrapMode: Text.Wrap; Layout.fillWidth: true
            }
        }

        // Hairline divider
        Rectangle { Layout.fillHeight: true; Layout.topMargin: 4; Layout.bottomMargin: 4; width: 1; color: theme.hairline }

        // Right scrollable settings pane
        Flickable {
            Layout.fillWidth: true
            Layout.fillHeight: true
            contentHeight: sContent.implicitHeight + 16
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            ColumnLayout {
                id: sContent
                width: parent.width - 8
                spacing: 9

                // 1. GENERAL
                ColumnLayout {
                    visible: root.section === "general"
                    Layout.fillWidth: true; spacing: 8

                    RowLayout {
                        Layout.fillWidth: true; spacing: 6
                        Text { text: "Collapsed style"; color: theme.textSecondary; font.pixelSize: 11; Layout.preferredWidth: 108 }
                        Repeater {
                            model: ["Notch", "Capsule", "Indicator"]
                            delegate: ChoiceChip { label: modelData; active: settings.collapsedStyle === modelData; onClicked: settings.collapsedStyle = modelData }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true; spacing: 6
                        Text { text: "Position"; color: theme.textSecondary; font.pixelSize: 11; Layout.preferredWidth: 108 }
                        Repeater {
                            model: ["Top", "Bottom", "Left", "Right", "Taskbar"]
                            delegate: ChoiceChip {
                                label: modelData
                                active: !settings.customPosition && settings.edgePlacement === modelData
                                onClicked: settings.edgePlacement = modelData
                            }
                        }
                        ChoiceChip {
                            visible: settings.customPosition
                            label: "Free (" + settings.customX + "," + settings.customY + ")"
                            active: true
                            onClicked: {}
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true; spacing: 6
                        Text { text: "Expand & Clock"; color: theme.textSecondary; font.pixelSize: 11; Layout.preferredWidth: 108 }
                        Repeater {
                            model: ["Hover", "Click"]
                            delegate: ChoiceChip { label: modelData; active: settings.expandMode === modelData; onClicked: settings.expandMode = modelData }
                        }
                        Item { Layout.preferredWidth: 8 }
                        Repeater {
                            model: [{ id: "Simple", lbl: "Simple" }, { id: "SevenSegment", lbl: "7-Seg" }, { id: "Serif", lbl: "Serif" }]
                            delegate: ChoiceChip { label: modelData.lbl; active: settings.clockStyle === modelData.id; onClicked: settings.clockStyle = modelData.id }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true; spacing: 6
                        Text { text: "Performance"; color: theme.textSecondary; font.pixelSize: 11; Layout.preferredWidth: 108 }
                        Repeater {
                            model: ["Saver", "Balanced", "Smooth"]
                            delegate: ChoiceChip { label: modelData; active: settings.resourceProfile === modelData; onClicked: settings.resourceProfile = modelData }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true; spacing: 10
                        Text { text: "Hover delay (" + settings.hoverExpandDelayMs + "ms)"; color: theme.textSecondary; font.pixelSize: 11; Layout.preferredWidth: 122 }
                        Slider { Layout.fillWidth: true; from: 40; to: 500; stepSize: 20; value: settings.hoverExpandDelayMs; onMoved: settings.hoverExpandDelayMs = Math.round(value) }
                        Text { text: "Close (" + settings.autoCollapseDelayMs + "ms)"; color: theme.textSecondary; font.pixelSize: 11; Layout.preferredWidth: 92 }
                        Slider { Layout.fillWidth: true; from: 120; to: 1200; stepSize: 40; value: settings.autoCollapseDelayMs; onMoved: settings.autoCollapseDelayMs = Math.round(value) }
                    }

                    Rectangle { Layout.fillWidth: true; height: 1; color: theme.hairline }

                    GridLayout {
                        Layout.fillWidth: true; columns: 2; columnSpacing: 22; rowSpacing: 7
                        SettingToggle { label: "Launch at startup"; checked: settings.launchAtStartup; onToggled: (v) => settings.launchAtStartup = v }
                        SettingToggle { label: "Spring animations"; checked: settings.animationsEnabled; onToggled: (v) => settings.animationsEnabled = v }
                        SettingToggle { label: "Hide in fullscreen"; checked: settings.hideInFullscreen; onToggled: (v) => settings.hideInFullscreen = v }
                        SettingToggle { label: "Indicator when maximized"; checked: settings.indicatorOnMaximized; onToggled: (v) => settings.indicatorOnMaximized = v }
                        SettingToggle { label: "OLED pixel shift (1px/2m)"; checked: settings.oledPixelShift; onToggled: (v) => settings.oledPixelShift = v }
                        SettingToggle { label: "Mouse pass-through"; checked: settings.mousePassThrough; onToggled: (v) => appController.setMousePassThrough(v) }
                        SettingToggle { label: "Show date beside clock"; checked: settings.showDate; onToggled: (v) => settings.showDate = v }
                    }
                }

                // 2. APPEARANCE (Themes, Custom Accent, Radius, Rim, Opacity, Scale, Font)
                ColumnLayout {
                    visible: root.section === "appearance"
                    Layout.fillWidth: true; spacing: 9

                    GridLayout {
                        Layout.fillWidth: true
                        columns: Math.max(2, Math.floor(parent.width / 138))
                        columnSpacing: 7; rowSpacing: 7

                        Repeater {
                            model: theme.availableThemes
                            delegate: Rectangle {
                                readonly property bool sel: theme.currentThemeId === modelData.id
                                Layout.fillWidth: true; height: 42; radius: 9
                                color: modelData.surface
                                border.width: sel ? 2 : 1
                                border.color: sel ? theme.accent : theme.outline

                                RowLayout {
                                    anchors.fill: parent; anchors.margins: 8; spacing: 7
                                    Rectangle { width: 11; height: 11; radius: 5.5; color: modelData.accent }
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

                    // Custom Accent Color Swatches
                    RowLayout {
                        Layout.fillWidth: true; spacing: 6
                        Text { text: "Accent color"; color: theme.textSecondary; font.pixelSize: 11; Layout.preferredWidth: 88 }
                        ChoiceChip { label: "Theme"; active: settings.customAccent.length === 0; onClicked: settings.customAccent = "" }
                        Repeater {
                            model: ["#CBA6F7", "#89B4FA", "#74C7EC", "#94E2D5", "#A6E3A1", "#F9E2AF", "#FAB387", "#F38BA8", "#F5C2E7"]
                            delegate: Rectangle {
                                readonly property bool sel: settings.customAccent.toLowerCase() === modelData.toLowerCase()
                                width: 18; height: 18; radius: 9
                                color: modelData
                                border.width: sel ? 2 : 0; border.color: theme.textPrimary
                                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: settings.customAccent = modelData }
                            }
                        }
                        Item { Layout.fillWidth: true }
                        Rectangle {
                            height: 22; width: 88; radius: 6; color: theme.fill
                            Text { anchors.centerIn: parent; text: "Reload custom"; color: theme.textPrimary; font.pixelSize: 9 }
                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: theme.reloadCustomThemes() }
                        }
                    }

                    // Geometry & Surface sliders (2 compact rows)
                    RowLayout {
                        Layout.fillWidth: true; spacing: 8
                        Text { text: "Opacity " + Math.round(theme.backgroundOpacity * 100) + "%"; color: theme.textSecondary; font.pixelSize: 10; Layout.preferredWidth: 78 }
                        Slider { Layout.fillWidth: true; from: 0.60; to: 1.0; value: theme.backgroundOpacity; onMoved: theme.backgroundOpacity = value }
                        Text { text: "Radius " + settings.cornerRadius + "px"; color: theme.textSecondary; font.pixelSize: 10; Layout.preferredWidth: 70 }
                        Slider { Layout.fillWidth: true; from: 8; to: 28; stepSize: 1; value: settings.cornerRadius; onMoved: settings.cornerRadius = Math.round(value) }
                    }

                    RowLayout {
                        Layout.fillWidth: true; spacing: 8
                        Text { text: "Border " + settings.borderWidth.toFixed(1) + "px"; color: theme.textSecondary; font.pixelSize: 10; Layout.preferredWidth: 78 }
                        Slider { Layout.fillWidth: true; from: 0.0; to: 2.5; stepSize: 0.5; value: settings.borderWidth; onMoved: settings.borderWidth = value }
                        Text { text: "Scale " + Math.round(settings.uiScale * 100) + "%"; color: theme.textSecondary; font.pixelSize: 10; Layout.preferredWidth: 70 }
                        Slider { Layout.fillWidth: true; from: 0.85; to: 1.25; stepSize: 0.05; value: settings.uiScale; onMoved: settings.uiScale = Math.round(value * 20) / 20.0 }
                    }

                    // Font family presets + custom input
                    RowLayout {
                        Layout.fillWidth: true; spacing: 6
                        Text { text: "Font"; color: theme.textSecondary; font.pixelSize: 11; Layout.preferredWidth: 42 }
                        Repeater {
                            model: [
                                { id: "", lbl: "System" },
                                { id: "Inter", lbl: "Inter" },
                                { id: "Vazirmatn", lbl: "Vazirmatn" },
                                { id: "JetBrains Mono", lbl: "JetBrains" },
                                { id: "Cantarell", lbl: "Cantarell" }
                            ]
                            delegate: ChoiceChip { label: modelData.lbl; active: settings.fontFamily === modelData.id; onClicked: theme.fontFamily = modelData.id }
                        }
                        Rectangle {
                            Layout.fillWidth: true; height: 23; radius: 6; color: theme.inputBg; border.width: 1; border.color: fontIn.activeFocus ? theme.accent : theme.hairline
                            TextInput {
                                id: fontIn
                                anchors.fill: parent; anchors.leftMargin: 7; anchors.rightMargin: 7; verticalAlignment: TextInput.AlignVCenter
                                color: theme.textPrimary; font.pixelSize: 10; clip: true
                                text: settings.fontFamily
                                onActiveFocusChanged: if (activeFocus) appController.activateWindow()
                                onEditingFinished: theme.fontFamily = text.trim()
                                Text { anchors.verticalCenter: parent.verticalCenter; text: "Custom font..."; color: theme.textTertiary; font.pixelSize: 10; visible: fontIn.text.length === 0 }
                            }
                        }
                    }
                }

                // 3. ISLAND BAR (Collapsed Notch / Capsule Customizer)
                ColumnLayout {
                    visible: root.section === "bar"
                    Layout.fillWidth: true; spacing: 9

                    RowLayout {
                        Layout.fillWidth: true; spacing: 14
                        SettingToggle { label: "Auto-size collapsed width"; checked: settings.autoWidth; onToggled: (v) => settings.autoWidth = v }
                        SettingToggle { label: "Show clock in island"; checked: settings.showClock; onToggled: (v) => settings.showClock = v }
                    }

                    RowLayout {
                        Layout.fillWidth: true; spacing: 8
                        Text { text: "Bar height (" + settings.collapsedHeight + "px)"; color: theme.textSecondary; font.pixelSize: 11; Layout.preferredWidth: 116 }
                        Slider { Layout.fillWidth: true; from: 30; to: 48; stepSize: 2; value: settings.collapsedHeight; onMoved: settings.collapsedHeight = Math.round(value) }
                    }

                    RowLayout {
                        visible: !settings.autoWidth
                        Layout.fillWidth: true; spacing: 8
                        Text { text: "Fixed width (" + settings.collapsedWidth + "px)"; color: theme.textSecondary; font.pixelSize: 11; Layout.preferredWidth: 116 }
                        Slider { Layout.fillWidth: true; from: 180; to: 620; stepSize: 10; value: settings.collapsedWidth; onMoved: settings.collapsedWidth = Math.round(value) }
                    }

                    Rectangle { Layout.fillWidth: true; height: 1; color: theme.hairline }

                    Text { text: "Collapsed island items (toggle & reorder for Top/Bottom & Vertical Left/Right)"; color: theme.textSecondary; font.pixelSize: 11 }

                    ColumnLayout {
                        id: slotOrderCol
                        Layout.fillWidth: true; spacing: 5

                        function slotLabel(id) {
                            const map = {
                                quota:   "AI Quota Rings",
                                media:   "Media Cover & Lyrics",
                                cpu:     "CPU Usage (%)",
                                mem:     "RAM Usage (%)",
                                apps:    "Open Apps Counter",
                                devices: "Device Battery Rings",
                                files:   "File Shelf Count",
                                notices: "Agents & Notices Badge",
                                agenda:  "Next Calendar Event",
                                weather: "Weather & Temperature",
                                clock:   "Live Clock"
                            }
                            return map[id] || id
                        }

                        Repeater {
                            model: settings.collapsedSlotOrder
                            delegate: RowLayout {
                                readonly property string sid: modelData
                                readonly property bool isOn: settings.collapsedSlots.indexOf(sid) !== -1
                                Layout.fillWidth: true; spacing: 8

                                Text {
                                    text: slotOrderCol.slotLabel(sid)
                                    color: isOn ? theme.textPrimary : theme.textTertiary
                                    font.pixelSize: 11; Layout.fillWidth: true
                                }
                                Rectangle {
                                    visible: index > 0; width: 22; height: 19; radius: 5; color: theme.fill
                                    Text { anchors.centerIn: parent; text: "↑"; color: theme.textPrimary; font.pixelSize: 10 }
                                    MouseArea {
                                        anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                                        onClicked: {
                                            let o = settings.collapsedSlotOrder.slice()
                                            let t = o[index - 1]; o[index - 1] = o[index]; o[index] = t
                                            settings.collapsedSlotOrder = o
                                        }
                                    }
                                }
                                Rectangle {
                                    visible: index < settings.collapsedSlotOrder.length - 1; width: 22; height: 19; radius: 5; color: theme.fill
                                    Text { anchors.centerIn: parent; text: "↓"; color: theme.textPrimary; font.pixelSize: 10 }
                                    MouseArea {
                                        anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                                        onClicked: {
                                            let o = settings.collapsedSlotOrder.slice()
                                            let t = o[index + 1]; o[index + 1] = o[index]; o[index] = t
                                            settings.collapsedSlotOrder = o
                                        }
                                    }
                                }
                                Rectangle {
                                    width: 32; height: 18; radius: 9; color: isOn ? theme.accent : theme.track
                                    Rectangle {
                                        width: 14; height: 14; radius: 7; anchors.verticalCenter: parent.verticalCenter
                                        x: isOn ? 16 : 2; color: isOn ? theme.onAccent : theme.textPrimary
                                    }
                                    MouseArea {
                                        anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                                        onClicked: {
                                            let slots = settings.collapsedSlots.slice()
                                            const idx = slots.indexOf(sid)
                                            if (idx === -1) slots.push(sid); else slots.splice(idx, 1)
                                            settings.collapsedSlots = slots
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                // 4. PAGES & SIZE
                ColumnLayout {
                    visible: root.section === "layout"
                    Layout.fillWidth: true; spacing: 8

                    RowLayout {
                        Layout.fillWidth: true; spacing: 10
                        Text { text: "Panel width (" + settings.expandedWidth + "px)"; color: theme.textSecondary; font.pixelSize: 11; Layout.preferredWidth: 130 }
                        Slider { Layout.fillWidth: true; from: 540; to: 1040; stepSize: 10; value: settings.expandedWidth; onMoved: settings.expandedWidth = Math.round(value) }
                    }
                    RowLayout {
                        Layout.fillWidth: true; spacing: 10
                        Text { text: "Panel height (" + settings.expandedHeight + "px)"; color: theme.textSecondary; font.pixelSize: 11; Layout.preferredWidth: 130 }
                        Slider { Layout.fillWidth: true; from: 260; to: 520; stepSize: 10; value: settings.expandedHeight; onMoved: settings.expandedHeight = Math.round(value) }
                    }

                    Rectangle { Layout.fillWidth: true; height: 1; color: theme.hairline }

                    Text { text: "Enabled pages & order"; color: theme.textSecondary; font.pixelSize: 11 }
                    Repeater {
                        model: settings.pageOrder
                        delegate: RowLayout {
                            readonly property string pid: modelData
                            readonly property bool isOn: settings.enabledPages.indexOf(pid) !== -1
                            Layout.fillWidth: true; spacing: 8
                            AtollIcon { name: pid; width: 14; height: 14; color: isOn ? theme.accent : theme.textTertiary }
                            Text { text: pid.toUpperCase(); color: isOn ? theme.textPrimary : theme.textTertiary; font.pixelSize: 11; Layout.fillWidth: true }
                            Rectangle {
                                visible: index > 0; width: 22; height: 20; radius: 5; color: theme.fill
                                Text { anchors.centerIn: parent; text: "↑"; color: theme.textPrimary; font.pixelSize: 11 }
                                MouseArea {
                                    anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                                    onClicked: { let o = settings.pageOrder.slice(); let t = o[index - 1]; o[index - 1] = o[index]; o[index] = t; settings.pageOrder = o }
                                }
                            }
                            Rectangle {
                                visible: index < settings.pageOrder.length - 1; width: 22; height: 20; radius: 5; color: theme.fill
                                Text { anchors.centerIn: parent; text: "↓"; color: theme.textPrimary; font.pixelSize: 11 }
                                MouseArea {
                                    anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                                    onClicked: { let o = settings.pageOrder.slice(); let t = o[index + 1]; o[index + 1] = o[index]; o[index] = t; settings.pageOrder = o }
                                }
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

                // 5. MODULES
                ColumnLayout {
                    visible: root.section === "modules"
                    Layout.fillWidth: true; spacing: 8

                    GridLayout {
                        Layout.fillWidth: true; columns: 2; columnSpacing: 20; rowSpacing: 7
                        SettingToggle { label: "AI quota 70%/90% notices"; checked: settings.quotaAlertsEnabled; onToggled: (v) => settings.quotaAlertsEnabled = v }
                        SettingToggle { label: "Nested quota rings"; checked: settings.nestedQuotaRings; onToggled: (v) => settings.nestedQuotaRings = v }
                        SettingToggle { label: "Hardware temperatures"; checked: settings.showTemperatures; onToggled: (v) => settings.showTemperatures = v }
                        SettingToggle { label: "Record clipboard locally"; checked: settings.clipboardRecordEnabled; onToggled: (v) => settings.clipboardRecordEnabled = v }
                        SettingToggle { label: "Battery time estimates"; checked: settings.deviceTimeEstimates; onToggled: (v) => settings.deviceTimeEstimates = v }
                    }

                    Rectangle { Layout.fillWidth: true; height: 1; color: theme.hairline }

                    RowLayout {
                        Layout.fillWidth: true; spacing: 6
                        Text { text: "Monitor palette"; color: theme.textSecondary; font.pixelSize: 11; Layout.preferredWidth: 96 }
                        Repeater {
                            model: ["Theme", "Sea", "Graphite", "Warm"]
                            delegate: ChoiceChip { label: modelData; active: settings.monitorPalette === modelData; onClicked: settings.monitorPalette = modelData }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true; spacing: 6
                        Text { text: "CPU core view"; color: theme.textSecondary; font.pixelSize: 11; Layout.preferredWidth: 96 }
                        Repeater {
                            model: ["Auto", "Columns", "Matrix"]
                            delegate: ChoiceChip { label: modelData; active: settings.monitorCoreMode === modelData; onClicked: settings.monitorCoreMode = modelData }
                        }
                        Item { Layout.fillWidth: true }
                        Text { text: "Weather"; color: theme.textSecondary; font.pixelSize: 11 }
                        Repeater {
                            model: ["C", "F"]
                            delegate: ChoiceChip { label: "°" + modelData; active: settings.weatherUnit === modelData; onClicked: settings.weatherUnit = modelData }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true; spacing: 6
                        Text { text: "Clipboard keep"; color: theme.textSecondary; font.pixelSize: 11; Layout.preferredWidth: 96 }
                        Repeater {
                            model: [
                                { id: "clear_on_exit", lbl: "Session" },
                                { id: "1d", lbl: "1 day" },
                                { id: "7d", lbl: "7 days" },
                                { id: "30d", lbl: "30 days" }
                            ]
                            delegate: ChoiceChip { label: modelData.lbl; active: settings.clipboardRetention === modelData.id; onClicked: settings.clipboardRetention = modelData.id }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true; spacing: 8
                        Text { text: "Battery warn (" + settings.deviceWarnThreshold + "%)"; color: theme.textSecondary; font.pixelSize: 10; Layout.preferredWidth: 108 }
                        Slider { Layout.fillWidth: true; from: 10; to: 45; stepSize: 5; value: settings.deviceWarnThreshold; onMoved: settings.deviceWarnThreshold = Math.round(value) }
                        Text { text: "Crit (" + settings.deviceCritThreshold + "%)"; color: theme.textSecondary; font.pixelSize: 10; Layout.preferredWidth: 66 }
                        Slider { Layout.fillWidth: true; from: 5; to: 25; stepSize: 5; value: settings.deviceCritThreshold; onMoved: settings.deviceCritThreshold = Math.round(value) }
                    }
                }

                // 6. SHORTCUTS & SYSTEM
                ColumnLayout {
                    visible: root.section === "system"
                    Layout.fillWidth: true; spacing: 8
                    Text { text: "Toggle Panel: " + settings.hotkeyToggle + "   ·   Pass-Through: " + settings.hotkeyPassThrough; color: theme.textPrimary; font.pixelSize: 12 }
                    Text { text: "Keyboard navigation: Esc to collapse, Tab / Shift+Tab or Alt+Left/Right to switch pages."; color: theme.textSecondary; font.pixelSize: 11; wrapMode: Text.Wrap; Layout.fillWidth: true }
                    Text { text: "Secret Vault: " + vault.backendName; color: theme.textSecondary; font.pixelSize: 11 }
                    Text { text: "Config path: " + settings.configDir; color: theme.textTertiary; font.pixelSize: 10; elide: Text.ElideMiddle; Layout.fillWidth: true }
                    Rectangle {
                        height: 28; width: 136; radius: 8; color: theme.fill; border.width: 1; border.color: theme.danger
                        Text { anchors.centerIn: parent; text: "Reset all settings"; color: theme.danger; font.pixelSize: 11 }
                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: settings.resetToDefaults() }
                    }
                }
            }
        }
    }
}
