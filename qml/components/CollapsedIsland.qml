import QtQuick
import QtQuick.Layouts

Item {
    id: root

    property string styleMode: appController.effectiveCollapsedStyle
    property bool alertActive: appController.alertActive
    readonly property bool isVertical: settings.edgePlacement === "Left" || settings.edgePlacement === "Right"

    function slotEnabled(slotId) {
        if (slotId === "cpu" || slotId === "mem") {
            return settings.collapsedSlots.indexOf(slotId) !== -1
                || settings.collapsedSlots.indexOf("monitor") !== -1
        }
        return settings.collapsedSlots.indexOf(slotId) !== -1
    }

    function slotHasContent(slotId) {
        switch (slotId) {
        case "quota":
            return typeof aiUsageModule !== "undefined" && aiUsageModule && aiUsageModule.collapsedRings.length > 0
        case "media":
            return typeof mediaModule !== "undefined" && mediaModule && mediaModule.hasActivePlayer
        case "cpu":
        case "mem":
            return typeof monitorModule !== "undefined" && monitorModule
        case "apps":
            return typeof monitorModule !== "undefined" && monitorModule && monitorModule.openWindowCount > 0
        case "devices":
            return typeof devicesModule !== "undefined" && devicesModule && devicesModule.collapsedDevices.length > 0
        case "files":
            return typeof clipboardModule !== "undefined" && clipboardModule && clipboardModule.fileCount > 0
        case "notices":
            return typeof noticesModule !== "undefined" && noticesModule
                && (noticesModule.activeAgentCount > 0 || noticesModule.unreadCount > 0)
        case "agenda":
            return typeof plannerModule !== "undefined" && plannerModule && plannerModule.collapsedSummary.length > 0
        case "weather":
            return typeof weatherModule !== "undefined" && weatherModule && weatherModule.hasData
        case "clock":
            return settings.showClock
        default:
            return false
        }
    }

    readonly property var activeOrderedSlots: {
        // Trigger re-evaluation when reactive sources change
        const _order = settings.collapsedSlotOrder
        const _enabled = settings.collapsedSlots
        const _clock = settings.showClock
        const _q = (typeof aiUsageModule !== "undefined" && aiUsageModule) ? aiUsageModule.collapsedRings.length : 0
        const _m = (typeof mediaModule !== "undefined" && mediaModule) ? mediaModule.hasActivePlayer : false
        const _a = (typeof monitorModule !== "undefined" && monitorModule) ? monitorModule.openWindowCount : 0
        const _d = (typeof devicesModule !== "undefined" && devicesModule) ? devicesModule.collapsedDevices.length : 0
        const _f = (typeof clipboardModule !== "undefined" && clipboardModule) ? clipboardModule.fileCount : 0
        const _n = (typeof noticesModule !== "undefined" && noticesModule) ? (noticesModule.activeAgentCount + noticesModule.unreadCount) : 0
        const _p = (typeof plannerModule !== "undefined" && plannerModule) ? plannerModule.collapsedSummary.length : 0
        const _w = (typeof weatherModule !== "undefined" && weatherModule) ? weatherModule.hasData : false
        void(_clock); void(_q); void(_m); void(_a); void(_d); void(_f); void(_n); void(_p); void(_w); void(_enabled)

        let out = []
        for (let i = 0; i < _order.length; ++i) {
            const id = _order[i]
            if (slotEnabled(id) && slotHasContent(id))
                out.push(id)
        }
        return out
    }

    readonly property int contentDesiredWidth: {
        if (alertActive)
            return Math.max(300, Math.min(540, alertRow.implicitWidth + 36))
        if (isVertical) {
            if (styleMode === "Indicator")
                return 8
            return Math.max(46, Math.min(68, settings.collapsedHeight + 16))
        }
        if (styleMode === "Indicator")
            return 128
        if (!settings.autoWidth)
            return settings.collapsedWidth
        return Math.max(150, Math.min(680, horizRow.implicitWidth + 34))
    }

    readonly property int contentDesiredHeight: {
        if (alertActive)
            return Math.max(42, settings.collapsedHeight + 6)
        if (isVertical) {
            if (styleMode === "Indicator")
                return 128
            if (!settings.autoWidth)
                return Math.max(120, Math.min(520, settings.collapsedWidth))
            return Math.max(110, Math.min(520, vertCol.implicitHeight + 28))
        }
        if (styleMode === "Indicator")
            return 8
        return styleMode === "Notch" ? settings.collapsedHeight : (settings.collapsedHeight + 2)
    }

    // Legacy alias kept for compatibility
    readonly property int targetHeight: contentDesiredHeight

    implicitWidth: contentDesiredWidth
    implicitHeight: contentDesiredHeight

    // 1. Minimalist Indicator Mode (Horizontal on Top/Bottom, Vertical on Left/Right)
    Item {
        anchors.fill: parent
        visible: root.styleMode === "Indicator" && !root.alertActive

        // Horizontal bar
        Rectangle {
            visible: !root.isVertical
            anchors.centerIn: parent
            width: parent.width - 14
            height: 4.5
            radius: 2.25
            color: theme.indicator

            Rectangle {
                height: parent.height; radius: parent.radius
                width: (typeof mediaModule !== "undefined" && mediaModule && mediaModule.durationSec > 0)
                       ? parent.width * Math.min(1, mediaModule.positionSec / mediaModule.durationSec) : 0
                color: theme.indicatorProgress
                visible: width > 1
            }
        }

        // Vertical bar (Left / Right edges)
        Rectangle {
            visible: root.isVertical
            anchors.centerIn: parent
            width: 4.5
            height: parent.height - 14
            radius: 2.25
            color: theme.indicator

            Rectangle {
                width: parent.width; radius: parent.radius
                anchors.bottom: parent.bottom
                height: (typeof mediaModule !== "undefined" && mediaModule && mediaModule.durationSec > 0)
                        ? parent.height * Math.min(1, mediaModule.positionSec / mediaModule.durationSec) : 0
                color: theme.indicatorProgress
                visible: height > 1
            }
        }
    }

    // 2A. HORIZONTAL Collapsed Island (Top / Bottom / Taskbar) — dynamically ordered!
    RowLayout {
        id: horizRow
        anchors.centerIn: parent
        spacing: 10
        visible: !root.isVertical && (root.styleMode !== "Indicator") && !root.alertActive

        Repeater {
            model: root.activeOrderedSlots
            delegate: Loader {
                readonly property string slotId: modelData
                Layout.alignment: Qt.AlignVCenter
                sourceComponent: {
                    switch (slotId) {
                    case "quota":   return hQuotaComp
                    case "media":   return hMediaComp
                    case "cpu":     return hCpuComp
                    case "mem":     return hMemComp
                    case "apps":    return hAppsComp
                    case "devices": return hDevicesComp
                    case "files":   return hFilesComp
                    case "notices": return hNoticesComp
                    case "agenda":  return hAgendaComp
                    case "weather": return hWeatherComp
                    case "clock":   return hClockComp
                    default:        return null
                    }
                }
            }
        }
    }

    // 2B. VERTICAL Collapsed Island (Left / Right edges) — sleek stacked dock!
    ColumnLayout {
        id: vertCol
        anchors.centerIn: parent
        spacing: 10
        visible: root.isVertical && (root.styleMode !== "Indicator") && !root.alertActive

        Repeater {
            model: root.activeOrderedSlots
            delegate: Loader {
                readonly property string slotId: modelData
                Layout.alignment: Qt.AlignHCenter
                sourceComponent: {
                    switch (slotId) {
                    case "quota":   return vQuotaComp
                    case "media":   return vMediaComp
                    case "cpu":     return vCpuComp
                    case "mem":     return vMemComp
                    case "apps":    return vAppsComp
                    case "devices": return vDevicesComp
                    case "files":   return vFilesComp
                    case "notices": return vNoticesComp
                    case "agenda":  return vAgendaComp
                    case "weather": return vWeatherComp
                    case "clock":   return vClockComp
                    default:        return null
                    }
                }
            }
        }
    }

    // --- HORIZONTAL SLOT COMPONENTS ---
    Component {
        id: hQuotaComp
        Row {
            spacing: 6
            Repeater {
                model: (typeof aiUsageModule !== "undefined" && aiUsageModule) ? aiUsageModule.collapsedRings : []
                delegate: ConcentricRing {
                    width: 19; height: 19
                    outerProgress: modelData.outerProgress !== undefined ? modelData.outerProgress : 0
                    middleProgress: (settings.nestedQuotaRings && modelData.middleProgress !== undefined) ? modelData.middleProgress : -1
                    innerProgress: (settings.nestedQuotaRings && modelData.innerProgress !== undefined) ? modelData.innerProgress : -1
                    outerColor: modelData.outerColor || theme.accent
                    middleColor: modelData.middleColor || theme.success
                    innerColor: modelData.innerColor || theme.working
                    strokeWidth: settings.nestedQuotaRings ? 2.2 : 2.6
                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: appController.openPage("ai", false) }
                }
            }
        }
    }

    Component {
        id: hMediaComp
        Row {
            spacing: 7
            Rectangle {
                width: 22; height: 22; radius: 6; color: theme.fill; border.width: 1; border.color: theme.outline; clip: true
                anchors.verticalCenter: parent.verticalCenter
                Image {
                    anchors.fill: parent
                    source: (typeof mediaModule !== "undefined" && mediaModule) ? mediaModule.artUrl : ""
                    fillMode: Image.PreserveAspectCrop; visible: status === Image.Ready
                }
                AtollIcon {
                    anchors.centerIn: parent; width: 11; height: 11; name: "media"; color: theme.accent
                    visible: !(typeof mediaModule !== "undefined" && mediaModule && mediaModule.artUrl.length > 0)
                }
            }
            Row {
                spacing: 2.2; height: 14; anchors.verticalCenter: parent.verticalCenter
                Repeater {
                    model: 5
                    Rectangle {
                        width: 2.4; radius: 1.2; anchors.verticalCenter: parent.verticalCenter
                        color: (typeof mediaModule !== "undefined" && mediaModule && mediaModule.coverAccentColor.valid)
                               ? mediaModule.coverAccentColor : theme.equalizerColor
                        height: {
                            if (typeof mediaModule === "undefined" || !mediaModule || !mediaModule.playing) return 3.5
                            const bars = mediaModule.equalizerBars
                            return (bars && bars.length > index) ? Math.max(4, Math.round(bars[index] * 14)) : (5 + (index % 3) * 3)
                        }
                        Behavior on height { enabled: settings.animationsEnabled; NumberAnimation { duration: 90 } }
                    }
                }
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: (typeof mediaModule !== "undefined" && mediaModule)
                      ? (mediaModule.currentLyric.length > 0 ? mediaModule.currentLyric : mediaModule.title) : ""
                color: theme.textPrimary; font.pixelSize: 12; font.family: theme.fontFamily
                elide: Text.ElideRight; maximumLineCount: 1; width: Math.min(implicitWidth, 130)
                visible: text.length > 0
            }
        }
    }

    Component {
        id: hCpuComp
        Row {
            spacing: 3
            Text { text: "CPU"; color: theme.textTertiary; font.pixelSize: 10; font.weight: Font.Medium; anchors.verticalCenter: parent.verticalCenter }
            Text {
                text: (typeof monitorModule !== "undefined" && monitorModule) ? (Math.round(monitorModule.cpuPercent) + "%") : ""
                color: (typeof monitorModule !== "undefined" && monitorModule && monitorModule.cpuPercent >= 85) ? theme.criticalColor : theme.textPrimary
                font.pixelSize: 11; font.weight: Font.DemiBold; anchors.verticalCenter: parent.verticalCenter
            }
        }
    }

    Component {
        id: hMemComp
        Row {
            spacing: 3
            Text { text: "MEM"; color: theme.textTertiary; font.pixelSize: 10; font.weight: Font.Medium; anchors.verticalCenter: parent.verticalCenter }
            Text {
                text: (typeof monitorModule !== "undefined" && monitorModule) ? (Math.round(monitorModule.memPercent) + "%") : ""
                color: theme.textSecondary; font.pixelSize: 11; font.weight: Font.Medium; anchors.verticalCenter: parent.verticalCenter
            }
        }
    }

    Component {
        id: hAppsComp
        Row {
            spacing: 4
            AtollIcon { name: "window"; width: 12; height: 12; color: theme.accent; anchors.verticalCenter: parent.verticalCenter }
            Text {
                text: (typeof monitorModule !== "undefined" && monitorModule) ? String(monitorModule.openWindowCount) : ""
                color: theme.textPrimary; font.pixelSize: 11; font.weight: Font.DemiBold; anchors.verticalCenter: parent.verticalCenter
            }
        }
    }

    Component {
        id: hDevicesComp
        Row {
            spacing: 5
            Repeater {
                model: (typeof devicesModule !== "undefined" && devicesModule) ? devicesModule.collapsedDevices : []
                delegate: ConcentricRing {
                    width: 18; height: 18
                    outerProgress: modelData.percent >= 0 ? modelData.percent / 100.0 : 0
                    outerColor: modelData.color || theme.success
                    strokeWidth: 2.2
                }
            }
        }
    }

    Component {
        id: hFilesComp
        Row {
            spacing: 4
            AtollIcon { name: "folder"; width: 12; height: 12; color: theme.accent; anchors.verticalCenter: parent.verticalCenter }
            Text {
                text: (typeof clipboardModule !== "undefined" && clipboardModule) ? String(clipboardModule.fileCount) : ""
                color: theme.textPrimary; font.pixelSize: 11; font.weight: Font.DemiBold; anchors.verticalCenter: parent.verticalCenter
            }
        }
    }

    Component {
        id: hNoticesComp
        Row {
            spacing: 6
            Rectangle {
                visible: typeof noticesModule !== "undefined" && noticesModule && noticesModule.activeAgentCount > 0
                height: 20; width: agRow.implicitWidth + 12; radius: 10
                color: (typeof noticesModule !== "undefined" && noticesModule && noticesModule.pendingApprovalCount > 0)
                       ? Qt.rgba(theme.caution.r, theme.caution.g, theme.caution.b, 0.22)
                       : Qt.rgba(theme.working.r, theme.working.g, theme.working.b, 0.20)
                Row {
                    id: agRow; anchors.centerIn: parent; spacing: 5
                    Rectangle {
                        width: 6; height: 6; radius: 3; anchors.verticalCenter: parent.verticalCenter
                        color: (typeof noticesModule !== "undefined" && noticesModule && noticesModule.pendingApprovalCount > 0) ? theme.caution : theme.working
                    }
                    Text {
                        text: (typeof noticesModule !== "undefined" && noticesModule && noticesModule.pendingApprovalCount > 0)
                              ? ("Approval " + noticesModule.pendingApprovalCount)
                              : (noticesModule ? (noticesModule.activeAgentCount + " running") : "")
                        color: theme.textPrimary; font.pixelSize: 10; font.weight: Font.DemiBold
                    }
                }
            }
            Row {
                spacing: 3
                visible: typeof noticesModule !== "undefined" && noticesModule && noticesModule.unreadCount > 0
                AtollIcon { name: "notices"; width: 12; height: 12; color: theme.accent; anchors.verticalCenter: parent.verticalCenter }
                Text {
                    text: (typeof noticesModule !== "undefined" && noticesModule) ? String(noticesModule.unreadCount) : ""
                    color: theme.textPrimary; font.pixelSize: 11; font.weight: Font.DemiBold; anchors.verticalCenter: parent.verticalCenter
                }
            }
        }
    }

    Component {
        id: hAgendaComp
        Text {
            text: (typeof plannerModule !== "undefined" && plannerModule) ? plannerModule.collapsedSummary : ""
            color: theme.reminder; font.pixelSize: 11; elide: Text.ElideRight; maximumLineCount: 1
            width: Math.min(implicitWidth, 115)
        }
    }

    Component {
        id: hWeatherComp
        Row {
            spacing: 4
            AtollIcon { name: "weather"; width: 13; height: 13; color: theme.textSecondary; anchors.verticalCenter: parent.verticalCenter }
            Text {
                text: (typeof weatherModule !== "undefined" && weatherModule) ? weatherModule.temperatureText : ""
                color: theme.textPrimary; font.pixelSize: 12; font.weight: Font.Medium; anchors.verticalCenter: parent.verticalCenter
            }
        }
    }

    Component {
        id: hClockComp
        Row {
            spacing: 5
            SevenSegmentClock {
                visible: settings.clockStyle === "SevenSegment"
                timeText: appController.clockTime; digitColor: theme.clockColor; anchors.verticalCenter: parent.verticalCenter
            }
            Text {
                visible: settings.clockStyle !== "SevenSegment"
                text: settings.showDate ? (appController.clockDate + "  " + appController.clockTime) : appController.clockTime
                color: theme.clockColor
                font.pixelSize: settings.clockStyle === "Serif" ? 15 : 13
                font.italic: settings.clockStyle === "Serif"
                font.weight: settings.clockStyle === "Simple" ? Font.Medium : Font.Normal
                font.family: settings.clockStyle === "Serif" ? "Georgia, Serif" : theme.fontFamily
                anchors.verticalCenter: parent.verticalCenter
            }
        }
    }

    // --- VERTICAL SLOT COMPONENTS (for Left / Right Edge Dock) ---
    Component {
        id: vQuotaComp
        Column {
            spacing: 5
            Repeater {
                model: (typeof aiUsageModule !== "undefined" && aiUsageModule) ? aiUsageModule.collapsedRings : []
                delegate: ConcentricRing {
                    width: 20; height: 20; anchors.horizontalCenter: parent.horizontalCenter
                    outerProgress: modelData.outerProgress !== undefined ? modelData.outerProgress : 0
                    middleProgress: (settings.nestedQuotaRings && modelData.middleProgress !== undefined) ? modelData.middleProgress : -1
                    innerProgress: (settings.nestedQuotaRings && modelData.innerProgress !== undefined) ? modelData.innerProgress : -1
                    outerColor: modelData.outerColor || theme.accent
                    middleColor: modelData.middleColor || theme.success
                    innerColor: modelData.innerColor || theme.working
                    strokeWidth: 2.2
                }
            }
        }
    }

    Component {
        id: vMediaComp
        Column {
            spacing: 4
            Rectangle {
                width: 28; height: 28; radius: 7; color: theme.fill; border.width: 1; border.color: theme.outline; clip: true
                anchors.horizontalCenter: parent.horizontalCenter
                Image {
                    anchors.fill: parent
                    source: (typeof mediaModule !== "undefined" && mediaModule) ? mediaModule.artUrl : ""
                    fillMode: Image.PreserveAspectCrop; visible: status === Image.Ready
                }
                AtollIcon {
                    anchors.centerIn: parent; width: 13; height: 13; name: "media"; color: theme.accent
                    visible: !(typeof mediaModule !== "undefined" && mediaModule && mediaModule.artUrl.length > 0)
                }
            }
            Row {
                spacing: 2; height: 10; anchors.horizontalCenter: parent.horizontalCenter
                Repeater {
                    model: 4
                    Rectangle {
                        width: 2.2; radius: 1.1; anchors.bottom: parent.bottom
                        color: (typeof mediaModule !== "undefined" && mediaModule && mediaModule.coverAccentColor.valid)
                               ? mediaModule.coverAccentColor : theme.equalizerColor
                        height: {
                            if (typeof mediaModule === "undefined" || !mediaModule || !mediaModule.playing) return 3
                            const bars = mediaModule.equalizerBars
                            return (bars && bars.length > index) ? Math.max(3, Math.round(bars[index] * 10)) : (4 + (index % 3) * 2)
                        }
                        Behavior on height { enabled: settings.animationsEnabled; NumberAnimation { duration: 90 } }
                    }
                }
            }
        }
    }

    Component {
        id: vCpuComp
        Column {
            spacing: 0
            Text { text: "CPU"; color: theme.textTertiary; font.pixelSize: 8; font.weight: Font.DemiBold; anchors.horizontalCenter: parent.horizontalCenter }
            Text {
                text: (typeof monitorModule !== "undefined" && monitorModule) ? (Math.round(monitorModule.cpuPercent) + "%") : "0%"
                color: (typeof monitorModule !== "undefined" && monitorModule && monitorModule.cpuPercent >= 85) ? theme.criticalColor : theme.textPrimary
                font.pixelSize: 11; font.weight: Font.DemiBold; anchors.horizontalCenter: parent.horizontalCenter
            }
        }
    }

    Component {
        id: vMemComp
        Column {
            spacing: 0
            Text { text: "MEM"; color: theme.textTertiary; font.pixelSize: 8; font.weight: Font.DemiBold; anchors.horizontalCenter: parent.horizontalCenter }
            Text {
                text: (typeof monitorModule !== "undefined" && monitorModule) ? (Math.round(monitorModule.memPercent) + "%") : "0%"
                color: theme.textSecondary; font.pixelSize: 11; font.weight: Font.Medium; anchors.horizontalCenter: parent.horizontalCenter
            }
        }
    }

    Component {
        id: vAppsComp
        Column {
            spacing: 2
            AtollIcon { name: "window"; width: 13; height: 13; color: theme.accent; anchors.horizontalCenter: parent.horizontalCenter }
            Text {
                text: (typeof monitorModule !== "undefined" && monitorModule) ? String(monitorModule.openWindowCount) : "0"
                color: theme.textPrimary; font.pixelSize: 10; font.weight: Font.DemiBold; anchors.horizontalCenter: parent.horizontalCenter
            }
        }
    }

    Component {
        id: vDevicesComp
        Column {
            spacing: 4
            Repeater {
                model: (typeof devicesModule !== "undefined" && devicesModule) ? devicesModule.collapsedDevices : []
                delegate: ConcentricRing {
                    width: 18; height: 18; anchors.horizontalCenter: parent.horizontalCenter
                    outerProgress: modelData.percent >= 0 ? modelData.percent / 100.0 : 0
                    outerColor: modelData.color || theme.success
                    strokeWidth: 2.2
                }
            }
        }
    }

    Component {
        id: vFilesComp
        Column {
            spacing: 1
            AtollIcon { name: "folder"; width: 12; height: 12; color: theme.accent; anchors.horizontalCenter: parent.horizontalCenter }
            Text {
                text: (typeof clipboardModule !== "undefined" && clipboardModule) ? String(clipboardModule.fileCount) : ""
                color: theme.textPrimary; font.pixelSize: 10; font.weight: Font.DemiBold; anchors.horizontalCenter: parent.horizontalCenter
            }
        }
    }

    Component {
        id: vNoticesComp
        Column {
            spacing: 2
            AtollIcon {
                name: "notices"; width: 13; height: 13; anchors.horizontalCenter: parent.horizontalCenter
                color: (typeof noticesModule !== "undefined" && noticesModule && noticesModule.pendingApprovalCount > 0) ? theme.caution : theme.accent
            }
            Text {
                text: (typeof noticesModule !== "undefined" && noticesModule) ? String(Math.max(noticesModule.unreadCount, noticesModule.activeAgentCount)) : ""
                color: theme.textPrimary; font.pixelSize: 10; font.weight: Font.DemiBold; anchors.horizontalCenter: parent.horizontalCenter
            }
        }
    }

    Component {
        id: vAgendaComp
        AtollIcon { name: "planner"; width: 14; height: 14; color: theme.reminder }
    }

    Component {
        id: vWeatherComp
        Column {
            spacing: 1
            AtollIcon { name: "weather"; width: 14; height: 14; color: theme.textSecondary; anchors.horizontalCenter: parent.horizontalCenter }
            Text {
                text: (typeof weatherModule !== "undefined" && weatherModule) ? weatherModule.temperatureText : ""
                color: theme.textPrimary; font.pixelSize: 11; font.weight: Font.Medium; anchors.horizontalCenter: parent.horizontalCenter
            }
        }
    }

    Component {
        id: vClockComp
        Column {
            spacing: -2
            readonly property var parts: appController.clockTime.split(":")
            Text {
                text: parts.length > 0 ? parts[0] : ""
                color: theme.clockColor; font.pixelSize: 13; font.weight: Font.DemiBold
                font.family: settings.clockStyle === "Serif" ? "Georgia, Serif" : theme.fontFamily
                anchors.horizontalCenter: parent.horizontalCenter
            }
            Text {
                text: parts.length > 1 ? parts[1] : ""
                color: theme.textSecondary; font.pixelSize: 12; font.weight: Font.Medium
                font.family: settings.clockStyle === "Serif" ? "Georgia, Serif" : theme.fontFamily
                anchors.horizontalCenter: parent.horizontalCenter
            }
        }
    }

    // 3. Transient Alert / Quota Threshold / Agent Approval Banner
    RowLayout {
        id: alertRow
        anchors.centerIn: parent
        spacing: 10
        visible: root.alertActive

        Rectangle {
            width: 8; height: 8; radius: 4
            color: appController.alertSeverity === "critical" ? theme.criticalColor
                   : ((appController.alertSeverity === "warning" || appController.alertSeverity === "approval") ? theme.warningColor : theme.accent)
        }

        Column {
            spacing: 1
            Text {
                text: appController.alertTitle
                color: theme.textPrimary; font.pixelSize: 12; font.weight: Font.DemiBold
                elide: Text.ElideRight; maximumLineCount: 1
            }
            Text {
                visible: appController.alertBody.length > 0
                text: appController.alertBody
                color: theme.textSecondary; font.pixelSize: 10
                elide: Text.ElideRight; maximumLineCount: 1
                width: Math.min(implicitWidth, 230)
            }
        }

        Repeater {
            model: appController.alertButtons
            delegate: Rectangle {
                height: 24; width: btnLbl.implicitWidth + 16; radius: 12
                color: modelData.primary ? theme.accent : theme.fillSelected
                Text {
                    id: btnLbl; anchors.centerIn: parent
                    text: modelData.label || ""
                    color: modelData.primary ? theme.onAccent : theme.textPrimary
                    font.pixelSize: 10; font.weight: Font.DemiBold
                }
                MouseArea {
                    anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                    onClicked: appController.triggerAlertButton(modelData.key)
                }
            }
        }
    }

    // Left & Right Collapsed Width Resize Handles (horizontal mode only)
    MouseArea {
        visible: !root.isVertical && root.styleMode !== "Indicator" && !root.alertActive
        anchors.left: parent.left; anchors.top: parent.top; anchors.bottom: parent.bottom
        width: 8; cursorShape: Qt.SizeHorCursor
        property real startX: 0; property int startW: 300
        onPressed: (m) => { startX = mapToGlobal(m.x, m.y).x; startW = root.width; m.accepted = true }
        onPositionChanged: (m) => {
            if (!pressed) return
            settings.autoWidth = false
            settings.collapsedWidth = Math.max(150, Math.min(840, Math.round(startW + (startX - mapToGlobal(m.x, m.y).x) * 2)))
        }
        onDoubleClicked: settings.autoWidth = !settings.autoWidth
    }
    MouseArea {
        visible: !root.isVertical && root.styleMode !== "Indicator" && !root.alertActive
        anchors.right: parent.right; anchors.top: parent.top; anchors.bottom: parent.bottom
        width: 8; cursorShape: Qt.SizeHorCursor
        property real startX: 0; property int startW: 300
        onPressed: (m) => { startX = mapToGlobal(m.x, m.y).x; startW = root.width; m.accepted = true }
        onPositionChanged: (m) => {
            if (!pressed) return
            settings.autoWidth = false
            settings.collapsedWidth = Math.max(150, Math.min(840, Math.round(startW + (mapToGlobal(m.x, m.y).x - startX) * 2)))
        }
        onDoubleClicked: settings.autoWidth = !settings.autoWidth
    }
}
