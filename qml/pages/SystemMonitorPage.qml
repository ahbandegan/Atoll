import QtQuick
import QtQuick.Layouts
import "../components"

Item {
    id: root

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

    // Responsive GridLayout: 2 columns wide, 1 column narrow
    GridLayout {
        anchors.fill: parent
        columns: root.narrow ? 1 : 2
        columnSpacing: 20
        rowSpacing: 12

        // LEFT: Borderless Live Telemetry (adapted from BrimDeck monitor.png / ftop)
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredWidth: root.narrow ? parent.width : parent.width * 0.57
            spacing: 9

            // Row 1: CPU Ring + Big % + Live Sparkline | GPU Ring + %
            RowLayout {
                Layout.fillWidth: true
                spacing: 10

                ConcentricRing {
                    width: 24; height: 24
                    outerProgress: monitorModule.cpuPercent / 100.0
                    outerColor: monitorModule.cpuPercent >= 90 ? theme.criticalColor : root.cpuColor
                    centerLabel: "C"
                    strokeWidth: 2.4
                }
                Row {
                    spacing: 2
                    Text {
                        text: Math.round(monitorModule.cpuPercent)
                        color: theme.textPrimary; font.pixelSize: 20; font.weight: Font.Medium
                    }
                    Text {
                        text: "%"
                        color: theme.textSecondary; font.pixelSize: 11
                        anchors.bottom: parent.bottom; anchors.bottomMargin: 3
                    }
                }
                Text {
                    visible: settings.showTemperatures && monitorModule.cpuTempC > 0
                    text: Math.round(monitorModule.cpuTempC) + "°C"
                    color: monitorModule.cpuTempC >= 85 ? theme.criticalColor : theme.textSecondary
                    font.pixelSize: 12
                }

                Sparkline {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 20
                    values: monitorModule.cpuHistory
                    maxValue: 100
                    lineColor: root.cpuColor
                }

                // GPU compact indicator (click to cycle GPU)
                Item {
                    visible: monitorModule.gpus.length > 0
                    implicitWidth: gpuRow.implicitWidth
                    implicitHeight: gpuRow.implicitHeight
                    Row {
                        id: gpuRow
                        spacing: 6
                        ConcentricRing {
                            width: 22; height: 22
                            outerProgress: (monitorModule.selectedGpu.usage !== undefined && monitorModule.selectedGpu.usage >= 0)
                                           ? monitorModule.selectedGpu.usage / 100.0 : 0
                            outerColor: root.gpuColor
                            centerLabel: "G"
                            strokeWidth: 2.2
                            anchors.verticalCenter: parent.verticalCenter
                        }
                        Text {
                            text: (monitorModule.selectedGpu.usage !== undefined && monitorModule.selectedGpu.usage >= 0)
                                  ? (Math.round(monitorModule.selectedGpu.usage) + "%") : "—"
                            color: theme.textPrimary; font.pixelSize: 14; font.weight: Font.Medium
                            anchors.verticalCenter: parent.verticalCenter
                        }
                        Text {
                            visible: settings.showTemperatures && monitorModule.selectedGpu.tempC !== undefined && monitorModule.selectedGpu.tempC > 0
                            text: Math.round(monitorModule.selectedGpu.tempC) + "°C"
                            color: theme.textSecondary; font.pixelSize: 11
                            anchors.verticalCenter: parent.verticalCenter
                        }
                    }
                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: monitorModule.cycleGpu() }
                }
            }

            // Row 2: Tall Rounded Per-Core Capsule Bars + VRAM Block
            RowLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumHeight: 46
                Layout.maximumHeight: 74
                spacing: 10

                Item {
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    readonly property bool useMatrix: settings.monitorCoreMode === "Matrix"
                        || (settings.monitorCoreMode === "Auto" && monitorModule.cpuPerCore.length >= 37)

                    Row {
                        anchors.fill: parent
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
                                    color: theme.fill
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

                // VRAM pill (only when GPU reports VRAM)
                Rectangle {
                    visible: monitorModule.selectedGpu.memTotalMB !== undefined && monitorModule.selectedGpu.memTotalMB > 0
                    Layout.preferredWidth: 84
                    Layout.fillHeight: true
                    radius: 8
                    color: theme.fill

                    ColumnLayout {
                        anchors.fill: parent; anchors.margins: 6; spacing: 4
                        Text {
                            Layout.alignment: Qt.AlignHCenter
                            text: (monitorModule.selectedGpu.memTotalMB > 0)
                                  ? ("VRAM " + Math.round(monitorModule.selectedGpu.memUsedMB / monitorModule.selectedGpu.memTotalMB * 100) + "%")
                                  : "VRAM"
                            color: theme.textSecondary; font.pixelSize: 10
                        }
                        Item { Layout.fillHeight: true }
                        Rectangle {
                            Layout.fillWidth: true; height: 14; radius: 5; color: theme.track
                            Rectangle {
                                height: parent.height; radius: 5
                                width: monitorModule.selectedGpu.memTotalMB > 0
                                       ? parent.width * Math.min(1, monitorModule.selectedGpu.memUsedMB / monitorModule.selectedGpu.memTotalMB) : 0
                                color: root.gpuColor
                            }
                        }
                    }
                }
            }

            // Row 3: Memory Ring + Used/Total + Sleek Segmented Bar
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
                    text: monitorModule.memUsedGB.toFixed(1)
                    color: theme.textPrimary; font.pixelSize: 13; font.weight: Font.Medium
                }
                Text {
                    text: "/ " + monitorModule.memTotalGB.toFixed(0) + " GB"
                    color: theme.textTertiary; font.pixelSize: 11
                }
                Rectangle {
                    Layout.fillWidth: true; height: 5; radius: 2.5; color: theme.track
                    Rectangle {
                        height: parent.height; radius: 2.5
                        width: parent.width * Math.min(1, monitorModule.memPercent / 100.0)
                        color: monitorModule.memPercent >= 90 ? theme.criticalColor : root.memColor
                    }
                }
                Text {
                    text: Math.round(monitorModule.memPercent) + "%"
                    color: theme.textSecondary; font.pixelSize: 11
                }
            }

            // Row 4: Network Download & Upload + Live Sparklines
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Text { text: "↓"; color: root.cpuColor; font.pixelSize: 12; font.bold: true }
                Text { text: monitorModule.netDownText; color: theme.textPrimary; font.pixelSize: 12; Layout.preferredWidth: 66 }
                Sparkline { Layout.fillWidth: true; Layout.preferredHeight: 16; values: monitorModule.netDownHistory; maxValue: 0; lineColor: root.cpuColor }

                Text { text: "↑"; color: root.memColor; font.pixelSize: 12; font.bold: true }
                Text { text: monitorModule.netUpText; color: theme.textPrimary; font.pixelSize: 12; Layout.preferredWidth: 66 }
                Sparkline { Layout.fillWidth: true; Layout.preferredHeight: 16; values: monitorModule.netUpHistory; maxValue: 0; lineColor: root.memColor }
            }

            // Row 5: Primary Drive + Power/Battery Summary
            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Rectangle {
                    visible: monitorModule.drives.length > 0
                    height: 20; width: drvLbl.implicitWidth + 12; radius: 5
                    color: "transparent"; border.width: 1; border.color: theme.outline
                    Text { id: drvLbl; anchors.centerIn: parent; text: monitorModule.drives.length > 0 ? monitorModule.drives[0].mountPoint : "/"; color: theme.textSecondary; font.pixelSize: 10; font.weight: Font.DemiBold }
                }
                Text {
                    visible: monitorModule.drives.length > 0
                    text: monitorModule.drives.length > 0 ? ("R " + monitorModule.drives[0].readMBps.toFixed(1) + " · W " + monitorModule.drives[0].writeMBps.toFixed(1) + " MB/s") : ""
                    color: theme.textTertiary; font.pixelSize: 10
                }
                Rectangle {
                    visible: monitorModule.drives.length > 0
                    Layout.fillWidth: true; height: 4.5; radius: 2.25; color: theme.track
                    Rectangle {
                        height: parent.height; radius: 2.25
                        width: monitorModule.drives.length > 0 ? parent.width * Math.min(1, monitorModule.drives[0].usedPercent / 100.0) : 0
                        color: root.memColor
                    }
                }
                Text {
                    visible: monitorModule.drives.length > 0
                    text: monitorModule.drives.length > 0 ? (Math.round(monitorModule.drives[0].usedPercent) + "%") : ""
                    color: theme.textSecondary; font.pixelSize: 10
                }
                Text {
                    visible: monitorModule.systemPowerWatts > 0
                    text: monitorModule.systemPowerWatts.toFixed(0) + "W"
                    color: theme.caution; font.pixelSize: 10; font.weight: Font.Medium
                }
                Text {
                    visible: monitorModule.hasBattery
                    text: monitorModule.batteryPercent + "%" + (monitorModule.batteryCharging ? " ⚡" : "")
                    color: (!monitorModule.batteryPluggedIn && monitorModule.batteryPercent <= 15) ? theme.criticalColor : theme.success
                    font.pixelSize: 10; font.weight: Font.Medium
                }
            }
        }

        // RIGHT: Open Apps Switcher & Busiest Apps with Focus + Task Kill
        ColumnLayout {
            id: rightCol
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredWidth: root.narrow ? parent.width : parent.width * 0.43
            spacing: 6

            property string rightTab: "apps" // apps | cpu | mem
            property int armedKillPid: -1
            property string armedKillName: ""

            Timer {
                id: disarmKillTimer
                interval: 3500
                onTriggered: { rightCol.armedKillPid = -1; rightCol.armedKillName = "" }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 6

                Text {
                    text: rightCol.rightTab === "apps"
                          ? ("Open apps (" + monitorModule.openWindowCount + ")")
                          : "Tasks"
                    color: theme.textSecondary; font.pixelSize: 12; font.weight: Font.Medium
                }
                Item { Layout.fillWidth: true }

                Rectangle {
                    height: 24; width: 146; radius: 8; color: theme.switchFill; border.width: 1; border.color: theme.hairline
                    Row {
                        anchors.centerIn: parent; spacing: 2
                        Repeater {
                            model: [
                                { id: "apps", label: "Apps" },
                                { id: "cpu",  label: "CPU" },
                                { id: "mem",  label: "Mem" }
                            ]
                            delegate: Rectangle {
                                height: 20; width: 46; radius: 6
                                color: rightCol.rightTab === modelData.id ? theme.fillSelected : "transparent"
                                Text {
                                    anchors.centerIn: parent; text: modelData.label
                                    color: rightCol.rightTab === modelData.id ? theme.textPrimary : theme.textTertiary
                                    font.pixelSize: 10; font.weight: rightCol.rightTab === modelData.id ? Font.DemiBold : Font.Normal
                                }
                                MouseArea {
                                    anchors.fill: parent; cursorShape: Qt.PointingHandCursor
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

            // Filter tasks OR press Enter to quick-launch an app/command
            Rectangle {
                Layout.fillWidth: true
                height: 24; radius: 7
                color: theme.inputBg
                border.width: 1
                border.color: taskInput.activeFocus ? theme.accent : theme.hairline

                RowLayout {
                    anchors.fill: parent; anchors.leftMargin: 8; anchors.rightMargin: 6; spacing: 6
                    TextInput {
                        id: taskInput
                        Layout.fillWidth: true
                        color: theme.textPrimary
                        font.pixelSize: 11
                        clip: true
                        selectByMouse: true
                        onActiveFocusChanged: if (activeFocus) appController.activateWindow()
                        onTextChanged: monitorModule.processFilter = text
                        Keys.onReturnPressed: {
                            if (text.trim().length > 0) {
                                monitorModule.launchCommand(text.trim())
                                text = ""
                            }
                        }
                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: "Filter apps/tasks, or type command + Enter to run..."
                            color: theme.textTertiary; font.pixelSize: 10
                            visible: taskInput.text.length === 0
                        }
                    }
                    Rectangle {
                        visible: taskInput.text.length > 0
                        height: 16; width: 34; radius: 4; color: theme.fillSelected
                        Text { anchors.centerIn: parent; text: "Run"; color: theme.accent; font.pixelSize: 9; font.weight: Font.DemiBold }
                        MouseArea {
                            anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                            onClicked: { monitorModule.launchCommand(taskInput.text.trim()); taskInput.text = "" }
                        }
                    }
                }
            }

            // TAB 1: OPEN DESKTOP WINDOWS (Click to focus / switch, Close window, or Kill PID)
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
                    text: "No open windows detected"
                    color: theme.textTertiary; font.pixelSize: 11
                }

                delegate: Rectangle {
                    readonly property bool isArmed: rightCol.armedKillPid > 0 && rightCol.armedKillPid === modelData.pid
                    width: ListView.view.width
                    height: 28
                    radius: 7
                    color: winRowHover.hovered ? theme.hover : (modelData.active ? theme.fill : "transparent")
                    border.width: modelData.active ? 1 : 0
                    border.color: theme.hairline

                    HoverHandler { id: winRowHover }

                    RowLayout {
                        anchors.fill: parent; anchors.leftMargin: 7; anchors.rightMargin: 5; spacing: 6

                        // Clickable main region -> Focus & bring app to front
                        Item {
                            Layout.fillWidth: true; Layout.fillHeight: true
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
                                    font.pixelSize: 11; font.weight: modelData.active ? Font.DemiBold : Font.Normal
                                    elide: Text.ElideRight; Layout.fillWidth: true
                                }
                                Text {
                                    visible: !isArmed && !winRowHover.hovered
                                    text: modelData.appName
                                    color: theme.textTertiary; font.pixelSize: 9
                                    elide: Text.ElideRight; Layout.maximumWidth: 74
                                }
                            }
                            MouseArea {
                                anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                                onClicked: monitorModule.focusWindow(modelData.windowId)
                            }
                        }

                        // Inline Kill Confirmation (End / Force)
                        Row {
                            visible: isArmed
                            spacing: 4
                            Rectangle {
                                height: 19; width: 34; radius: 5; color: Qt.rgba(theme.warningColor.r, theme.warningColor.g, theme.warningColor.b, 0.22)
                                Text { anchors.centerIn: parent; text: "End"; color: theme.warningColor; font.pixelSize: 9; font.weight: Font.DemiBold }
                                MouseArea {
                                    anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                                    onClicked: { monitorModule.killProcess(modelData.pid, false); rightCol.armedKillPid = -1 }
                                }
                            }
                            Rectangle {
                                height: 19; width: 40; radius: 5; color: Qt.rgba(theme.danger.r, theme.danger.g, theme.danger.b, 0.26)
                                Text { anchors.centerIn: parent; text: "Force"; color: theme.danger; font.pixelSize: 9; font.weight: Font.DemiBold }
                                MouseArea {
                                    anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                                    onClicked: { monitorModule.killProcess(modelData.pid, true); rightCol.armedKillPid = -1 }
                                }
                            }
                        }

                        // Normal Hover Actions: Open/Focus, Close Window, Kill Process
                        Row {
                            visible: !isArmed && winRowHover.hovered
                            spacing: 3
                            Rectangle {
                                width: 20; height: 20; radius: 5; color: focA.containsMouse ? theme.fillSelected : "transparent"
                                AtollIcon { anchors.centerIn: parent; name: "focus"; width: 11; height: 11; color: theme.accent }
                                MouseArea { id: focA; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: monitorModule.focusWindow(modelData.windowId) }
                            }
                            Rectangle {
                                width: 20; height: 20; radius: 5; color: clsA.containsMouse ? theme.fillSelected : "transparent"
                                AtollIcon { anchors.centerIn: parent; name: "close"; width: 11; height: 11; color: theme.textSecondary }
                                MouseArea { id: clsA; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: monitorModule.closeWindow(modelData.windowId) }
                            }
                            Rectangle {
                                visible: modelData.pid > 1
                                width: 20; height: 20; radius: 5; color: kilA.containsMouse ? Qt.rgba(theme.danger.r, theme.danger.g, theme.danger.b, 0.22) : "transparent"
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

            // TAB 2 & 3: BUSIEST PROCESSES (CPU / Memory) with Focus & Task Kill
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
                    height: 26
                    radius: 6
                    color: pRowHover.hovered ? theme.hover : "transparent"

                    HoverHandler { id: pRowHover }

                    RowLayout {
                        anchors.fill: parent; anchors.leftMargin: 6; anchors.rightMargin: 5; spacing: 6
                        Rectangle {
                            width: 6; height: 6; radius: 3
                            color: modelData.cpuPercent >= 40 ? theme.warningColor : root.cpuColor
                            opacity: 0.8
                        }
                        Text {
                            text: modelData.name
                            color: theme.textPrimary; font.pixelSize: 11
                            elide: Text.ElideRight; Layout.fillWidth: true
                        }

                        // Normal stats (when not armed for kill)
                        Row {
                            visible: !isArmed
                            spacing: 6
                            Text {
                                text: modelData.cpuPercent.toFixed(1) + "%"
                                color: monitorModule.processSortBy === "cpu" ? theme.textPrimary : theme.textSecondary
                                font.pixelSize: 10; font.weight: monitorModule.processSortBy === "cpu" ? Font.Medium : Font.Normal
                                width: 38; horizontalAlignment: Text.AlignRight
                                anchors.verticalCenter: parent.verticalCenter
                            }
                            Text {
                                text: modelData.memoryMB >= 1024 ? ((modelData.memoryMB / 1024).toFixed(1) + "G") : (Math.round(modelData.memoryMB) + "M")
                                color: monitorModule.processSortBy === "mem" ? theme.textPrimary : theme.textTertiary
                                font.pixelSize: 10
                                width: 38; horizontalAlignment: Text.AlignRight
                                anchors.verticalCenter: parent.verticalCenter
                            }
                        }

                        // Hover quick Focus & Kill buttons
                        Row {
                            visible: !isArmed && pRowHover.hovered
                            spacing: 3
                            Rectangle {
                                visible: modelData.hasWindow === true
                                width: 19; height: 19; radius: 5; color: pfA.containsMouse ? theme.fillSelected : "transparent"
                                AtollIcon { anchors.centerIn: parent; name: "focus"; width: 10; height: 10; color: theme.accent }
                                MouseArea { id: pfA; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: monitorModule.focusWindow(modelData.windowId) }
                            }
                            Rectangle {
                                width: 19; height: 19; radius: 5; color: pkA.containsMouse ? Qt.rgba(theme.danger.r, theme.danger.g, theme.danger.b, 0.22) : "transparent"
                                AtollIcon { anchors.centerIn: parent; name: "kill"; width: 10; height: 10; color: theme.danger }
                                MouseArea {
                                    id: pkA; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                                    onClicked: { rightCol.armedKillName = modelData.name; rightCol.armedKillPid = -1; disarmKillTimer.restart() }
                                }
                            }
                        }

                        // Inline Kill Confirmation (End / Force)
                        Row {
                            visible: isArmed
                            spacing: 4
                            Rectangle {
                                height: 19; width: 34; radius: 5; color: Qt.rgba(theme.warningColor.r, theme.warningColor.g, theme.warningColor.b, 0.22)
                                Text { anchors.centerIn: parent; text: "End"; color: theme.warningColor; font.pixelSize: 9; font.weight: Font.DemiBold }
                                MouseArea {
                                    anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                                    onClicked: { monitorModule.killProcessByName(modelData.name, false); rightCol.armedKillName = "" }
                                }
                            }
                            Rectangle {
                                height: 19; width: 40; radius: 5; color: Qt.rgba(theme.danger.r, theme.danger.g, theme.danger.b, 0.26)
                                Text { anchors.centerIn: parent; text: "Force"; color: theme.danger; font.pixelSize: 9; font.weight: Font.DemiBold }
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
