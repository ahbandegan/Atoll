import QtQuick

// Custom GPU-accelerated slider & media scrub bar — immune to RTL mirroring coordinate bugs
Item {
    id: root

    LayoutMirroring.enabled: false
    LayoutMirroring.childrenInherit: false

    property real from: 0.0
    property real to: 1.0
    property real value: 0.0
    property real stepSize: 0.0
    property bool liveUpdate: true
    property bool interactive: true
    property bool wheelEnabled: false
    property real wheelStep: (to - from) * 0.05
    property color accentColor: theme.accent
    property color trackColor: theme.seekRail
    property real railHeight: 4.5
    property real activeRailHeight: 6.5
    property bool alwaysShowThumb: false

    readonly property bool dragging: dragArea.pressed
    property real dragValue: value

    signal moved(real newValue)

    implicitWidth: 140
    implicitHeight: 20

    readonly property real effectiveValue: dragging ? dragValue : value
    readonly property real ratio: {
        const span = to - from
        if (span <= 0) return 0
        return Math.max(0.0, Math.min(1.0, (effectiveValue - from) / span))
    }

    function snapValue(raw) {
        let v = Math.max(from, Math.min(to, raw))
        if (stepSize > 0)
            v = from + Math.round((v - from) / stepSize) * stepSize
        return Math.max(from, Math.min(to, v))
    }

    function valueAtX(px) {
        if (width <= 0) return from
        const r = Math.max(0.0, Math.min(1.0, px / width))
        return snapValue(from + r * (to - from))
    }

    // Track background
    Rectangle {
        id: rail
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        height: (dragArea.containsMouse || root.dragging) ? root.activeRailHeight : root.railHeight
        radius: height / 2
        color: root.trackColor

        Behavior on height {
            enabled: settings.animationsEnabled
            NumberAnimation { duration: 110; easing.type: Easing.OutCubic }
        }

        // Filled progress bar
        Rectangle {
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            width: Math.max(height, parent.width * root.ratio)
            visible: root.ratio > 0.002
            radius: parent.radius
            color: root.accentColor
        }
    }

    // Tactile glowing thumb
    Rectangle {
        id: thumb
        readonly property bool shown: root.interactive && (root.alwaysShowThumb || dragArea.containsMouse || root.dragging)
        width: root.dragging ? 14 : (shown ? 12 : 0)
        height: width
        radius: width / 2
        anchors.verticalCenter: parent.verticalCenter
        x: Math.max(0, Math.min(root.width - width, root.width * root.ratio - width / 2))
        color: "#FFFFFF"
        border.width: 2.5
        border.color: root.accentColor
        opacity: shown ? 1.0 : 0.0

        Behavior on width {
            enabled: settings.animationsEnabled
            NumberAnimation { duration: 110; easing.type: Easing.OutCubic }
        }
        Behavior on opacity {
            enabled: settings.animationsEnabled
            NumberAnimation { duration: 110 }
        }
    }

    MouseArea {
        id: dragArea
        anchors.fill: parent
        anchors.topMargin: -4
        anchors.bottomMargin: -4
        enabled: root.interactive
        hoverEnabled: true
        cursorShape: root.interactive ? Qt.PointingHandCursor : Qt.ArrowCursor

        onPressed: (mouse) => {
            root.dragValue = root.valueAtX(mouse.x)
            if (root.liveUpdate)
                root.moved(root.dragValue)
        }
        onPositionChanged: (mouse) => {
            if (!pressed) return
            root.dragValue = root.valueAtX(mouse.x)
            if (root.liveUpdate)
                root.moved(root.dragValue)
        }
        onReleased: (mouse) => {
            const finalVal = root.valueAtX(mouse.x)
            root.dragValue = finalVal
            root.moved(finalVal)
        }
        onWheel: (wheel) => {
            if (!root.wheelEnabled || !root.interactive) {
                wheel.accepted = false
                return
            }
            const dir = wheel.angleDelta.y > 0 ? 1 : -1
            const step = root.stepSize > 0 ? root.stepSize : root.wheelStep
            const nextVal = root.snapValue(root.value + dir * step)
            root.moved(nextVal)
            wheel.accepted = true
        }
    }
}
