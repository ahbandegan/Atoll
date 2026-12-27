import QtQuick

// Draws up to 3 nested concentric progress rings (matching BrimDeck quota & battery rings)
Item {
    id: root

    property real outerProgress: 0.0     // 0..1
    property real middleProgress: -1.0   // < 0 hides ring
    property real innerProgress: -1.0    // < 0 hides ring

    property color outerColor: theme.accent
    property color middleColor: theme.success
    property color innerColor: theme.working
    property color trackColor: theme.ringTrack
    property string centerLabel: ""
    property color centerLabelColor: theme.textPrimary
    property real strokeWidth: 2.6

    implicitWidth: 24
    implicitHeight: 24

    onOuterProgressChanged: canvas.requestPaint()
    onMiddleProgressChanged: canvas.requestPaint()
    onInnerProgressChanged: canvas.requestPaint()
    onOuterColorChanged: canvas.requestPaint()
    onMiddleColorChanged: canvas.requestPaint()
    onInnerColorChanged: canvas.requestPaint()
    onTrackColorChanged: canvas.requestPaint()

    Canvas {
        id: canvas
        anchors.fill: parent
        antialiasing: true

        onPaint: {
            const ctx = getContext("2d")
            ctx.reset()
            const cx = width / 2
            const cy = height / 2
            const startAngle = -Math.PI / 2

            function drawRing(radius, progress, color, lineW) {
                if (radius <= 1.5) return
                ctx.lineWidth = lineW
                ctx.lineCap = "round"

                // Track
                ctx.beginPath()
                ctx.strokeStyle = root.trackColor
                ctx.arc(cx, cy, radius, 0, Math.PI * 2)
                ctx.stroke()

                // Active arc
                const clamped = Math.max(0, Math.min(1, progress))
                if (clamped > 0.005) {
                    ctx.beginPath()
                    ctx.strokeStyle = color
                    ctx.arc(cx, cy, radius, startAngle, startAngle + Math.PI * 2 * clamped)
                    ctx.stroke()
                }
            }

            const maxR = Math.min(width, height) / 2 - root.strokeWidth / 2 - 0.5
            drawRing(maxR, root.outerProgress, root.outerColor, root.strokeWidth)

            if (root.middleProgress >= 0) {
                const lw = Math.max(1.8, root.strokeWidth - 0.4)
                drawRing(maxR - root.strokeWidth - 1.4, root.middleProgress, root.middleColor, lw)
            }
            if (root.innerProgress >= 0) {
                const lw = Math.max(1.5, root.strokeWidth - 0.8)
                drawRing(maxR - (root.strokeWidth + 1.4) * 2, root.innerProgress, root.innerColor, lw)
            }
        }
    }

    Text {
        anchors.centerIn: parent
        visible: root.centerLabel.length > 0 && root.middleProgress < 0
        text: root.centerLabel
        color: root.centerLabelColor
        font.pixelSize: Math.max(8, Math.round(root.height * 0.4))
        font.bold: true
    }
}
