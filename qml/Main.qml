import QtQuick
import QtQuick.Window
import "components"

Window {
    id: rootWindow

    title: "Atoll"
    visible: !appController.isHidden
    color: "transparent"
    flags: Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint | Qt.Tool

    readonly property bool isWaylandBackend: typeof platformBackend === "string" && platformBackend.indexOf("Wayland") === 0
    readonly property int earSize: 14

    // Full workarea overlay canvas on X11/Windows (100% click-through outside islandShell via ShapeInput);
    // bounded layer-shell surface on Wayland.
    width: {
        if (!isWaylandBackend)
            return settings.edgePlacement === "Taskbar" ? Screen.width : Screen.desktopAvailableWidth
        return settings.customPosition ? Screen.desktopAvailableWidth : Math.min(Screen.desktopAvailableWidth, maxAllowedWidth + 56)
    }
    height: {
        if (!isWaylandBackend)
            return settings.edgePlacement === "Taskbar" ? Screen.height : Screen.desktopAvailableHeight
        return settings.customPosition ? Screen.desktopAvailableHeight : Math.min(Screen.desktopAvailableHeight, maxAllowedHeight + 36)
    }

    // Responsive bounds adapting cleanly from compact 1360x768 screens up to 4K monitors
    readonly property int maxAllowedWidth: Math.max(420, Math.min(1160, (Screen.desktopAvailableWidth || Screen.width) - 20))
    readonly property int maxAllowedHeight: Math.max(260, Math.min(680, (Screen.desktopAvailableHeight || Screen.height) - 24))

    readonly property int responsiveExpandedW: Math.min(maxAllowedWidth, Math.max(420, Math.round(settings.expandedWidth * settings.uiScale)))
    readonly property int responsiveExpandedH: Math.min(maxAllowedHeight, Math.max(260, Math.round(settings.expandedHeight * settings.uiScale)))

    readonly property bool hasFocusedTextEditor: {
        const item = rootWindow.activeFocusItem
        if (!item) return false
        const str = item.toString()
        return str.indexOf("TextInput") !== -1 || str.indexOf("TextEdit") !== -1 || str.indexOf("TextArea") !== -1
    }

    function isFlushNotch(exp, styleStr) {
        if (settings.customPosition) return false
        return exp ? (settings.collapsedStyle === "Notch") : (styleStr === "Notch")
    }

    function targetXFor(w, exp, styleStr) {
        if (appController.draggingIsland)
            return Math.max(4, Math.min(rootWindow.width - w - 4, appController.liveDragX))
        if (settings.customPosition && settings.customX >= 0) {
            const pad = exp ? 8 : 4
            return Math.max(pad, Math.min(rootWindow.width - w - pad, settings.customX))
        }
        const flush = rootWindow.isFlushNotch(exp, styleStr)
        if (settings.edgePlacement === "Left")
            return flush && !exp ? 0 : (exp ? 8 : (styleStr === "Indicator" ? 3 : 8))
        if (settings.edgePlacement === "Right") {
            const gap = (flush && !exp) ? 0 : (exp ? 8 : (styleStr === "Indicator" ? 3 : 8))
            return Math.max(0, Math.round(rootWindow.width - w - gap))
        }
        return Math.max(4, Math.min(rootWindow.width - w - 4,
               Math.round((rootWindow.width - w) / 2) + (exp ? 0 : appController.pixelShiftX)))
    }

    function targetYFor(h, exp, styleStr) {
        if (appController.draggingIsland)
            return Math.max(4, Math.min(rootWindow.height - h - 4, appController.liveDragY))
        if (settings.customPosition && settings.customY >= 0) {
            const pad = exp ? 8 : 4
            return Math.max(pad, Math.min(rootWindow.height - h - pad, settings.customY))
        }
        const flush = rootWindow.isFlushNotch(exp, styleStr)
        if (settings.edgePlacement === "Bottom" || settings.edgePlacement === "Taskbar") {
            const gap = (flush && !exp) ? 0 : (settings.edgePlacement === "Taskbar" ? 4 : (styleStr === "Indicator" ? 3 : 8))
            return Math.max(0, Math.round(rootWindow.height - h - gap))
        }
        if (settings.edgePlacement === "Left" || settings.edgePlacement === "Right") {
            return Math.max(4, Math.min(rootWindow.height - h - 4,
                   Math.round((rootWindow.height - h) / 2) + (exp ? 0 : appController.pixelShiftY)))
        }
        if (flush)
            return 0
        const topGap = exp ? 10 : (styleStr === "Indicator" ? 3 : 8)
        return topGap + (exp ? 0 : appController.pixelShiftY)
    }

    function syncLiveInputMask() {
        const topNotch = islandShell.useTopNotchEars
        const extraX = topNotch ? rootWindow.earSize : 0
        const rx = Math.max(0, Math.floor(islandShell.x - extraX))
        const ry = Math.max(0, Math.floor(islandShell.y))
        const rw = Math.ceil(islandShell.width + extraX * 2)
        const rh = Math.ceil(islandShell.height)
        appController.updateInputRegion(rx, ry, rw, rh)
    }

    function syncInputMaskToTarget() {
        const exp = appController.isExpanded
        const styleStr = appController.effectiveCollapsedStyle
        const tw = Math.round(exp
            ? rootWindow.responsiveExpandedW
            : Math.min(rootWindow.maxAllowedWidth - 20, collapsedIsland.contentDesiredWidth * settings.uiScale))
        const th = Math.round(exp
            ? rootWindow.responsiveExpandedH
            : Math.min(rootWindow.maxAllowedHeight - 16, collapsedIsland.contentDesiredHeight * settings.uiScale))
        const tx = rootWindow.targetXFor(tw, exp, styleStr)
        const ty = rootWindow.targetYFor(th, exp, styleStr)
        const topNotch = !settings.customPosition && settings.edgePlacement === "Top" && rootWindow.isFlushNotch(exp, styleStr)
        const extraX = topNotch ? rootWindow.earSize : 0
        // Union current live geometry and target geometry during transitions so clicks never miss
        const minX = Math.max(0, Math.floor(Math.min(islandShell.x, tx) - extraX))
        const minY = Math.max(0, Math.floor(Math.min(islandShell.y, ty)))
        const maxX = Math.ceil(Math.max(islandShell.x + islandShell.width, tx + tw) + extraX)
        const maxY = Math.ceil(Math.max(islandShell.y + islandShell.height, ty + th))
        appController.updateInputRegion(minX, minY, Math.max(16, maxX - minX), Math.max(8, maxY - minY))
        settleMaskTimer.restart()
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
        interval: 270
        onTriggered: rootWindow.syncLiveInputMask()
    }

    onVisibleChanged: syncInputMaskToTarget()
    onWidthChanged: Qt.callLater(syncInputMaskToTarget)
    onHeightChanged: Qt.callLater(syncInputMaskToTarget)

    property bool dragActive: false
    property bool resizingExpanded: false

    Timer {
        id: collapseTimer
        interval: settings.autoCollapseDelayMs
        onTriggered: {
            if (!appController.isExpanded
                || appController.keyboardFocused
                || appController.dialogOpen
                || rootWindow.hasFocusedTextEditor
                || rootWindow.dragActive
                || rootWindow.resizingExpanded
                || appController.draggingIsland) {
                return
            }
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

    Item {
        id: keyScope
        anchors.fill: parent
        focus: appController.isExpanded && !rootWindow.hasFocusedTextEditor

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

    // =========================================================================
    // 100% GPU-Accelerated Spring-Morphing Dynamic Island Container
    // =========================================================================
    Item {
        id: islandShell

        readonly property bool expanded: appController.isExpanded
        readonly property string styleMode: appController.effectiveCollapsedStyle
        readonly property bool flushNotch: rootWindow.isFlushNotch(expanded, styleMode)
        readonly property bool useTopNotchEars: flushNotch && settings.edgePlacement === "Top"
        readonly property bool flushBottomNotch: flushNotch && !expanded && (settings.edgePlacement === "Bottom" || settings.edgePlacement === "Taskbar")
        readonly property bool flushLeftNotch: flushNotch && !expanded && settings.edgePlacement === "Left"
        readonly property bool flushRightNotch: flushNotch && !expanded && settings.edgePlacement === "Right"

        readonly property real targetWidth: expanded
            ? rootWindow.responsiveExpandedW
            : Math.min(rootWindow.maxAllowedWidth - 20, collapsedIsland.contentDesiredWidth * settings.uiScale)
        readonly property real targetHeight: expanded
            ? rootWindow.responsiveExpandedH
            : Math.min(rootWindow.maxAllowedHeight - 16, collapsedIsland.contentDesiredHeight * settings.uiScale)

        width: targetWidth
        height: targetHeight
        x: rootWindow.targetXFor(width, expanded, styleMode)
        y: rootWindow.targetYFor(height, expanded, styleMode)

        readonly property real cornerRadius: expanded
            ? Math.max(12, settings.cornerRadius)
            : (styleMode === "Indicator" ? 3
               : (styleMode === "Capsule" ? Math.min(width, height) / 2
                  : Math.min(Math.min(width, height) / 2, Math.max(10, settings.cornerRadius - 2))))

        onExpandedChanged: {
            rootWindow.syncInputMaskToTarget()
            Qt.callLater(rootWindow.syncInputMaskToTarget)
        }
        onStyleModeChanged: {
            rootWindow.syncInputMaskToTarget()
            Qt.callLater(rootWindow.syncInputMaskToTarget)
        }
        onTargetWidthChanged: rootWindow.syncInputMaskToTarget()
        onTargetHeightChanged: rootWindow.syncInputMaskToTarget()
        onUseTopNotchEarsChanged: rootWindow.syncInputMaskToTarget()

        Behavior on width {
            enabled: settings.animationsEnabled && !rootWindow.resizingExpanded
            NumberAnimation { duration: 220; easing.type: Easing.OutBack; easing.overshoot: 0.45 }
        }
        Behavior on height {
            enabled: settings.animationsEnabled && !rootWindow.resizingExpanded
            NumberAnimation { duration: 220; easing.type: Easing.OutBack; easing.overshoot: 0.4 }
        }
        Behavior on y {
            enabled: settings.animationsEnabled && !appController.draggingIsland && !rootWindow.resizingExpanded
            NumberAnimation { duration: 200; easing.type: Easing.OutCubic }
        }

        // Left & Right Top-Notch Concave Shoulder Ears
        Canvas {
            id: leftEar
            visible: islandShell.useTopNotchEars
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

        Canvas {
            id: rightEar
            visible: islandShell.useTopNotchEars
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

        // Soft Ambient Drop Aura behind Expanded Panel
        Rectangle {
            visible: islandShell.expanded && !islandShell.useTopNotchEars
            anchors.fill: parent
            anchors.margins: -2
            radius: islandShell.cornerRadius + 2
            color: "transparent"
            border.width: 2
            border.color: Qt.rgba(0, 0, 0, theme.isDark ? 0.35 : 0.12)
        }

        // Pure GPU Body Surface with Specular Inner Glass Rim
        Rectangle {
            id: bodySurface
            anchors.fill: parent
            radius: islandShell.cornerRadius
            color: theme.surfaceTranslucent
            border.width: dragDropArea.containsDrag ? Math.max(1.5, theme.rimWidth) : theme.rimWidth
            border.color: dragDropArea.containsDrag ? theme.accent : theme.rim

            // Subtle inner 1px specular highlight for tactile glass depth
            Rectangle {
                visible: theme.isDark && !islandShell.useTopNotchEars && parent.height > 20
                anchors.fill: parent
                anchors.margins: 1
                radius: Math.max(2, parent.radius - 1)
                color: "transparent"
                border.width: 1
                border.color: Qt.rgba(1, 1, 1, 0.045)
            }

            // Flat edge bridges when anchored as Notch on Top / Bottom / Left / Right
            Rectangle {
                visible: islandShell.useTopNotchEars
                anchors.top: parent.top; anchors.left: parent.left; anchors.right: parent.right
                height: Math.min(parent.radius, parent.height / 2)
                color: parent.color
            }
            Rectangle {
                visible: islandShell.flushBottomNotch
                anchors.bottom: parent.bottom; anchors.left: parent.left; anchors.right: parent.right
                height: Math.min(parent.radius, parent.height / 2)
                color: parent.color
            }
            Rectangle {
                visible: islandShell.flushLeftNotch
                anchors.left: parent.left; anchors.top: parent.top; anchors.bottom: parent.bottom
                width: Math.min(parent.radius, parent.width / 2)
                color: parent.color
            }
            Rectangle {
                visible: islandShell.flushRightNotch
                anchors.right: parent.right; anchors.top: parent.top; anchors.bottom: parent.bottom
                width: Math.min(parent.radius, parent.width / 2)
                color: parent.color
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

            // Collapsed Island Click / Middle-Click PlayPause / Drag Reposition
            MouseArea {
                anchors.fill: parent
                visible: !islandShell.expanded && !appController.alertActive
                acceptedButtons: Qt.LeftButton | Qt.RightButton | Qt.MiddleButton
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
                    if (!didDrag && (Math.abs(mouse.x - pressX) > 14 || Math.abs(mouse.y - pressY) > 14)) {
                        didDrag = true
                        hoverExpandTimer.stop()
                        appController.beginIslandDrag(Math.round(islandShell.x), Math.round(islandShell.y))
                    }
                    if (didDrag)
                        appController.updateIslandDrag(Math.round(islandShell.width), Math.round(islandShell.height))
                }
                onReleased: (mouse) => {
                    if (didDrag) {
                        didDrag = false
                        appController.endIslandDrag()
                        rootWindow.syncLiveInputMask()
                        return
                    }
                    if (mouse.button === Qt.MiddleButton) {
                        if (typeof mediaModule !== "undefined" && mediaModule && mediaModule.hasActivePlayer)
                            mediaModule.playPause()
                    } else if (mouse.button === Qt.RightButton) {
                        appController.openSettings()
                    } else {
                        appController.expand(false)
                    }
                }
                onWheel: (wheel) => {
                    if (typeof mediaModule !== "undefined" && mediaModule && mediaModule.hasActivePlayer) {
                        mediaModule.adjustVolume(wheel.angleDelta.y > 0 ? 0.05 : -0.05)
                        wheel.accepted = true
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
                    if (drop.hasUrls) {
                        if (appController.isExpanded && !appController.settingsOpen
                            && appController.activePageId === "atena"
                            && typeof atenaModule !== "undefined" && atenaModule) {
                            atenaModule.attachmentManager.addFiles(drop.urls)
                            drop.acceptProposedAction()
                            return
                        }
                        if (typeof clipboardModule !== "undefined" && clipboardModule) {
                            clipboardModule.addDroppedUrls(drop.urls)
                            drop.acceptProposedAction()
                        }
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

            // =================================================================
            // EDGE-AWARE 1:1 RESPONSIVE RESIZE HANDLES (Sides + Top/Bottom + Corners)
            // =================================================================
            readonly property bool horizCentered: !settings.customPosition
                && settings.edgePlacement !== "Left" && settings.edgePlacement !== "Right"
            readonly property bool vertCentered: !settings.customPosition
                && (settings.edgePlacement === "Left" || settings.edgePlacement === "Right")
            readonly property bool bottomAnchored: !settings.customPosition
                && (settings.edgePlacement === "Bottom" || settings.edgePlacement === "Taskbar")

            // Right Edge Resize
            MouseArea {
                visible: islandShell.expanded && (settings.customPosition || settings.edgePlacement !== "Right")
                anchors.right: parent.right; anchors.top: parent.top; anchors.bottom: parent.bottom
                anchors.topMargin: 14; anchors.bottomMargin: 14
                width: 7; z: 12; cursorShape: Qt.SizeHorCursor
                property real startX: 0; property int startW: 760
                onPressed: (m) => { rootWindow.resizingExpanded = true; startX = mapToGlobal(m.x, m.y).x; startW = settings.expandedWidth }
                onPositionChanged: (m) => {
                    if (!pressed) return
                    const mult = parent.horizCentered ? 2 : 1
                    const dx = (mapToGlobal(m.x, m.y).x - startX) * mult / Math.max(0.5, settings.uiScale)
                    settings.expandedWidth = Math.max(420, Math.min(rootWindow.maxAllowedWidth, Math.round(startW + dx)))
                    rootWindow.syncLiveInputMask()
                }
                onReleased: { rootWindow.resizingExpanded = false; rootWindow.syncLiveInputMask() }
            }

            // Left Edge Resize
            MouseArea {
                visible: islandShell.expanded && (settings.customPosition || settings.edgePlacement !== "Left")
                anchors.left: parent.left; anchors.top: parent.top; anchors.bottom: parent.bottom
                anchors.topMargin: 14; anchors.bottomMargin: 14
                width: 7; z: 12; cursorShape: Qt.SizeHorCursor
                property real startX: 0; property int startW: 760
                onPressed: (m) => { rootWindow.resizingExpanded = true; startX = mapToGlobal(m.x, m.y).x; startW = settings.expandedWidth }
                onPositionChanged: (m) => {
                    if (!pressed) return
                    const mult = parent.horizCentered ? 2 : 1
                    const dx = (startX - mapToGlobal(m.x, m.y).x) * mult / Math.max(0.5, settings.uiScale)
                    settings.expandedWidth = Math.max(420, Math.min(rootWindow.maxAllowedWidth, Math.round(startW + dx)))
                    rootWindow.syncLiveInputMask()
                }
                onReleased: { rootWindow.resizingExpanded = false; rootWindow.syncLiveInputMask() }
            }

            // Bottom Edge Resize
            MouseArea {
                visible: islandShell.expanded && !parent.bottomAnchored
                anchors.bottom: parent.bottom; anchors.left: parent.left; anchors.right: parent.right
                anchors.leftMargin: 16; anchors.rightMargin: 16
                height: 7; z: 12; cursorShape: Qt.SizeVerCursor
                property real startY: 0; property int startH: 380
                onPressed: (m) => { rootWindow.resizingExpanded = true; startY = mapToGlobal(m.x, m.y).y; startH = settings.expandedHeight }
                onPositionChanged: (m) => {
                    if (!pressed) return
                    const mult = parent.vertCentered ? 2 : 1
                    const dy = (mapToGlobal(m.x, m.y).y - startY) * mult / Math.max(0.5, settings.uiScale)
                    settings.expandedHeight = Math.max(260, Math.min(rootWindow.maxAllowedHeight, Math.round(startH + dy)))
                    rootWindow.syncLiveInputMask()
                }
                onReleased: { rootWindow.resizingExpanded = false; rootWindow.syncLiveInputMask() }
            }

            // Top Edge Resize (for Bottom / Taskbar / Left / Right / Custom placement)
            MouseArea {
                visible: islandShell.expanded && (parent.bottomAnchored || parent.vertCentered)
                anchors.top: parent.top; anchors.left: parent.left; anchors.right: parent.right
                anchors.leftMargin: 16; anchors.rightMargin: 16
                height: 6; z: 12; cursorShape: Qt.SizeVerCursor
                property real startY: 0; property int startH: 380
                onPressed: (m) => { rootWindow.resizingExpanded = true; startY = mapToGlobal(m.x, m.y).y; startH = settings.expandedHeight }
                onPositionChanged: (m) => {
                    if (!pressed) return
                    const mult = parent.vertCentered ? 2 : 1
                    const dy = (startY - mapToGlobal(m.x, m.y).y) * mult / Math.max(0.5, settings.uiScale)
                    settings.expandedHeight = Math.max(260, Math.min(rootWindow.maxAllowedHeight, Math.round(startH + dy)))
                    rootWindow.syncLiveInputMask()
                }
                onReleased: { rootWindow.resizingExpanded = false; rootWindow.syncLiveInputMask() }
            }

            // Bottom-Left Corner Grip (ideal when docked on Right or Top!)
            MouseArea {
                visible: islandShell.expanded && !parent.bottomAnchored && (settings.customPosition || settings.edgePlacement !== "Left")
                anchors.left: parent.left; anchors.bottom: parent.bottom
                width: 15; height: 15; z: 14; cursorShape: Qt.SizeBDiagCursor
                property real sx: 0; property real sy: 0; property int sw: 760; property int sh: 380
                onPressed: (m) => {
                    rootWindow.resizingExpanded = true
                    const g = mapToGlobal(m.x, m.y)
                    sx = g.x; sy = g.y; sw = settings.expandedWidth; sh = settings.expandedHeight
                }
                onPositionChanged: (m) => {
                    if (!pressed) return
                    const g = mapToGlobal(m.x, m.y)
                    const mx = parent.horizCentered ? 2 : 1
                    const my = parent.vertCentered ? 2 : 1
                    settings.expandedWidth = Math.max(420, Math.min(rootWindow.maxAllowedWidth, Math.round(sw + (sx - g.x) * mx / Math.max(0.5, settings.uiScale))))
                    settings.expandedHeight = Math.max(260, Math.min(rootWindow.maxAllowedHeight, Math.round(sh + (g.y - sy) * my / Math.max(0.5, settings.uiScale))))
                    rootWindow.syncLiveInputMask()
                }
                onReleased: { rootWindow.resizingExpanded = false; rootWindow.syncLiveInputMask() }
            }

            // Bottom-Right Corner Grip (ideal when docked on Left or Top or Custom!)
            MouseArea {
                visible: islandShell.expanded && !parent.bottomAnchored && (settings.customPosition || settings.edgePlacement !== "Right")
                anchors.right: parent.right; anchors.bottom: parent.bottom
                width: 15; height: 15; z: 14; cursorShape: Qt.SizeFDiagCursor
                property real sx: 0; property real sy: 0; property int sw: 760; property int sh: 380
                onPressed: (m) => {
                    rootWindow.resizingExpanded = true
                    const g = mapToGlobal(m.x, m.y)
                    sx = g.x; sy = g.y; sw = settings.expandedWidth; sh = settings.expandedHeight
                }
                onPositionChanged: (m) => {
                    if (!pressed) return
                    const g = mapToGlobal(m.x, m.y)
                    const mx = parent.horizCentered ? 2 : 1
                    const my = parent.vertCentered ? 2 : 1
                    settings.expandedWidth = Math.max(420, Math.min(rootWindow.maxAllowedWidth, Math.round(sw + (g.x - sx) * mx / Math.max(0.5, settings.uiScale))))
                    settings.expandedHeight = Math.max(260, Math.min(rootWindow.maxAllowedHeight, Math.round(sh + (g.y - sy) * my / Math.max(0.5, settings.uiScale))))
                    rootWindow.syncLiveInputMask()
                }
                onReleased: { rootWindow.resizingExpanded = false; rootWindow.syncLiveInputMask() }
            }
        }
    }

    Component.onCompleted: {
        syncInputMaskToTarget()
        Qt.callLater(syncInputMaskToTarget)
    }
}
