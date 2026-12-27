import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root

    readonly property var pageTitles: ({
        "ai":        "AI Usage",
        "media":     "Music",
        "monitor":   "System Monitor",
        "devices":   "Device Batteries",
        "clipboard": "Clipboard & File Transfer",
        "notices":   "Notices & Agents",
        "planner":   "Planner",
        "weather":   "Weather"
    })

    readonly property var pageFiles: ({
        "ai":        "../pages/AiUsagePage.qml",
        "media":     "../pages/MediaPage.qml",
        "monitor":   "../pages/SystemMonitorPage.qml",
        "devices":   "../pages/DeviceBatteriesPage.qml",
        "clipboard": "../pages/ClipboardShelfPage.qml",
        "notices":   "../pages/NoticesAgentsPage.qml",
        "planner":   "../pages/PlannerPage.qml",
        "weather":   "../pages/WeatherPage.qml"
    })

    readonly property var visiblePages: {
        const order = settings.pageOrder
        const enabled = settings.enabledPages
        let list = []
        for (let i = 0; i < order.length; ++i) {
            if (enabled.indexOf(order[i]) !== -1 && pageTitles[order[i]])
                list.push(order[i])
        }
        if (list.length === 0) list.push("ai")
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
        anchors.leftMargin: 18
        anchors.rightMargin: 18
        anchors.topMargin: 12
        anchors.bottomMargin: 14
        spacing: 12

        // Top Bar: Icon-Only Segmented Pill | Centered Clock (Drag handle!) | Minimal Right Actions
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: 32

            // Drag handle across the top header bar to move the panel freely anywhere on screen
            MouseArea {
                anchors.fill: parent
                acceptedButtons: Qt.LeftButton
                cursorShape: appController.draggingIsland ? Qt.ClosedHandCursor : Qt.OpenHandCursor
                property bool dragging: false
                property real px: 0; property real py: 0
                onPressed: (m) => { px = m.x; py = m.y; dragging = false }
                onPositionChanged: (m) => {
                    if (!(m.buttons & Qt.LeftButton)) return
                    if (!dragging && (Math.abs(m.x - px) > 5 || Math.abs(m.y - py) > 5)) {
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
                        rootWindow.syncInputMaskToTarget()
                        Qt.callLater(rootWindow.syncInputMaskToTarget)
                    }
                }
            }

            Rectangle {
                id: switcherPill
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                height: 32
                width: switcherRow.implicitWidth + 6
                radius: 10
                color: theme.switchFill
                border.width: 1
                border.color: theme.hairline

                Row {
                    id: switcherRow
                    anchors.centerIn: parent
                    spacing: 2

                    Repeater {
                        model: root.visiblePages
                        delegate: Rectangle {
                            readonly property string pageId: modelData
                            readonly property bool active: !appController.settingsOpen && appController.activePageId === pageId
                            width: 30; height: 26
                            radius: 7
                            color: active ? theme.fillSelected : (tabArea.containsMouse ? theme.hover : "transparent")

                            AtollIcon {
                                anchors.centerIn: parent
                                width: 15; height: 15
                                name: pageId
                                color: active ? theme.textPrimary : (tabArea.containsMouse ? theme.textPrimary : theme.textSecondary)
                            }

                            Rectangle {
                                visible: pageId === "notices" && typeof noticesModule !== "undefined" && noticesModule
                                         && (noticesModule.unreadCount > 0 || noticesModule.pendingApprovalCount > 0)
                                width: 6; height: 6; radius: 3
                                anchors.top: parent.top; anchors.right: parent.right
                                anchors.topMargin: 3; anchors.rightMargin: 4
                                color: (typeof noticesModule !== "undefined" && noticesModule && noticesModule.pendingApprovalCount > 0) ? theme.caution : theme.accent
                            }

                            ToolTip.visible: tabArea.containsMouse
                            ToolTip.delay: 400
                            ToolTip.text: root.pageTitles[pageId] || pageId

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

            // Centered Clock
            Text {
                anchors.centerIn: parent
                visible: parent.width > (switcherPill.width + rightControls.width + 80)
                text: appController.clockTime
                color: theme.textSecondary
                font.pixelSize: 12
                font.weight: Font.Medium
                font.family: theme.fontFamily
            }

            // Right Minimal Actions
            Row {
                id: rightControls
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                spacing: 6

                Rectangle {
                    visible: !appController.settingsOpen && (appController.activePageId === "ai" || appController.activePageId === "weather" || appController.activePageId === "devices")
                    width: 28; height: 28; radius: 14
                    color: refArea.containsMouse ? theme.hover : "transparent"
                    border.width: 1; border.color: refArea.containsMouse ? theme.outline : theme.hairline
                    AtollIcon { anchors.centerIn: parent; width: 14; height: 14; name: "refresh"; color: theme.textSecondary }
                    MouseArea {
                        id: refArea; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            if (appController.activePageId === "ai") aiUsageModule.refreshAll()
                            else if (appController.activePageId === "weather") weatherModule.refresh()
                            else if (appController.activePageId === "devices") devicesModule.refreshNow()
                        }
                    }
                }

                Rectangle {
                    width: 28; height: 28; radius: 14
                    color: appController.settingsOpen ? theme.fillSelected : (gearArea.containsMouse ? theme.hover : "transparent")
                    border.width: appController.settingsOpen ? 1 : 0
                    border.color: theme.outline
                    AtollIcon {
                        anchors.centerIn: parent; width: 15; height: 15
                        name: "settings"
                        color: appController.settingsOpen ? theme.accent : theme.textSecondary
                    }
                    ToolTip.visible: gearArea.containsMouse
                    ToolTip.delay: 400
                    ToolTip.text: "Settings"
                    MouseArea {
                        id: gearArea; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                        onClicked: appController.settingsOpen = !appController.settingsOpen
                    }
                }

                Rectangle {
                    width: 28; height: 28; radius: 14
                    color: colArea.containsMouse ? theme.hover : "transparent"
                    AtollIcon { anchors.centerIn: parent; width: 14; height: 14; name: "chevron-up"; color: theme.textTertiary }
                    MouseArea { id: colArea; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: appController.collapse() }
                }
            }
        }

        // Lazy Page Loader — ONLY instantiates the active page while expanded (massive RAM & CPU savings!)
        Loader {
            id: pageLoader
            Layout.fillWidth: true
            Layout.fillHeight: true
            active: appController.isExpanded
            source: {
                if (appController.settingsOpen)
                    return Qt.resolvedUrl("../pages/SettingsPage.qml")
                return Qt.resolvedUrl(root.pageFiles[appController.activePageId] || "../pages/AiUsagePage.qml")
            }
        }
    }
}
