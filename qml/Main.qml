import QtQuick
import QtQuick.Window
import "components"

Window {
    id: rootWindow

    visible: !appController.isHidden
    color: "transparent"
    flags: Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint | Qt.Tool

    readonly property int earSize: 14
    readonly property int sidePad: 20
    readonly property int bottomPad: 18

    // Responsive bounds adapting automatically to any screen size (1360x768 up to 4K)
    readonly property int maxAllowedWidth: Math.max(520, Math.min(1120, Screen.width - 48))
    readonly property int maxAllowedHeight: Math.max(260, Math.min(620, Screen.height - 110))

    readonly property int responsiveExpandedW: Math.min(maxAllowedWidth, Math.max(520, Math.round(settings.expandedWidth * settings.uiScale)))
    readonly property int responsiveExpandedH: Math.min(maxAllowedHeight, Math.max(270, Math.round(settings.expandedHeight * settings.uiScale)))

    width: settings.customPosition ? Screen.desktopAvailableWidth : (maxAllowedWidth + sidePad * 2 + earSize * 2)
    height: settings.customPosition ? Screen.desktopAvailableHeight : Math.min(Screen.height - 64, maxAllowedHeight + bottomPad + 16)

    function targetXFor(w, exp) {
        if (appController.draggingIsland)
            return Math.max(4, Math.min(rootWindow.width - w - 4, appController.liveDragX))
        if (settings.customPosition && settings.customX >= 0) {
            const pad = exp ? 8 : 4
            return Math.max(pad, Math.min(rootWindow.width - w - pad, settings.customX))
        }
        if (settings.edgePlacement === "Left")
            return 8
        if (settings.edgePlacement === "Right")
            return Math.max(0, Math.round(rootWindow.width - w - 8))
        return Math.round((rootWindow.width - w) / 2) + (exp ? 0 : appController.pixelShiftX)
    }

    function targetYFor(h, exp, notch) {
        if (appController.draggingIsland)
            return Math.max(4, Math.min(rootWindow.height - h - 4, appController.liveDragY))
        if (settings.customPosition && settings.customY >= 0) {
            const pad = exp ? 8 : 4
            return Math.max(pad, Math.min(rootWindow.height - h - pad, settings.customY))
        }
        if (settings.edgePlacement === "Bottom" || settings.edgePlacement === "Taskbar")
            return Math.max(0, Math.round(rootWindow.height - h - (settings.edgePlacement === "Taskbar" ? 4 : 10)))
        if (settings.edgePlacement === "Left" || settings.edgePlacement === "Right")
            return Math.max(0, Math.round((rootWindow.height - h) / 2) + (exp ? 0 : appController.pixelShiftY))
        if (notch)
            return 0
        return (exp ? 10 : 8) + (exp ? 0 : appController.pixelShiftY)
    }

    // Sync native X11/Wayland input mask directly from authoritative state (never stale intermediate bindings!)
    function syncInputMaskToTarget() {
        const exp = appController.isExpanded
        const tw = Math.round(exp
            ? rootWindow.responsiveExpandedW
            : Math.min(rootWindow.maxAllowedWidth - 40, collapsedIsland.contentDesiredWidth * settings.uiScale))
        const th = Math.round(exp
            ? rootWindow.responsiveExpandedH
            : Math.min(rootWindow.maxAllowedHeight - 20, collapsedIsland.contentDesiredHeight * settings.uiScale))
        const notch = !settings.customPosition && settings.edgePlacement === "Top"
            && ((exp && settings.collapsedStyle === "Notch") || (!exp && appController.effectiveCollapsedStyle === "Notch"))
        const tx = rootWindow.targetXFor(tw, exp)
        const ty = rootWindow.targetYFor(th, exp, notch)
        const extraX = notch ? rootWindow.earSize : 0
        appController.updateInputRegion(Math.max(0, tx - extraX), Math.max(0, ty), tw + extraX * 2, th)
    }

    Connections {
        target: settings
        function onSettingsChanged() {
            rootWindow.syncInputMaskToTarget()
            Qt.callLater(rootWindow.syncInputMaskToTarget)
        }
    }

    Timer {
        id: settleMaskTimer
        interval: 280
        onTriggered: rootWindow.syncInputMaskToTarget()
    }

    onVisibleChanged: syncInputMaskToTarget()

    property bool dragActive: false
    property bool resizingExpanded: false

    Timer {
        id: collapseTimer
        interval: settings.autoCollapseDelayMs
        onTriggered: {
            if (!appController.isExpanded || appController.keyboardFocused || rootWindow.dragActive || rootWindow.resizingExpanded || appController.draggingIsland)
                return
            // Use physical OS cursor check so child MouseAreas/Flickables NEVER falsely trigger collapse!
            if (appController.isCursorInside(Math.round(islandShell.x), Math.round(islandShell.y),
                                             Math.round(islandShell.width), Math.round(islandShell.height))) {
                collapseTimer.restart()
                return
            }
            appController.collapse()
        }
    }

    Timer {
        id: hoverExpandTimer
        interval: appController.alertActive ? 540 : settings.hoverExpandDelayMs
        onTriggered: {
            if (islandHover.hovered && !appController.isExpanded && settings.expandMode === "Hover" && !appController.effectivePassThrough)
                appController.expand(false)
        }
    }

    // Keyboard navigation when opened via global shortcut
    Item {
        id: keyScope
        anchors.fill: parent
        focus: appController.isExpanded

        Keys.onEscapePressed: appController.collapse()
        Keys.onTabPressed: (event) => {
            expandedPanel.stepPage(event.modifiers & Qt.ShiftModifier ? -1 : 1)
            event.accepted = true
        }
        Keys.onLeftPressed: (event) => {
            if (event.modifiers & Qt.AltModifier) {
                expandedPanel.stepPage(-1)
                event.accepted = true
            }
        }
        Keys.onRightPressed: (event) => {
            if (event.modifiers & Qt.AltModifier) {
                expandedPanel.stepPage(1)
                event.accepted = true
            }
        }
    }

    // 100% GPU-Accelerated Spring-Morphing Dynamic Island Container
    Item {
        id: islandShell

        readonly property bool expanded: appController.isExpanded
        readonly property string styleMode: appController.effectiveCollapsedStyle
        readonly property bool useNotchShape: !settings.customPosition && settings.edgePlacement === "Top"
            && ((expanded && settings.collapsedStyle === "Notch") || (!expanded && styleMode === "Notch"))

        readonly property real targetWidth: expanded
            ? rootWindow.responsiveExpandedW
            : Math.min(rootWindow.maxAllowedWidth - 40, collapsedIsland.contentDesiredWidth * settings.uiScale)
        readonly property real targetHeight: expanded
            ? rootWindow.responsiveExpandedH
            : Math.min(rootWindow.maxAllowedHeight - 20, collapsedIsland.contentDesiredHeight * settings.uiScale)
        readonly property real targetY: rootWindow.targetYFor(targetHeight, expanded, useNotchShape)

        width: targetWidth
        height: targetHeight
        x: rootWindow.targetXFor(width, expanded)
        y: rootWindow.targetYFor(height, expanded, useNotchShape)

        readonly property real cornerRadius: expanded
            ? settings.cornerRadius
            : (styleMode === "Indicator" ? 4
               : (styleMode === "Capsule" ? Math.min(width, height) / 2
                  : Math.min(Math.min(width, height) / 2, Math.max(8, settings.cornerRadius - 4))))

        onExpandedChanged: {
            if (expanded) {
                settleMaskTimer.stop()
                rootWindow.syncInputMaskToTarget()
                Qt.callLater(rootWindow.syncInputMaskToTarget)
            } else {
                settleMaskTimer.restart()
            }
        }
        onTargetWidthChanged: {
            if (expanded) rootWindow.syncInputMaskToTarget()
            else settleMaskTimer.restart()
        }
        onTargetHeightChanged: {
            if (expanded) rootWindow.syncInputMaskToTarget()
            else settleMaskTimer.restart()
        }
        onUseNotchShapeChanged: rootWindow.syncInputMaskToTarget()

        // Smooth GPU-only spring morph (zero CPU Canvas repaint!)
        Behavior on width {
            enabled: settings.animationsEnabled && !rootWindow.resizingExpanded
            NumberAnimation { duration: 240; easing.type: Easing.OutBack; easing.overshoot: 0.7 }
        }
        Behavior on height {
            enabled: settings.animationsEnabled && !rootWindow.resizingExpanded
            NumberAnimation { duration: 240; easing.type: Easing.OutBack; easing.overshoot: 0.6 }
        }

        // Static 14x14 Left Concave Ear (paints ONCE on theme change, never during resize!)
        Canvas {
            id: leftEar
            visible: islandShell.useNotchShape
            x: -rootWindow.earSize
            y: 0
            width: rootWindow.earSize
            height: rootWindow.earSize
            property color col: theme.surfaceTranslucent
            onColChanged: requestPaint()
            onPaint: {
                const ctx = getContext("2d")
                ctx.reset()
                ctx.fillStyle = col
                ctx.beginPath()
                ctx.moveTo(0, 0)
                ctx.lineTo(width, 0)
                ctx.lineTo(width, height)
                ctx.quadraticCurveTo(width, 0, 0, 0)
                ctx.closePath()
                ctx.fill()
            }
        }

        // Static 14x14 Right Concave Ear (paints ONCE on theme change, never during resize!)
        Canvas {
            id: rightEar
            visible: islandShell.useNotchShape
            x: islandShell.width
            y: 0
            width: rootWindow.earSize
            height: rootWindow.earSize
            property color col: theme.surfaceTranslucent
            onColChanged: requestPaint()
            onPaint: {
                const ctx = getContext("2d")
                ctx.reset()
                ctx.fillStyle = col
                ctx.beginPath()
                ctx.moveTo(0, 0)
                ctx.lineTo(width, 0)
                ctx.quadraticCurveTo(0, 0, 0, height)
                ctx.closePath()
                ctx.fill()
            }
        }

        // Pure GPU Body Surface (fast hardware-accelerated rounded rectangle)
        Rectangle {
            id: bodySurface
            anchors.fill: parent
            radius: islandShell.cornerRadius
            color: theme.surfaceTranslucent
            border.width: dragDropArea.containsDrag ? Math.max(1.5, theme.rimWidth) : theme.rimWidth
            border.color: dragDropArea.containsDrag ? theme.accent : theme.rim

            // Flat top bridge when anchored as Notch
            Rectangle {
                visible: islandShell.useNotchShape
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.right: parent.right
                height: Math.min(parent.radius, parent.height / 2)
                color: parent.color
            }
            // Subtle side rims covering the flat top bridge edges
            Rectangle {
                visible: islandShell.useNotchShape && parent.border.width > 0
                anchors.top: parent.top; anchors.left: parent.left
                width: parent.border.width; height: parent.radius
                color: parent.border.color
            }
            Rectangle {
                visible: islandShell.useNotchShape && parent.border.width > 0
                anchors.top: parent.top; anchors.right: parent.right
                width: parent.border.width; height: parent.radius
                color: parent.border.color
            }
        }

        // Content Clip Container
        Item {
            anchors.fill: parent
            clip: true

            HoverHandler {
                id: islandHover
                blocking: false
                onHoveredChanged: {
                    if (hovered) {
                        collapseTimer.stop()
                        if (!appController.isExpanded && settings.expandMode === "Hover" && !appController.effectivePassThrough)
                            hoverExpandTimer.restart()
                    } else {
                        hoverExpandTimer.stop()
                        if (appController.isExpanded && settings.expandMode === "Hover")
                            collapseTimer.restart()
                    }
                }
            }

            // Click collapsed island to expand, OR drag anywhere on screen to reposition freely!
            MouseArea {
                anchors.fill: parent
                visible: !islandShell.expanded && !appController.alertActive
                acceptedButtons: Qt.LeftButton | Qt.RightButton
                cursorShape: appController.draggingIsland ? Qt.ClosedHandCursor : Qt.PointingHandCursor
                z: 5
                property real pressX: 0
                property real pressY: 0
                property bool didDrag: false

                onPressed: (mouse) => {
                    if (mouse.button === Qt.LeftButton) {
                        pressX = mouse.x
                        pressY = mouse.y
                        didDrag = false
                        hoverExpandTimer.stop()
                    }
                }
                onPositionChanged: (mouse) => {
                    if (!(mouse.buttons & Qt.LeftButton))
                        return
                    if (!didDrag && (Math.abs(mouse.x - pressX) > 6 || Math.abs(mouse.y - pressY) > 6)) {
                        didDrag = true
                        hoverExpandTimer.stop()
                        appController.beginIslandDrag(Math.round(islandShell.x), Math.round(islandShell.y))
                    }
                    if (didDrag) {
                        appController.updateIslandDrag(Math.round(islandShell.width), Math.round(islandShell.height))
                    }
                }
                onReleased: (mouse) => {
                    if (didDrag) {
                        didDrag = false
                        appController.endIslandDrag()
                        rootWindow.syncInputMaskToTarget()
                        Qt.callLater(rootWindow.syncInputMaskToTarget)
                        return
                    }
                    if (mouse.button === Qt.RightButton) {
                        appController.openSettings()
                    } else if (appController.alertActive && appController.alertTargetPage.length > 0) {
                        appController.openPage(appController.alertTargetPage, false)
                        appController.dismissAlert()
                    } else {
                        appController.expand(false)
                    }
                }
            }

            // File Drop target across the entire island
            DropArea {
                id: dragDropArea
                anchors.fill: parent
                onEntered: (drag) => {
                    if (drag.hasUrls) {
                        rootWindow.dragActive = true
                        drag.accept(Qt.CopyAction)
                        if (!appController.isExpanded)
                            appController.openPage("clipboard", false)
                    }
                }
                onExited: rootWindow.dragActive = false
                onDropped: (drop) => {
                    rootWindow.dragActive = false
                    if (drop.hasUrls && typeof clipboardModule !== "undefined" && clipboardModule) {
                        clipboardModule.addDroppedUrls(drop.urls)
                        drop.acceptProposedAction()
                    }
                }
            }

            // Collapsed View
            CollapsedIsland {
                id: collapsedIsland
                anchors.fill: parent
                opacity: islandShell.expanded ? 0.0 : 1.0
                visible: opacity > 0.02
                Behavior on opacity {
                    enabled: settings.animationsEnabled
                    NumberAnimation { duration: 120 }
                }
            }

            // Expanded View
            ExpandedPanel {
                id: expandedPanel
                anchors.fill: parent
                opacity: islandShell.expanded ? 1.0 : 0.0
                visible: opacity > 0.02
                Behavior on opacity {
                    enabled: settings.animationsEnabled
                    NumberAnimation { duration: 150 }
                }
            }

            // Expanded Panel Responsive Edge Resize Handles
            MouseArea {
                visible: islandShell.expanded
                anchors.right: parent.right; anchors.top: parent.top; anchors.bottom: parent.bottom; anchors.bottomMargin: 12
                width: 6; cursorShape: Qt.SizeHorCursor
                property real startX: 0; property int startW: 820
                onPressed: (m) => { rootWindow.resizingExpanded = true; startX = mapToGlobal(m.x, m.y).x; startW = settings.expandedWidth }
                onPositionChanged: (m) => {
                    if (!pressed) return
                    settings.expandedWidth = Math.max(520, Math.min(rootWindow.maxAllowedWidth, Math.round(startW + (mapToGlobal(m.x, m.y).x - startX) * 2)))
                }
                onReleased: { rootWindow.resizingExpanded = false; rootWindow.syncInputMaskToTarget() }
            }
            MouseArea {
                visible: islandShell.expanded
                anchors.left: parent.left; anchors.top: parent.top; anchors.bottom: parent.bottom; anchors.bottomMargin: 12
                width: 6; cursorShape: Qt.SizeHorCursor
                property real startX: 0; property int startW: 820
                onPressed: (m) => { rootWindow.resizingExpanded = true; startX = mapToGlobal(m.x, m.y).x; startW = settings.expandedWidth }
                onPositionChanged: (m) => {
                    if (!pressed) return
                    settings.expandedWidth = Math.max(520, Math.min(rootWindow.maxAllowedWidth, Math.round(startW + (startX - mapToGlobal(m.x, m.y).x) * 2)))
                }
                onReleased: { rootWindow.resizingExpanded = false; rootWindow.syncInputMaskToTarget() }
            }
            MouseArea {
                visible: islandShell.expanded
                anchors.bottom: parent.bottom; anchors.left: parent.left; anchors.right: parent.right; anchors.leftMargin: 24; anchors.rightMargin: 24
                height: 6; cursorShape: Qt.SizeVerCursor
                property real startY: 0; property int startH: 316
                onPressed: (m) => { rootWindow.resizingExpanded = true; startY = mapToGlobal(m.x, m.y).y; startH = settings.expandedHeight }
                onPositionChanged: (m) => {
                    if (!pressed) return
                    settings.expandedHeight = Math.max(260, Math.min(rootWindow.maxAllowedHeight, Math.round(startH + (mapToGlobal(m.x, m.y).y - startY))))
                }
                onReleased: { rootWindow.resizingExpanded = false; rootWindow.syncInputMaskToTarget() }
            }
        }
    }

    Component.onCompleted: syncInputMaskToTarget()
}
