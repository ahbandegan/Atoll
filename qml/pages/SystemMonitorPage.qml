import QtQuick
import QtQuick.Layouts
import "../components"

Item {
    id: root

    LayoutMirroring.enabled: false
    LayoutMirroring.childrenInherit: false

    readonly property bool narrow: width < 600

    readonly property color cpuColor: settings.monitorPalette === "Sea" ? "#5CE1E6"
        : (settings.monitorPalette === "Graphite" ? "#BAC2DE"
        : (settings.monitorPalette === "Warm" ? "#FAB387" : theme.working))
    readonly property color gpuColor: settings.monitorPalette === "Sea" ? "#89B4FA"
        : (settings.monitorPalette === "Graphite" ? "#A6ADC8"
        : (settings.monitorPalette === "Warm" ? "#F9E2AF" : theme.liked))
    readonly property color memColor: settings.monitorPalette === "Sea" ? "#94E2D5"
        : (settings.monitorPalette === "Graphite" ? "#9399B2"
        : (settings.monitorPalette === "Warm" ? "#A6E3A1" : theme.reminder))

    Flickable {
        id: monFlick
        anchors.fill: parent
        clip: true
        interactive: root.narrow
        boundsBehavior: Flickable.StopAtBounds
        contentWidth: width
        contentHeight: root.narrow ? Math.max(height, 490) : height

        GridLayout {
            width: monFlick.width
            height: monFlick.contentHeight
            columns: root.narrow ? 1 : 2
            columnSpacing: 10
            rowSpacing: 10

        // =====================================================================
        // LEFT STUDIO CARD: Live Hardware Telemetry (CPU, GPU, Cores, RAM, Net, Disk)
        // =====================================================================
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredWidth: root.narrow ? root.width : root.width * 0.56
            radius: 14
            color: theme.fill
            border.width: 1
            border.color: theme.hairline

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 12
                spacing: 9

                // Row 1: CPU Ring + Big % + Temp + Sparkline | GPU Ring + %
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 9

                    ConcentricRing {
                        width: 26; height: 26
                        outerProgress: monitorModule.cpuPercent / 100.0
                        outerColor: monitorModule.cpuPercent >= 90 ? theme.criticalColor : root.cpuColor
                        centerLabel: "C"
                        strokeWidth: 2.5
                    }

                    Row {
                        spacing: 2
                        Text {
                            text: i18n.digits(String(Math.round(monitorModule.cpuPercent)))
                            color: theme.textPrimary
                            font.pixelSize: 21
                            font.weight: Font.DemiBold
                            font.family: theme.persianFontFamily
                        }
                        Text {
                            text: "%"
                            color: theme.textSecondary
                            font.pixelSize: 11
                            anchors.bottom: parent.bottom
                            anchors.bottomMargin: 3
                        }
                    }

                    Rectangle {
                        visible: settings.showTemperatures && monitorModule.cpuTempC > 0
                        Layout.preferredHeight: 19
                        Layout.preferredWidth: cpuTmpLbl.implicitWidth + 10
                        radius: 6
                        color: monitorModule.cpuTempC >= 85
                               ? Qt.rgba(theme.criticalColor.r, theme.criticalColor.g, theme.criticalColor.b, 0.18)
                               : Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.55)
                        Text {
                            id: cpuTmpLbl
                            anchors.centerIn: parent
                            text: i18n.digits(Math.round(monitorModule.cpuTempC) + "°C")
                            color: monitorModule.cpuTempC >= 85 ? theme.criticalColor : theme.textSecondary
                            font.pixelSize: 11
                            font.weight: Font.Medium
                            font.family: theme.persianFontFamily
                        }
                    }

                    Sparkline {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 22
                        values: monitorModule.cpuHistory
                        maxValue: 100
                        lineColor: root.cpuColor
                    }

                    // GPU indicator pill (click to cycle active GPU)
                    Rectangle {
                        visible: monitorModule.gpus.length > 0
                        Layout.preferredHeight: 26
                        Layout.preferredWidth: gpuRow.implicitWidth + 12
                        radius: 8
                        color: gpuMa.containsMouse ? theme.hover : Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.45)
                        border.width: 1; border.color: theme.hairline

                        Row {
                            id: gpuRow
                            anchors.centerIn: parent
                            spacing: 5
                            ConcentricRing {
                                width: 19; height: 19
                                outerProgress: (monitorModule.selectedGpu.usage !== undefined && monitorModule.selectedGpu.usage >= 0)
                                               ? monitorModule.selectedGpu.usage / 100.0 : 0
                                outerColor: root.gpuColor
                                centerLabel: "G"
                                strokeWidth: 2.1
                                anchors.verticalCenter: parent.verticalCenter
                            }
                            Text {
                                text: (monitorModule.selectedGpu.usage !== undefined && monitorModule.selectedGpu.usage >= 0)
                                      ? i18n.digits(Math.round(monitorModule.selectedGpu.usage) + "%") : "—"
                                color: theme.textPrimary
                                font.pixelSize: 12
                                font.weight: Font.DemiBold
                                font.family: theme.persianFontFamily
                                anchors.verticalCenter: parent.verticalCenter
                            }
                            Text {
                                visible: settings.showTemperatures && monitorModule.selectedGpu.tempC !== undefined && monitorModule.selectedGpu.tempC > 0
                                text: i18n.digits(Math.round(monitorModule.selectedGpu.tempC) + "°")
                                color: theme.textTertiary
                                font.pixelSize: 11
                                font.family: theme.persianFontFamily
                                anchors.verticalCenter: parent.verticalCenter
                            }
                        }
                        MouseArea { id: gpuMa; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: monitorModule.cycleGpu() }
                    }
                }

                // Row 2: Tall Per-Core Capsule Bars + VRAM Block
                RowLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.minimumHeight: 48
                    Layout.maximumHeight: 82
                    spacing: 10

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        radius: 10
                        color: Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.42)
                        border.width: 1; border.color: theme.hairline

                        readonly property bool useMatrix: settings.monitorCoreMode === "Matrix"
                            || (settings.monitorCoreMode === "Auto" && monitorModule.cpuPerCore.length >= 37)

                        Row {
                            anchors.fill: parent
                            anchors.margins: 7
                            spacing: 3
                            visible: !parent.useMatrix
                            Repeater {
                                model: monitorModule.cpuPerCore
                                delegate: Item {
                                    width: Math.max(4, (parent.width - Math.max(0, monitorModule.cpuPerCore.length - 1) * 3) / Math.max(1, monitorModule.cpuPerCore.length))
                                    height: parent.height
                                    Rectangle {
                                        anchors.fill: parent
                                        radius: Math.min(4, width / 2)
                                        color: theme.track
                                    }
                                    Rectangle {
                                        anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
                                        height: Math.max(4, parent.height * Math.min(1, modelData / 100.0))
                                        radius: Math.min(4, width / 2)
                                        color: modelData >= 90 ? theme.criticalColor
                                               : (modelData >= 70 ? theme.warningColor : root.cpuColor)
                                    }
                                }
                            }
                        }

                        Grid {
                            anchors.centerIn: parent
                            visible: parent.useMatrix
                            columns: Math.max(6, Math.ceil(Math.sqrt(monitorModule.cpuPerCore.length * 2.4)))
                            spacing: 2.5
                            Repeater {
                                model: monitorModule.cpuPerCore
                                delegate: Rectangle {
                                    width: 7; height: 7; radius: 2
                                    color: modelData >= 90 ? theme.criticalColor : root.cpuColor
                                    opacity: 0.16 + 0.84 * Math.min(1, modelData / 100.0)
                                }
                            }
                        }
                    }

                    // VRAM Card
                    Rectangle {
                        visible: monitorModule.selectedGpu.memTotalMB !== undefined && monitorModule.selectedGpu.memTotalMB > 0
                        Layout.preferredWidth: 84
                        Layout.fillHeight: true
                        radius: 10
                        color: Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.48)
                        border.width: 1; border.color: theme.hairline

                        ColumnLayout {
                            anchors.fill: parent; anchors.margins: 7; spacing: 4
                            Text {
                                Layout.alignment: Qt.AlignHCenter
                                text: (monitorModule.selectedGpu.memTotalMB > 0)
                                      ? ("VRAM " + i18n.digits(Math.round(monitorModule.selectedGpu.memUsedMB / monitorModule.selectedGpu.memTotalMB * 100) + "%"))
                                      : "VRAM"
                                color: theme.textSecondary
                                font.pixelSize: 10
                                font.weight: Font.Medium
                            }
                            Item { Layout.fillHeight: true }
                            Rectangle {
                                Layout.fillWidth: true; height: 12; radius: 4; color: theme.track
                                Rectangle {
                                    height: parent.height; radius: 4
                                    width: monitorModule.selectedGpu.memTotalMB > 0
                                           ? parent.width * Math.min(1, monitorModule.selectedGpu.memUsedMB / monitorModule.selectedGpu.memTotalMB) : 0
                                    color: root.gpuColor
                                }
                            }
                        }
                    }
                }

                // Row 3: Memory Ring + Used/Total + Progress Bar
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    ConcentricRing {
                        width: 20; height: 20
                        outerProgress: monitorModule.memPercent / 100.0
                        outerColor: root.memColor
                        centerLabel: "M"
                        strokeWidth: 2.1
                    }
                    Text {
                        text: i18n.digits(monitorModule.memUsedGB.toFixed(1))
                        color: theme.textPrimary
                        font.pixelSize: 13
                        font.weight: Font.DemiBold
                        font.family: theme.persianFontFamily
                    }
                    Text {
                        text: "/ " + i18n.digits(monitorModule.memTotalGB.toFixed(0)) + " GB"
                        color: theme.textTertiary
                        font.pixelSize: 11
                        font.family: theme.persianFontFamily
                    }
                    Rectangle {
                        Layout.fillWidth: true
                        height: 5.5; radius: 2.75
                        color: theme.track
                        Rectangle {
                            height: parent.height; radius: 2.75
                            width: parent.width * Math.min(1, monitorModule.memPercent / 100.0)
                            color: monitorModule.memPercent >= 90 ? theme.criticalColor : root.memColor
                        }
                    }
                    Text {
                        text: i18n.digits(Math.round(monitorModule.memPercent) + "%")
                        color: theme.textSecondary
                        font.pixelSize: 11
                        font.weight: Font.Medium
                        font.family: theme.persianFontFamily
                    }
                }

                // Row 4: Network Download & Upload + Live Sparklines
                Rectangle {
                    Layout.fillWidth: true
                    height: 28; radius: 8
                    color: Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.40)
                    border.width: 1; border.color: theme.hairline

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 8; anchors.rightMargin: 8
                        spacing: 7
                        AtollIcon { name: "download"; width: 12; height: 12; color: root.cpuColor }
                        Text { text: i18n.digits(monitorModule.netDownText); color: theme.textPrimary; font.pixelSize: 11; font.weight: Font.Medium; Layout.preferredWidth: 64 }
                        Sparkline { Layout.fillWidth: true; Layout.preferredHeight: 15; values: monitorModule.netDownHistory; maxValue: 0; lineColor: root.cpuColor }

                        Rectangle { width: 1; height: 14; color: theme.hairline }

                        AtollIcon { name: "upload"; width: 12; height: 12; color: root.memColor }
                        Text { text: i18n.digits(monitorModule.netUpText); color: theme.textPrimary; font.pixelSize: 11; font.weight: Font.Medium; Layout.preferredWidth: 64 }
                        Sparkline { Layout.fillWidth: true; Layout.preferredHeight: 15; values: monitorModule.netUpHistory; maxValue: 0; lineColor: root.memColor }
                    }
                }

                // Row 5: Primary Drive + Power/Battery Summary
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 7

                    Rectangle {
                        visible: monitorModule.drives.length > 0
                        height: 20
                        width: drvLbl.implicitWidth + 12
                        radius: 6
                        color: Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.55)
                        border.width: 1; border.color: theme.hairline
                        Text {
                            id: drvLbl
                            anchors.centerIn: parent
                            text: monitorModule.drives.length > 0 ? monitorModule.drives[0].mountPoint : "/"
                            color: theme.textSecondary
                            font.pixelSize: 10
                            font.weight: Font.DemiBold
                        }
                    }

                    Text {
                        visible: monitorModule.drives.length > 0
                        text: monitorModule.drives.length > 0
                              ? i18n.digits("R " + monitorModule.drives[0].readMBps.toFixed(1) + " · W " + monitorModule.drives[0].writeMBps.toFixed(1) + " MB/s")
                              : ""
                        color: theme.textTertiary
                        font.pixelSize: 10
                    }

                    Rectangle {
                        visible: monitorModule.drives.length > 0
                        Layout.fillWidth: true
                        height: 5; radius: 2.5
                        color: theme.track
                        Rectangle {
                            height: parent.height; radius: 2.5
                            width: monitorModule.drives.length > 0 ? parent.width * Math.min(1, monitorModule.drives[0].usedPercent / 100.0) : 0
                            color: root.memColor
                        }
                    }

                    Text {
                        visible: monitorModule.drives.length > 0
                        text: monitorModule.drives.length > 0 ? i18n.digits(Math.round(monitorModule.drives[0].usedPercent) + "%") : ""
                        color: theme.textSecondary
                        font.pixelSize: 10
                        font.family: theme.persianFontFamily
                    }

                    Text {
                        visible: monitorModule.systemPowerWatts > 0
                        text: i18n.digits(monitorModule.systemPowerWatts.toFixed(0) + "W")
                        color: theme.caution
                        font.pixelSize: 10
                        font.weight: Font.DemiBold
                    }

                    Row {
                        visible: monitorModule.hasBattery
                        spacing: 3
                        AtollIcon { visible: monitorModule.batteryCharging; name: "bolt"; width: 10; height: 10; color: theme.success; anchors.verticalCenter: parent.verticalCenter }
                        Text {
                            text: i18n.digits(monitorModule.batteryPercent + "%")
                            color: (!monitorModule.batteryPluggedIn && monitorModule.batteryPercent <= 15) ? theme.criticalColor : theme.success
                            font.pixelSize: 10
                            font.weight: Font.DemiBold
                            font.family: theme.persianFontFamily
                            anchors.verticalCenter: parent.verticalCenter
                        }
                    }
                }
            }
        }

        // =====================================================================
        // RIGHT STUDIO CARD: Open Apps Switcher & Busiest Tasks Manager
        // =====================================================================
        Rectangle {
            id: rightCol
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredWidth: root.narrow ? root.width : root.width * 0.44
            radius: 14
            color: theme.fill
            border.width: 1
            border.color: theme.hairline

            property string rightTab: "apps" // apps | cpu | mem
            property int armedKillPid: -1
            property string armedKillName: ""

            Timer {
                id: disarmKillTimer
                interval: 3500
                onTriggered: { rightCol.armedKillPid = -1; rightCol.armedKillName = "" }
            }

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 12
                spacing: 7

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6

                    Text {
                        text: rightCol.rightTab === "apps"
                              ? (i18n.s.openApps + " (" + i18n.digits(String(monitorModule.openWindowCount)) + ")")
                              : i18n.s.tasks
                        color: theme.textPrimary
                        font.pixelSize: 13
                        font.weight: Font.DemiBold
                        font.family: theme.persianFontFamily
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }

                    Rectangle {
                        Layout.preferredHeight: 25
                        Layout.preferredWidth: monTabRow.implicitWidth + 6
                        radius: 8
                        color: theme.switchFill
                        border.width: 1; border.color: theme.hairline

                        Row {
                            id: monTabRow
                            anchors.centerIn: parent
                            spacing: 2
                            Repeater {
                                model: [
                                    { id: "apps", label: i18n.s.appsTab },
                                    { id: "cpu",  label: i18n.s.cpuTab },
                                    { id: "mem",  label: i18n.s.memTab }
                                ]
                                delegate: Rectangle {
                                    height: 21
                                    width: Math.max(44, mtLbl.implicitWidth + 12)
                                    radius: 6
                                    color: rightCol.rightTab === modelData.id ? theme.fillSelected : "transparent"
                                    Text {
                                        id: mtLbl
                                        anchors.centerIn: parent
                                        text: modelData.label
                                        color: rightCol.rightTab === modelData.id ? theme.textPrimary : theme.textTertiary
                                        font.pixelSize: 10
                                        font.weight: rightCol.rightTab === modelData.id ? Font.DemiBold : Font.Normal
                                        font.family: theme.persianFontFamily
                                    }
                                    MouseArea {
                                        anchors.fill: parent
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: {
                                            rightCol.rightTab = modelData.id
                                            if (modelData.id === "cpu" || modelData.id === "mem")
                                                monitorModule.processSortBy = modelData.id
                                            rightCol.armedKillPid = -1
                                            rightCol.armedKillName = ""
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                // Filter tasks OR press Enter to quick-launch a command
                Rectangle {
                    Layout.fillWidth: true
                    height: 27; radius: 8
                    color: theme.inputBg
                    border.width: 1
                    border.color: taskInput.activeFocus ? theme.accent : theme.hairline

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 8; anchors.rightMargin: 6
                        spacing: 6
                        AtollIcon { name: "search"; width: 12; height: 12; color: theme.textTertiary }
                        TextInput {
                            id: taskInput
                            Layout.fillWidth: true
                            color: theme.textPrimary
                            font.pixelSize: 11
                            font.family: theme.persianFontFamily
                            clip: true
                            selectByMouse: true
                            onActiveFocusChanged: {
                                appController.textInputActive = activeFocus
                                if (activeFocus) appController.activateWindow()
                            }
                            Component.onDestruction: if (activeFocus) appController.textInputActive = false
                            onTextChanged: monitorModule.processFilter = text
                            Keys.onReturnPressed: {
                                if (text.trim().length > 0) {
                                    monitorModule.launchCommand(text.trim())
                                    text = ""
                                }
                            }
                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                text: i18n.s.filterTasksPh
                                color: theme.textTertiary
                                font.pixelSize: 10
                                font.family: theme.persianFontFamily
                                visible: taskInput.text.length === 0
                            }
                        }
                        Rectangle {
                            visible: taskInput.text.length > 0
                            height: 19
                            width: runLbl.implicitWidth + 12
                            radius: 5
                            color: theme.accent
                            Text {
                                id: runLbl
                                anchors.centerIn: parent
                                text: i18n.s.run
                                color: theme.onAccent
                                font.pixelSize: 10
                                font.weight: Font.DemiBold
                                font.family: theme.persianFontFamily
                            }
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: { monitorModule.launchCommand(taskInput.text.trim()); taskInput.text = "" }
                            }
                        }
                    }
                }

                // TAB 1: OPEN DESKTOP WINDOWS
                ListView {
                    visible: rightCol.rightTab === "apps"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: 3
                    model: monitorModule.openWindows

                    Text {
                        anchors.centerIn: parent
                        visible: parent.count === 0
                        text: i18n.s.noWindows
                        color: theme.textTertiary
                        font.pixelSize: 11
                        font.family: theme.persianFontFamily
                    }

                    delegate: Rectangle {
                        readonly property bool isArmed: rightCol.armedKillPid > 0 && rightCol.armedKillPid === modelData.pid
                        width: ListView.view.width
                        height: 29
                        radius: 8
                        color: winRowHover.hovered ? theme.hover : (modelData.active ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.12) : "transparent")
                        border.width: modelData.active ? 1 : 0
                        border.color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.35)

                        HoverHandler { id: winRowHover }

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 7; anchors.rightMargin: 5
                            spacing: 6

                            Item {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                RowLayout {
                                    anchors.fill: parent; spacing: 6
                                    Rectangle {
                                        width: 6; height: 6; radius: 3
                                        color: modelData.active ? theme.accent : (modelData.minimized ? theme.textTertiary : theme.success)
                                        opacity: modelData.minimized ? 0.45 : 0.9
                                    }
                                    Text {
                                        text: modelData.title
                                        color: modelData.minimized ? theme.textSecondary : theme.textPrimary
                                        font.pixelSize: 11
                                        font.weight: modelData.active ? Font.DemiBold : Font.Normal
                                        font.family: theme.persianFontFamily
                                        elide: Text.ElideRight
                                        Layout.fillWidth: true
                                    }
                                    Text {
                                        visible: !isArmed && !winRowHover.hovered
                                        text: modelData.appName
                                        color: theme.textTertiary
                                        font.pixelSize: 10
                                        elide: Text.ElideRight
                                        Layout.maximumWidth: 74
                                    }
                                }
                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: monitorModule.focusWindow(modelData.windowId)
                                }
                            }

                            // Inline Kill Confirmation (End / Force)
                            Row {
                                visible: isArmed
                                spacing: 4
                                Rectangle {
                                    height: 20; width: endTxt1.implicitWidth + 10; radius: 5
                                    color: Qt.rgba(theme.warningColor.r, theme.warningColor.g, theme.warningColor.b, 0.22)
                                    Text { id: endTxt1; anchors.centerIn: parent; text: i18n.s.end; color: theme.warningColor; font.pixelSize: 9; font.weight: Font.DemiBold; font.family: theme.persianFontFamily }
                                    MouseArea {
                                        anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                                        onClicked: { monitorModule.killProcess(modelData.pid, false); rightCol.armedKillPid = -1 }
                                    }
                                }
                                Rectangle {
                                    height: 20; width: frcTxt1.implicitWidth + 10; radius: 5
                                    color: Qt.rgba(theme.danger.r, theme.danger.g, theme.danger.b, 0.26)
                                    Text { id: frcTxt1; anchors.centerIn: parent; text: i18n.s.force; color: theme.danger; font.pixelSize: 9; font.weight: Font.DemiBold; font.family: theme.persianFontFamily }
                                    MouseArea {
                                        anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                                        onClicked: { monitorModule.killProcess(modelData.pid, true); rightCol.armedKillPid = -1 }
                                    }
                                }
                            }

                            // Normal Hover Actions: Bring Window to Front (focus-win), Close Window, Kill Process
                            Row {
                                visible: !isArmed && winRowHover.hovered
                                spacing: 3
                                Rectangle {
                                    width: 21; height: 21; radius: 6; color: focA.containsMouse ? theme.fillSelected : "transparent"
                                    AtollIcon { anchors.centerIn: parent; name: "focus-win"; width: 11.5; height: 11.5; color: theme.accent }
                                    MouseArea { id: focA; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: monitorModule.focusWindow(modelData.windowId) }
                                }
                                Rectangle {
                                    width: 21; height: 21; radius: 6; color: clsA.containsMouse ? theme.fillSelected : "transparent"
                                    AtollIcon { anchors.centerIn: parent; name: "close"; width: 11; height: 11; color: theme.textSecondary }
                                    MouseArea { id: clsA; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: monitorModule.closeWindow(modelData.windowId) }
                                }
                                Rectangle {
                                    visible: modelData.pid > 1
                                    width: 21; height: 21; radius: 6; color: kilA.containsMouse ? Qt.rgba(theme.danger.r, theme.danger.g, theme.danger.b, 0.22) : "transparent"
                                    AtollIcon { anchors.centerIn: parent; name: "kill"; width: 11; height: 11; color: theme.danger }
                                    MouseArea {
                                        id: kilA; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                                        onClicked: { rightCol.armedKillPid = modelData.pid; rightCol.armedKillName = ""; disarmKillTimer.restart() }
                                    }
                                }
                            }
                        }
                    }
                }

                // TAB 2 & 3: BUSIEST PROCESSES (CPU / Memory)
                ListView {
                    visible: rightCol.rightTab !== "apps"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: 3
                    model: monitorModule.processes

                    delegate: Rectangle {
                        readonly property bool isArmed: rightCol.armedKillName === modelData.name && modelData.name.length > 0
                        width: ListView.view.width
                        height: 27
                        radius: 7
                        color: pRowHover.hovered ? theme.hover : "transparent"

                        HoverHandler { id: pRowHover }

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 7; anchors.rightMargin: 5
                            spacing: 6

                            Rectangle {
                                width: 6; height: 6; radius: 3
                                color: modelData.cpuPercent >= 40 ? theme.warningColor : root.cpuColor
                                opacity: 0.85
                            }
                            Text {
                                text: modelData.name
                                color: theme.textPrimary
                                font.pixelSize: 11
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }

                            Row {
                                visible: !isArmed
                                spacing: 6
                                Text {
                                    text: i18n.digits(modelData.cpuPercent.toFixed(1) + "%")
                                    color: monitorModule.processSortBy === "cpu" ? theme.textPrimary : theme.textSecondary
                                    font.pixelSize: 10
                                    font.weight: monitorModule.processSortBy === "cpu" ? Font.DemiBold : Font.Normal
                                    width: 40; horizontalAlignment: Text.AlignRight
                                    anchors.verticalCenter: parent.verticalCenter
                                }
                                Text {
                                    text: i18n.digits(modelData.memoryMB >= 1024 ? ((modelData.memoryMB / 1024).toFixed(1) + "G") : (Math.round(modelData.memoryMB) + "M"))
                                    color: monitorModule.processSortBy === "mem" ? theme.textPrimary : theme.textTertiary
                                    font.pixelSize: 10
                                    width: 38; horizontalAlignment: Text.AlignRight
                                    anchors.verticalCenter: parent.verticalCenter
                                }
                            }

                            Row {
                                visible: !isArmed && pRowHover.hovered
                                spacing: 3
                                Rectangle {
                                    visible: modelData.hasWindow === true
                                    width: 20; height: 20; radius: 5; color: pfA.containsMouse ? theme.fillSelected : "transparent"
                                    AtollIcon { anchors.centerIn: parent; name: "focus-win"; width: 10.5; height: 10.5; color: theme.accent }
                                    MouseArea { id: pfA; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: monitorModule.focusWindow(modelData.windowId) }
                                }
                                Rectangle {
                                    width: 20; height: 20; radius: 5; color: pkA.containsMouse ? Qt.rgba(theme.danger.r, theme.danger.g, theme.danger.b, 0.22) : "transparent"
                                    AtollIcon { anchors.centerIn: parent; name: "kill"; width: 10.5; height: 10.5; color: theme.danger }
                                    MouseArea {
                                        id: pkA; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                                        onClicked: { rightCol.armedKillName = modelData.name; rightCol.armedKillPid = -1; disarmKillTimer.restart() }
                                    }
                                }
                            }

                            Row {
                                visible: isArmed
                                spacing: 4
                                Rectangle {
                                    height: 19; width: endTxt2.implicitWidth + 10; radius: 5
                                    color: Qt.rgba(theme.warningColor.r, theme.warningColor.g, theme.warningColor.b, 0.22)
                                    Text { id: endTxt2; anchors.centerIn: parent; text: i18n.s.end; color: theme.warningColor; font.pixelSize: 9; font.weight: Font.DemiBold; font.family: theme.persianFontFamily }
                                    MouseArea {
                                        anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                                        onClicked: { monitorModule.killProcessByName(modelData.name, false); rightCol.armedKillName = "" }
                                    }
                                }
                                Rectangle {
                                    height: 19; width: frcTxt2.implicitWidth + 10; radius: 5
                                    color: Qt.rgba(theme.danger.r, theme.danger.g, theme.danger.b, 0.26)
                                    Text { id: frcTxt2; anchors.centerIn: parent; text: i18n.s.force; color: theme.danger; font.pixelSize: 9; font.weight: Font.DemiBold; font.family: theme.persianFontFamily }
                                    MouseArea {
                                        anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                                        onClicked: { monitorModule.killProcessByName(modelData.name, true); rightCol.armedKillName = "" }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
        }
    }
}
