import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root

    LayoutMirroring.enabled: false
    LayoutMirroring.childrenInherit: false

    readonly property bool compactHeader: width < 560

    function pageTitle(pageId) {
        switch (pageId) {
        case "ai":        return i18n.s.pageAi
        case "media":     return i18n.s.pageMedia
        case "planner":   return i18n.s.pagePlanner
        case "focus":     return i18n.s.pageFocus
        case "monitor":   return i18n.s.pageMonitor
        case "devices":   return i18n.s.pageDevices
        case "clipboard": return i18n.s.pageClipboard
        case "notices":   return i18n.s.pageNotices
        case "weather":   return i18n.s.pageWeather
        case "translate": return i18n.s.pageTranslate
        case "atena":     return i18n.s.pageAtena
        default:          return pageId
        }
    }

    readonly property var pageFiles: ({
        "ai":        "../pages/AiUsagePage.qml",
        "media":     "../pages/MediaPage.qml",
        "planner":   "../pages/PlannerPage.qml",
        "focus":     "../pages/FocusToolsPage.qml",
        "monitor":   "../pages/SystemMonitorPage.qml",
        "devices":   "../pages/DeviceBatteriesPage.qml",
        "clipboard": "../pages/ClipboardShelfPage.qml",
        "notices":   "../pages/NoticesAgentsPage.qml",
        "weather":   "../pages/WeatherPage.qml",
        "translate": "../pages/TranslatePage.qml",
        "atena":     "../pages/AtenaPage.qml"
    })

    readonly property var visiblePages: {
        const order = settings.pageOrder
        const enabled = settings.enabledPages
        let list = []
        for (let i = 0; i < order.length; ++i) {
            if (enabled.indexOf(order[i]) !== -1 && pageFiles[order[i]])
                list.push(order[i])
        }
        if (list.length === 0) list.push("media")
        return list
    }

    function stepPage(delta) {
        if (appController.settingsOpen) {
            appController.settingsOpen = false
            return
        }
        const pages = visiblePages
        const idx = pages.indexOf(appController.activePageId)
        appController.activePageId = pages[(idx + delta + pages.length) % pages.length]
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: root.compactHeader ? 10 : 14
        anchors.rightMargin: root.compactHeader ? 10 : 14
        anchors.topMargin: 10
        anchors.bottomMargin: 12
        spacing: 8

        // =====================================================================
        // FULLY RESPONSIVE STUDIO TOP NAVIGATION DOCK (never overlaps down to 420px)
        // =====================================================================
        Item {
            id: topHeader
            Layout.fillWidth: true
            Layout.preferredHeight: 32

            // Background Header Drag Handle (double-click snaps back to docked edge!)
            MouseArea {
                anchors.fill: parent
                acceptedButtons: Qt.LeftButton
                cursorShape: appController.draggingIsland ? Qt.ClosedHandCursor : Qt.OpenHandCursor
                property bool dragging: false
                property real px: 0; property real py: 0
                onPressed: (m) => { px = m.x; py = m.y; dragging = false }
                onPositionChanged: (m) => {
                    if (!(m.buttons & Qt.LeftButton)) return
                    if (!dragging && (Math.abs(m.x - px) > 7 || Math.abs(m.y - py) > 7)) {
                        dragging = true
                        appController.beginIslandDrag(Math.round(islandShell.x), Math.round(islandShell.y))
                    }
                    if (dragging)
                        appController.updateIslandDrag(Math.round(islandShell.width), Math.round(islandShell.height))
                }
                onReleased: {
                    if (dragging) {
                        dragging = false
                        appController.endIslandDrag()
                        rootWindow.syncLiveInputMask()
                    }
                }
                onDoubleClicked: {
                    if (settings.customPosition) {
                        appController.resetCustomPosition()
                        rootWindow.syncInputMaskToTarget()
                    }
                }
            }

            RowLayout {
                anchors.fill: parent
                spacing: 8

                readonly property bool canShowCenterClock: root.width >= (switcherRow.implicitWidth + rightControls.implicitWidth + 150)

                // Left Navigation Dock: always gets its full preferredWidth first (all 9 tabs visible!)
                // and only scrolls horizontally if the panel itself is shrunk narrower than the dock + right controls.
                Rectangle {
                    id: switcherDock
                    Layout.preferredHeight: 32
                    Layout.fillWidth: true
                    Layout.minimumWidth: 100
                    Layout.preferredWidth: switcherRow.implicitWidth + 10
                    Layout.maximumWidth: switcherRow.implicitWidth + 10
                    radius: 10
                    color: theme.switchFill
                    border.width: 1
                    border.color: theme.hairline
                    clip: true

                    Flickable {
                        id: dockFlick
                        anchors.fill: parent
                        anchors.margins: 3
                        contentWidth: switcherRow.implicitWidth
                        contentHeight: height
                        clip: true
                        interactive: contentWidth > width + 2
                        boundsBehavior: Flickable.StopAtBounds

                        Row {
                            id: switcherRow
                            height: dockFlick.height
                            spacing: 2

                            Repeater {
                                model: root.visiblePages
                                delegate: Rectangle {
                                    readonly property string pageId: modelData
                                    readonly property bool active: !appController.settingsOpen && appController.activePageId === pageId
                                    readonly property bool showLabel: active && root.width >= 580

                                    height: 26
                                    width: showLabel ? (tabInner.implicitWidth + 16) : 27
                                    radius: 7
                                    color: active
                                           ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.18)
                                           : (tabArea.containsMouse ? theme.hover : "transparent")
                                    border.width: active ? 1 : 0
                                    border.color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.42)

                                    Behavior on width {
                                        enabled: settings.animationsEnabled
                                        NumberAnimation { duration: 140; easing.type: Easing.OutCubic }
                                    }

                                    Row {
                                        id: tabInner
                                        anchors.centerIn: parent
                                        spacing: 5

                                        AtollIcon {
                                            width: 14; height: 14
                                            anchors.verticalCenter: parent.verticalCenter
                                            name: pageId
                                            color: active ? theme.accent : (tabArea.containsMouse ? theme.textPrimary : theme.textSecondary)
                                        }

                                        Text {
                                            visible: showLabel
                                            anchors.verticalCenter: parent.verticalCenter
                                            text: root.pageTitle(pageId)
                                            color: theme.textPrimary
                                            font.pixelSize: 11
                                            font.weight: Font.DemiBold
                                            font.family: theme.persianFontFamily
                                        }
                                    }

                                    Rectangle {
                                        visible: !active && (
                                            (pageId === "media" && typeof mediaModule !== "undefined" && mediaModule && mediaModule.playing) ||
                                            (pageId === "notices" && typeof noticesModule !== "undefined" && noticesModule && (noticesModule.unreadCount > 0 || noticesModule.pendingApprovalCount > 0)) ||
                                            (pageId === "focus" && typeof focusToolsModule !== "undefined" && focusToolsModule && focusToolsModule.hasActiveClock) ||
                                            (pageId === "atena" && typeof atenaModule !== "undefined" && atenaModule && atenaModule.isGenerating)
                                        )
                                        width: 5; height: 5; radius: 2.5
                                        anchors.top: parent.top; anchors.right: parent.right
                                        anchors.topMargin: 3; anchors.rightMargin: 3
                                        color: pageId === "notices" && noticesModule.pendingApprovalCount > 0 ? theme.caution
                                               : (pageId === "media" || pageId === "atena" ? theme.accent : theme.success)
                                    }

                                    MouseArea {
                                        id: tabArea
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: appController.activePageId = pageId
                                    }
                                }
                            }
                        }
                    }
                }

                Item { Layout.fillWidth: true; Layout.preferredWidth: 0; Layout.minimumWidth: 0 }

                // Center Date & Clock Capsule (only shown when all tabs + clock + right controls fit cleanly)
                Rectangle {
                    visible: parent.canShowCenterClock
                    Layout.preferredHeight: 26
                    Layout.preferredWidth: clockTxt.implicitWidth + 16
                    radius: 13
                    color: Qt.rgba(1, 1, 1, theme.isDark ? 0.035 : 0.04)
                    border.width: 1
                    border.color: theme.hairline

                    Text {
                        id: clockTxt
                        anchors.centerIn: parent
                        text: appController.clockDate + "  ·  " + appController.clockTime
                        color: theme.textSecondary
                        font.pixelSize: 11
                        font.weight: Font.Medium
                        font.family: theme.persianFontFamily
                    }
                }

                Item { visible: parent.canShowCenterClock; Layout.fillWidth: true; Layout.preferredWidth: 0; Layout.minimumWidth: 0 }

                // Right Quick Actions Capsule
                Rectangle {
                    id: rightCapsule
                    Layout.preferredHeight: 32
                    Layout.preferredWidth: rightControls.implicitWidth + 8
                    radius: 10
                    color: theme.switchFill
                    border.width: 1
                    border.color: theme.hairline

                    Row {
                        id: rightControls
                        anchors.centerIn: parent
                        spacing: 2

                        // Snap back to Edge button (when custom position is active)
                        Rectangle {
                            visible: settings.customPosition
                            width: 25; height: 25; radius: 7
                            color: snapA.containsMouse ? theme.hover : "transparent"
                            AtollIcon { anchors.centerIn: parent; width: 13; height: 13; name: "snap"; color: theme.accent }
                            MouseArea {
                                id: snapA; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    appController.resetCustomPosition()
                                    rootWindow.syncInputMaskToTarget()
                                }
                            }
                        }

                        // 1-Click Bilingual Language Toggle (EN / فا)
                        Rectangle {
                            width: 28; height: 25; radius: 7
                            color: langA.containsMouse ? theme.hover : theme.fill
                            Text {
                                anchors.centerIn: parent
                                text: i18n.isPersian ? "EN" : "فا"
                                color: theme.textPrimary
                                font.pixelSize: 11; font.weight: Font.DemiBold
                                font.family: theme.persianFontFamily
                            }
                            MouseArea { id: langA; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: i18n.toggleLanguage() }
                        }

                        // Do Not Disturb Toggle
                        Rectangle {
                            width: 25; height: 25; radius: 7
                            color: settings.doNotDisturb ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.22) : (dndA.containsMouse ? theme.hover : "transparent")
                            AtollIcon { anchors.centerIn: parent; width: 13; height: 13; name: "moon"; color: settings.doNotDisturb ? theme.accent : theme.textSecondary }
                            MouseArea { id: dndA; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: settings.doNotDisturb = !settings.doNotDisturb }
                        }

                        // Keep Screen Awake (Caffeine) Toggle
                        Rectangle {
                            visible: !root.compactHeader || solarExtrasModule.keepAwakeActive
                            width: 25; height: 25; radius: 7
                            color: solarExtrasModule.keepAwakeActive ? Qt.rgba(theme.caution.r, theme.caution.g, theme.caution.b, 0.22) : (cafA.containsMouse ? theme.hover : "transparent")
                            AtollIcon { anchors.centerIn: parent; width: 13; height: 13; name: "coffee"; color: solarExtrasModule.keepAwakeActive ? theme.caution : theme.textSecondary }
                            MouseArea { id: cafA; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: solarExtrasModule.toggleKeepAwake() }
                        }

                        // Settings Toggle
                        Rectangle {
                            width: 25; height: 25; radius: 7
                            color: appController.settingsOpen
                                   ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.20)
                                   : (gearArea.containsMouse ? theme.hover : "transparent")
                            AtollIcon {
                                anchors.centerIn: parent; width: 14; height: 14
                                name: "settings"
                                color: appController.settingsOpen ? theme.accent : theme.textSecondary
                            }
                            MouseArea {
                                id: gearArea; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                                onClicked: appController.settingsOpen = !appController.settingsOpen
                            }
                        }

                        // Collapse Chevron
                        Rectangle {
                            width: 25; height: 25; radius: 7
                            color: colArea.containsMouse ? theme.hover : "transparent"
                            AtollIcon { anchors.centerIn: parent; width: 13; height: 13; name: "chevron-up"; color: theme.textTertiary }
                            MouseArea { id: colArea; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: appController.collapse() }
                        }
                    }
                }
            }
        }

        // Subtle Divider Hairline
        Rectangle {
            Layout.fillWidth: true
            height: 1
            color: theme.hairline
        }

        // Lazy Page Loader
        Loader {
            id: pageLoader
            Layout.fillWidth: true
            Layout.fillHeight: true
            active: appController.isExpanded
            source: {
                if (appController.settingsOpen)
                    return Qt.resolvedUrl("../pages/SettingsPage.qml")
                return Qt.resolvedUrl(root.pageFiles[appController.activePageId] || "../pages/MediaPage.qml")
            }
        }
    }
}
