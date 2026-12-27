import QtQuick

// Smooth antialiased area/line sparkline (matching BrimDeck / ftop live graphs)
Canvas {
    id: root
    property var values: []
    property real maxValue: 100
    property color lineColor: theme.accent
    property real fillOpacity: 0.16

    implicitWidth: 110
    implicitHeight: 20

    onValuesChanged: requestPaint()
    onLineColorChanged: requestPaint()
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()

    onPaint: {
        const ctx = getContext("2d")
        ctx.reset()
        const pts = root.values
        if (!pts || pts.length < 2) {
            // Subtle baseline
            ctx.strokeStyle = Qt.rgba(root.lineColor.r, root.lineColor.g, root.lineColor.b, 0.25)
            ctx.lineWidth = 1
            ctx.beginPath()
            ctx.moveTo(0, height - 2)
            ctx.lineTo(width, height - 2)
            ctx.stroke()
            return
        }

        let hi = root.maxValue
        if (hi <= 0) {
            hi = 1
            for (let i = 0; i < pts.length; ++i)
                if (pts[i] > hi) hi = pts[i]
        }

        const stepX = width / Math.max(1, pts.length - 1)
        const padY = 2
        const usableH = Math.max(2, height - padY * 2)

        ctx.beginPath()
        for (let i = 0; i < pts.length; ++i) {
            const x = i * stepX
            const y = height - padY - Math.max(0, Math.min(1, pts[i] / hi)) * usableH
            if (i === 0) ctx.moveTo(x, y)
            else ctx.lineTo(x, y)
        }

        // Fill gradient under curve
        ctx.save()
        ctx.lineTo(width, height)
        ctx.lineTo(0, height)
        ctx.closePath()
        const grad = ctx.createLinearGradient(0, 0, 0, height)
        grad.addColorStop(0, Qt.rgba(root.lineColor.r, root.lineColor.g, root.lineColor.b, root.fillOpacity))
        grad.addColorStop(1, Qt.rgba(root.lineColor.r, root.lineColor.g, root.lineColor.b, 0.0))
        ctx.fillStyle = grad
        ctx.fill()
        ctx.restore()

        // Crisp stroke
        ctx.strokeStyle = root.lineColor
        ctx.lineWidth = 1.5
        ctx.lineJoin = "round"
        ctx.stroke()
    }
}
