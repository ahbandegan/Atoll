import QtQuick
import QtQuick.Layouts

Item {
    id: root

    property string styleMode: appController.effectiveCollapsedStyle
    property bool alertActive: appController.alertActive
    readonly property bool isVertical: settings.edgePlacement === "Left" || settings.edgePlacement === "Right"

    function dg(val) {
        void(i18n.isPersian); void(i18n.persianDigits)
        return i18n.digits(val)
    }

    function slotEnabled(slotId) {
        if (slotId === "clock")
            return settings.showClock && settings.collapsedSlots.indexOf("clock") !== -1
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
        case "timer":
            return typeof focusToolsModule !== "undefined" && focusToolsModule && focusToolsModule.hasActiveClock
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
        const _order = settings.collapsedSlotOrder
        const _enabled = settings.collapsedSlots
        const _clock = settings.showClock
        const _q = (typeof aiUsageModule !== "undefined" && aiUsageModule) ? aiUsageModule.collapsedRings.length : 0
        const _m = (typeof mediaModule !== "undefined" && mediaModule) ? mediaModule.hasActivePlayer : false
        const _t = (typeof focusToolsModule !== "undefined" && focusToolsModule) ? focusToolsModule.hasActiveClock : false
        const _a = (typeof monitorModule !== "undefined" && monitorModule) ? monitorModule.openWindowCount : 0
        const _d = (typeof devicesModule !== "undefined" && devicesModule) ? devicesModule.collapsedDevices.length : 0
        const _f = (typeof clipboardModule !== "undefined" && clipboardModule) ? clipboardModule.fileCount : 0
        const _n = (typeof noticesModule !== "undefined" && noticesModule) ? (noticesModule.activeAgentCount + noticesModule.unreadCount) : 0
        const _p = (typeof plannerModule !== "undefined" && plannerModule) ? plannerModule.collapsedSummary.length : 0
        const _w = (typeof weatherModule !== "undefined" && weatherModule) ? weatherModule.hasData : false
        void(_clock); void(_q); void(_m); void(_t); void(_a); void(_d); void(_f); void(_n); void(_p); void(_w); void(_enabled)

        let out = []
        for (let i = 0; i < _order.length; ++i) {
            const id = _order[i]
            if (slotEnabled(id) && slotHasContent(id))
                out.push(id)
        }
        // Fallback when user disabled or emptied every slot so the pill never renders blank
        if (out.length === 0 && _clock)
            out.push("clock")
        return out
    }

    readonly property int contentDesiredWidth: {
        if (alertActive)
            return Math.max(260, Math.min(540, alertRow.implicitWidth + 34))
        if (isVertical) {
            if (styleMode === "Indicator")
                return 6
            return Math.max(44, Math.min(64, settings.collapsedHeight + 12))
        }
        if (styleMode === "Indicator")
            return 132
        if (!settings.autoWidth)
            return settings.collapsedWidth
        const dotExtra = appController.privacyDot > 0 ? 16 : 0
        return Math.max(128, Math.min(760, horizRow.implicitWidth + 36 + dotExtra))
    }

    readonly property int contentDesiredHeight: {
        if (alertActive)
            return Math.max(40, settings.collapsedHeight + 6)
        if (isVertical) {
            if (styleMode === "Indicator")
                return 132
            if (!settings.autoWidth)
                return Math.max(96, Math.min(560, settings.collapsedWidth))
            return Math.max(84, Math.min(560, vertCol.implicitHeight + 24))
        }
        if (styleMode === "Indicator")
            return 6
        return styleMode === "Notch" ? settings.collapsedHeight : (settings.collapsedHeight + 2)
    }

    readonly property int targetHeight: contentDesiredHeight

    implicitWidth: contentDesiredWidth
    implicitHeight: contentDesiredHeight

    // 1. Minimalist Indicator Mode
    Item {
        anchors.fill: parent
        visible: root.styleMode === "Indicator" && !root.alertActive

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

    // 2A. HORIZONTAL Collapsed Island (clipped cleanly to respect fixed width)
    Item {
        anchors.fill: parent
        anchors.leftMargin: root.styleMode === "Capsule" ? 14 : 11
        anchors.rightMargin: (root.styleMode === "Capsule" ? 14 : 11) + (appController.privacyDot > 0 ? 12 : 0)
        clip: true
        visible: !root.isVertical && (root.styleMode !== "Indicator") && !root.alertActive

        RowLayout {
            id: horizRow
            anchors.centerIn: parent
            spacing: 8

            Repeater {
                model: root.activeOrderedSlots
                delegate: Loader {
                    readonly property string slotId: modelData
                    Layout.alignment: Qt.AlignVCenter
                    sourceComponent: {
                        switch (slotId) {
                        case "quota":   return hQuotaComp
                        case "media":   return hMediaComp
                        case "timer":   return hTimerComp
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
    }

    // 2B. VERTICAL Collapsed Island (clipped and scrollable if slots overflow height)
    Flickable {
        id: vertFlick
        anchors.fill: parent
        anchors.topMargin: 10
        anchors.bottomMargin: 10
        contentWidth: width
        contentHeight: Math.max(height, vertCol.implicitHeight)
        clip: true
        interactive: vertCol.implicitHeight > height
        boundsBehavior: Flickable.StopAtBounds
        visible: root.isVertical && (root.styleMode !== "Indicator") && !root.alertActive

        ColumnLayout {
            id: vertCol
            width: vertFlick.width
            y: vertCol.implicitHeight < vertFlick.height ? Math.round((vertFlick.height - vertCol.implicitHeight) / 2) : 0
            spacing: 9

            Repeater {
                model: root.activeOrderedSlots
                delegate: Loader {
                    readonly property string slotId: modelData
                    Layout.alignment: Qt.AlignHCenter
                    sourceComponent: {
                        switch (slotId) {
                        case "quota":   return vQuotaComp
                        case "media":   return vMediaComp
                        case "timer":   return vTimerComp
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
    }

    // --- HORIZONTAL SLOT COMPONENTS ---
    Component {
        id: hQuotaComp
        Row {
            spacing: 5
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
                }
            }
        }
    }

    Component {
        id: hMediaComp
        Rectangle {
            implicitWidth: mInner.implicitWidth + 14
            implicitHeight: 24
            width: implicitWidth
            height: implicitHeight
            radius: 12
            color: Qt.rgba(1, 1, 1, theme.isDark ? 0.045 : 0.06)
            border.width: 1
            border.color: theme.hairline

            Row {
                id: mInner
                anchors.centerIn: parent
                spacing: 6

                Rectangle {
                    width: 18; height: 18; radius: 6
                    color: theme.fill; border.width: 1; border.color: theme.outline
                    anchors.verticalCenter: parent.verticalCenter
                    RoundedCover {
                        id: miniCover
                        anchors.fill: parent
                        radius: 5
                        source: (typeof mediaModule !== "undefined" && mediaModule) ? mediaModule.artUrl : ""
                    }
                    AtollIcon {
                        anchors.centerIn: parent; width: 10; height: 10; name: "media"; color: theme.accent
                        visible: miniCover.status !== Image.Ready
                    }
                }
                Row {
                    spacing: 2; height: 13; anchors.verticalCenter: parent.verticalCenter
                    Repeater {
                        model: 5
                        Rectangle {
                            width: 2.3; radius: 1.15; anchors.verticalCenter: parent.verticalCenter
                            color: theme.equalizerColor
                            height: {
                                if (typeof mediaModule === "undefined" || !mediaModule || !mediaModule.playing) return 3.5
                                const bars = mediaModule.equalizerBars
                                return (bars && bars.length > index) ? Math.max(3.5, Math.round(bars[index] * 13)) : (5 + (index % 3) * 2)
                            }
                            Behavior on height { enabled: settings.animationsEnabled; NumberAnimation { duration: 90 } }
                        }
                    }
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: (typeof mediaModule !== "undefined" && mediaModule) ? mediaModule.collapsedText : ""
                    color: theme.textPrimary; font.pixelSize: 12; font.weight: Font.Medium
                    font.family: theme.persianFontFamily
                    elide: Text.ElideRight; maximumLineCount: 1; width: Math.min(implicitWidth, 136)
                    visible: text.length > 0
                }
            }
        }
    }

    Component {
        id: hTimerComp
        Rectangle {
            implicitWidth: tmRow.implicitWidth + 12
            implicitHeight: 22
            width: implicitWidth; height: implicitHeight; radius: 11
            color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.18)
            border.width: 1; border.color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.35)
            Row {
                id: tmRow; anchors.centerIn: parent; spacing: 4
                AtollIcon { name: "timer"; width: 11; height: 11; color: theme.accent; anchors.verticalCenter: parent.verticalCenter }
                Text {
                    text: (typeof focusToolsModule !== "undefined" && focusToolsModule) ? focusToolsModule.collapsedClockText : ""
                    color: theme.textPrimary; font.pixelSize: 11; font.weight: Font.DemiBold; font.family: theme.fontFamily
                    anchors.verticalCenter: parent.verticalCenter
                }
            }
        }
    }

    Component {
        id: hCpuComp
        Row {
            spacing: 3
            Text { text: "CPU"; color: theme.textTertiary; font.pixelSize: 10; font.weight: Font.DemiBold; anchors.verticalCenter: parent.verticalCenter }
            Text {
                text: (typeof monitorModule !== "undefined" && monitorModule) ? root.dg(Math.round(monitorModule.cpuPercent) + "%") : ""
                color: (typeof monitorModule !== "undefined" && monitorModule && monitorModule.cpuPercent >= 85) ? theme.criticalColor : theme.textPrimary
                font.pixelSize: 11; font.weight: Font.DemiBold; font.family: theme.fontFamily; anchors.verticalCenter: parent.verticalCenter
            }
        }
    }

    Component {
        id: hMemComp
        Row {
            spacing: 3
            Text { text: "MEM"; color: theme.textTertiary; font.pixelSize: 10; font.weight: Font.DemiBold; anchors.verticalCenter: parent.verticalCenter }
            Text {
                text: (typeof monitorModule !== "undefined" && monitorModule) ? root.dg(Math.round(monitorModule.memPercent) + "%") : ""
                color: theme.textSecondary; font.pixelSize: 11; font.weight: Font.Medium; font.family: theme.fontFamily; anchors.verticalCenter: parent.verticalCenter
            }
        }
    }

    Component {
        id: hAppsComp
        Row {
            spacing: 4
            AtollIcon { name: "window"; width: 12; height: 12; color: theme.accent; anchors.verticalCenter: parent.verticalCenter }
            Text {
                text: (typeof monitorModule !== "undefined" && monitorModule) ? root.dg(String(monitorModule.openWindowCount)) : ""
                color: theme.textPrimary; font.pixelSize: 11; font.weight: Font.DemiBold; font.family: theme.fontFamily; anchors.verticalCenter: parent.verticalCenter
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
                text: (typeof clipboardModule !== "undefined" && clipboardModule) ? root.dg(String(clipboardModule.fileCount)) : ""
                color: theme.textPrimary; font.pixelSize: 11; font.weight: Font.DemiBold; font.family: theme.fontFamily; anchors.verticalCenter: parent.verticalCenter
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
                              ? root.dg(String(noticesModule.pendingApprovalCount))
                              : (noticesModule ? root.dg(String(noticesModule.activeAgentCount)) : "")
                        color: theme.textPrimary; font.pixelSize: 10; font.weight: Font.DemiBold; font.family: theme.fontFamily
                    }
                }
            }
            Row {
                spacing: 3
                visible: typeof noticesModule !== "undefined" && noticesModule && noticesModule.unreadCount > 0
                AtollIcon { name: "notices"; width: 12; height: 12; color: theme.accent; anchors.verticalCenter: parent.verticalCenter }
                Text {
                    text: (typeof noticesModule !== "undefined" && noticesModule) ? root.dg(String(noticesModule.unreadCount)) : ""
                    color: theme.textPrimary; font.pixelSize: 11; font.weight: Font.DemiBold; font.family: theme.fontFamily; anchors.verticalCenter: parent.verticalCenter
                }
            }
        }
    }

    Component {
        id: hAgendaComp
        Text {
            text: (typeof plannerModule !== "undefined" && plannerModule) ? plannerModule.collapsedSummary : ""
            color: theme.reminder; font.pixelSize: 11; font.family: theme.persianFontFamily
            elide: Text.ElideRight; maximumLineCount: 1
            width: Math.min(implicitWidth, 118)
        }
    }

    Component {
        id: hWeatherComp
        Row {
            spacing: 4
            AtollIcon {
                name: (typeof weatherModule !== "undefined" && weatherModule && weatherModule.conditionIcon.length > 0)
                      ? weatherModule.conditionIcon : "weather"
                width: 13; height: 13; color: theme.textSecondary; anchors.verticalCenter: parent.verticalCenter
            }
            Text {
                text: (typeof weatherModule !== "undefined" && weatherModule) ? root.dg(weatherModule.temperatureText) : ""
                color: theme.textPrimary; font.pixelSize: 12; font.weight: Font.Medium; font.family: theme.fontFamily; anchors.verticalCenter: parent.verticalCenter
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
                font.pixelSize: settings.clockStyle === "Serif" ? 14 : 13
                font.italic: settings.clockStyle === "Serif"
                font.weight: settings.clockStyle === "Simple" ? Font.DemiBold : Font.Normal
                font.family: settings.clockStyle === "Serif" ? "Georgia, Serif" : theme.fontFamily
                anchors.verticalCenter: parent.verticalCenter
            }
        }
    }

    // --- VERTICAL SLOT COMPONENTS ---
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
                width: 28; height: 28; radius: 7; color: theme.fill; border.width: 1; border.color: theme.outline
                anchors.horizontalCenter: parent.horizontalCenter
                RoundedCover {
                    id: vCover
                    anchors.fill: parent
                    radius: 6
                    source: (typeof mediaModule !== "undefined" && mediaModule) ? mediaModule.artUrl : ""
                }
                AtollIcon {
                    anchors.centerIn: parent; width: 13; height: 13; name: "media"; color: theme.accent
                    visible: vCover.status !== Image.Ready
                }
            }
            Row {
                spacing: 2; height: 10; anchors.horizontalCenter: parent.horizontalCenter
                Repeater {
                    model: 4
                    Rectangle {
                        width: 2.2; radius: 1.1; anchors.bottom: parent.bottom
                        color: theme.equalizerColor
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
        id: vTimerComp
        Column {
            spacing: 1
            AtollIcon { name: "timer"; width: 12; height: 12; color: theme.accent; anchors.horizontalCenter: parent.horizontalCenter }
            Text {
                text: (typeof focusToolsModule !== "undefined" && focusToolsModule) ? focusToolsModule.collapsedClockText : ""
                color: theme.textPrimary; font.pixelSize: 9; font.weight: Font.DemiBold; anchors.horizontalCenter: parent.horizontalCenter
            }
        }
    }

    Component {
        id: vCpuComp
        Column {
            spacing: 0
            Text { text: "CPU"; color: theme.textTertiary; font.pixelSize: 8; font.weight: Font.DemiBold; anchors.horizontalCenter: parent.horizontalCenter }
            Text {
                text: (typeof monitorModule !== "undefined" && monitorModule) ? root.dg(Math.round(monitorModule.cpuPercent) + "%") : "0%"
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
                text: (typeof monitorModule !== "undefined" && monitorModule) ? root.dg(Math.round(monitorModule.memPercent) + "%") : "0%"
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
                text: (typeof monitorModule !== "undefined" && monitorModule) ? root.dg(String(monitorModule.openWindowCount)) : "0"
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
                text: (typeof clipboardModule !== "undefined" && clipboardModule) ? root.dg(String(clipboardModule.fileCount)) : ""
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
                text: (typeof noticesModule !== "undefined" && noticesModule) ? root.dg(String(Math.max(noticesModule.unreadCount, noticesModule.activeAgentCount))) : ""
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
            AtollIcon {
                name: (typeof weatherModule !== "undefined" && weatherModule && weatherModule.conditionIcon.length > 0)
                      ? weatherModule.conditionIcon : "weather"
                width: 14; height: 14; color: theme.textSecondary; anchors.horizontalCenter: parent.horizontalCenter
            }
            Text {
                text: (typeof weatherModule !== "undefined" && weatherModule) ? root.dg(weatherModule.temperatureText) : ""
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

    // Persistent Camera (Green) / Microphone (Red) Privacy Indicator Dot
    Rectangle {
        visible: appController.privacyDot > 0 && !root.alertActive
        width: root.styleMode === "Indicator" ? 6 : 8
        height: width
        radius: width / 2
        anchors.right: parent.right
        anchors.rightMargin: root.styleMode === "Indicator" ? 4 : 10
        anchors.verticalCenter: parent.verticalCenter
        color: appController.privacyDot === 2 ? "#34D399" : "#F87171"
        SequentialAnimation on opacity {
            running: appController.privacyDot > 0 && settings.animationsEnabled
            loops: Animation.Infinite
            NumberAnimation { from: 1.0; to: 0.45; duration: 900; easing.type: Easing.InOutSine }
            NumberAnimation { from: 0.45; to: 1.0; duration: 900; easing.type: Easing.InOutSine }
        }
    }

    // 3. Transient Alert / Live OSD Toast Banner
    RowLayout {
        id: alertRow
        anchors.centerIn: parent
        spacing: 10
        visible: root.alertActive

        Rectangle {
            visible: appController.alertIcon.length > 0
            Layout.preferredWidth: 24; Layout.preferredHeight: 24; radius: 8
            color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.16)
            AtollIcon {
                anchors.centerIn: parent
                name: appController.alertIcon
                width: 13; height: 13
                color: appController.alertIcon === "camera" ? "#34D399"
                       : (appController.alertIcon === "mic" ? "#F87171"
                       : (appController.alertIcon === "heart" ? theme.liked
                       : (appController.alertSeverity === "critical" ? theme.criticalColor
                       : (appController.alertSeverity === "warning" ? theme.warningColor : theme.accent))))
            }
        }

        Rectangle {
            visible: appController.alertIcon.length === 0
            Layout.preferredWidth: 8; Layout.preferredHeight: 8; radius: 4
            color: appController.alertSeverity === "critical" ? theme.criticalColor
                   : ((appController.alertSeverity === "warning" || appController.alertSeverity === "approval") ? theme.warningColor : theme.accent)
        }

        Column {
            spacing: 1
            Text {
                text: appController.alertTitle
                color: theme.textPrimary; font.pixelSize: 12; font.weight: Font.DemiBold; font.family: theme.persianFontFamily
                elide: Text.ElideRight; maximumLineCount: 1
            }
            Text {
                visible: appController.alertBody.length > 0
                text: appController.alertBody
                color: theme.textSecondary; font.pixelSize: 10; font.family: theme.persianFontFamily
                elide: Text.ElideRight; maximumLineCount: 1
                width: Math.min(implicitWidth, 230)
            }
        }

        Rectangle {
            visible: appController.alertProgress >= 0 && appController.alertButtons.length === 0
            Layout.preferredWidth: 76; Layout.preferredHeight: 5; radius: 2.5
            color: theme.track
            Rectangle {
                height: parent.height; radius: parent.radius
                width: parent.width * Math.max(0, Math.min(1, appController.alertProgress / 100.0))
                color: appController.alertIcon === "bolt" ? theme.success : theme.accent
                Behavior on width { enabled: settings.animationsEnabled; NumberAnimation { duration: 110 } }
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
                    font.pixelSize: 10; font.weight: Font.DemiBold; font.family: theme.fontFamily
                }
                MouseArea {
                    anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                    onClicked: appController.triggerAlertButton(modelData.key)
                }
            }
        }

        MouseArea {
            visible: appController.alertButtons.length === 0 && appController.alertTargetPage.length > 0
            width: 18; height: 18
            cursorShape: Qt.PointingHandCursor
            onClicked: {
                appController.openPage(appController.alertTargetPage, false)
                appController.dismissAlert()
            }
            AtollIcon { anchors.centerIn: parent; width: 11; height: 11; name: "chevron-right"; color: theme.textTertiary }
        }
    }

    // Left & Right Collapsed Width Resize Handles
    MouseArea {
        visible: !root.isVertical && root.styleMode !== "Indicator" && !root.alertActive
        anchors.left: parent.left; anchors.top: parent.top; anchors.bottom: parent.bottom
        width: 7; cursorShape: Qt.SizeHorCursor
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
        width: 7; cursorShape: Qt.SizeHorCursor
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
