import QtQuick

// Crisp, pixel-aligned vector icon library (Lucide / SF Symbols style) — replaces raw emoji/Unicode
Canvas {
    id: root
    property string name: ""
    property color color: theme.textPrimary
    property real strokeWidth: 1.6
    property bool filled: false

    implicitWidth: 16
    implicitHeight: 16

    onNameChanged: requestPaint()
    onColorChanged: requestPaint()
    onFilledChanged: requestPaint()
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()

    onPaint: {
        const ctx = getContext("2d")
        ctx.reset()
        ctx.save()
        const s = Math.min(width, height) / 24.0
        ctx.translate((width - 24 * s) / 2, (height - 24 * s) / 2)
        ctx.scale(s, s)
        ctx.strokeStyle = root.color
        ctx.fillStyle = root.color
        ctx.lineWidth = root.strokeWidth / s * (16 / 24) * 1.35
        ctx.lineCap = "round"
        ctx.lineJoin = "round"

        function rrect(x, y, w, h, r) {
            ctx.beginPath()
            ctx.moveTo(x + r, y)
            ctx.lineTo(x + w - r, y)
            ctx.quadraticCurveTo(x + w, y, x + w, y + r)
            ctx.lineTo(x + w, y + h - r)
            ctx.quadraticCurveTo(x + w, y + h, x + w - r, y + h)
            ctx.lineTo(x + r, y + h)
            ctx.quadraticCurveTo(x, y + h, x, y + h - r)
            ctx.lineTo(x, y + r)
            ctx.quadraticCurveTo(x, y, x + r, y)
            ctx.closePath()
        }

        switch (root.name) {
        case "ai": // Rising bar chart + trend line
            ctx.beginPath()
            ctx.moveTo(4, 20); ctx.lineTo(4, 14)
            ctx.moveTo(9.5, 20); ctx.lineTo(9.5, 10)
            ctx.moveTo(15, 20); ctx.lineTo(15, 12)
            ctx.moveTo(20, 20); ctx.lineTo(20, 6)
            ctx.moveTo(3, 11); ctx.lineTo(9.5, 6); ctx.lineTo(14.5, 9); ctx.lineTo(20.5, 3.5)
            ctx.stroke()
            break
        case "media": // Beamed eighth notes
            ctx.beginPath()
            ctx.moveTo(9, 18); ctx.lineTo(9, 6); ctx.lineTo(20, 4); ctx.lineTo(20, 16)
            ctx.stroke()
            ctx.beginPath(); ctx.arc(6.5, 18, 2.5, 0, Math.PI * 2); ctx.stroke()
            ctx.beginPath(); ctx.arc(17.5, 16, 2.5, 0, Math.PI * 2); ctx.stroke()
            break
        case "monitor": // ECG pulse wave
            ctx.beginPath()
            ctx.moveTo(2, 12); ctx.lineTo(6.5, 12); ctx.lineTo(9.5, 4.5)
            ctx.lineTo(14.5, 19.5); ctx.lineTo(17.5, 12); ctx.lineTo(22, 12)
            ctx.stroke()
            break
        case "clipboard": // Clipboard
            rrect(5, 4, 14, 17, 2.5); ctx.stroke()
            rrect(9, 2, 6, 4, 1.2); ctx.fillStyle = theme.surface; ctx.fill(); ctx.stroke()
            ctx.beginPath()
            ctx.moveTo(9, 11); ctx.lineTo(15, 11)
            ctx.moveTo(9, 15); ctx.lineTo(13, 15)
            ctx.stroke()
            break
        case "devices": // Horizontal battery
            rrect(2.5, 6.5, 16.5, 11, 2.5); ctx.stroke()
            ctx.beginPath(); ctx.moveTo(21.5, 10); ctx.lineTo(21.5, 14); ctx.stroke()
            rrect(5.5, 9.5, 7, 5, 1); ctx.fill()
            break
        case "weather": // Sun + Cloud
            ctx.beginPath(); ctx.arc(15.5, 8.5, 3.2, 0, Math.PI * 2); ctx.stroke()
            ctx.beginPath()
            ctx.moveTo(15.5, 2.5); ctx.lineTo(15.5, 3.8)
            ctx.moveTo(20.5, 8.5); ctx.lineTo(21.8, 8.5)
            ctx.moveTo(19, 5); ctx.lineTo(20, 4)
            ctx.stroke()
            ctx.beginPath()
            ctx.moveTo(6.5, 19.5); ctx.lineTo(16, 19.5)
            ctx.arc(16, 16, 3.5, Math.PI / 2, -Math.PI / 2, true)
            ctx.arc(11, 14.5, 4.2, -0.2, Math.PI + 0.3, true)
            ctx.arc(6.5, 16.5, 3, -Math.PI / 2, Math.PI / 2, true)
            ctx.closePath(); ctx.stroke()
            break
        case "notices": // Bell
            ctx.beginPath()
            ctx.moveTo(6, 16); ctx.lineTo(6, 10); ctx.arc(12, 10, 6, Math.PI, 0, false); ctx.lineTo(18, 16)
            ctx.lineTo(20, 18.5); ctx.lineTo(4, 18.5); ctx.closePath()
            ctx.stroke()
            ctx.beginPath(); ctx.arc(12, 19.5, 2, 0, Math.PI); ctx.stroke()
            break
        case "planner": // Calendar
            rrect(3.5, 5, 17, 16, 2.5); ctx.stroke()
            ctx.beginPath()
            ctx.moveTo(8, 2.8); ctx.lineTo(8, 6.5)
            ctx.moveTo(16, 2.8); ctx.lineTo(16, 6.5)
            ctx.moveTo(3.5, 10); ctx.lineTo(20.5, 10)
            ctx.stroke()
            ctx.beginPath(); ctx.arc(9.5, 14.5, 1.1, 0, Math.PI * 2); ctx.fill()
            ctx.beginPath(); ctx.arc(14.5, 14.5, 1.1, 0, Math.PI * 2); ctx.fill()
            break
        case "settings": // Gear
            ctx.beginPath(); ctx.arc(12, 12, 3.4, 0, Math.PI * 2); ctx.stroke()
            for (let i = 0; i < 8; ++i) {
                const a = i * Math.PI / 4
                ctx.beginPath()
                ctx.moveTo(12 + Math.cos(a) * 6.5, 12 + Math.sin(a) * 6.5)
                ctx.lineTo(12 + Math.cos(a) * 9.2, 12 + Math.sin(a) * 9.2)
                ctx.stroke()
            }
            ctx.beginPath(); ctx.arc(12, 12, 7.2, 0, Math.PI * 2); ctx.stroke()
            break
        case "refresh":
            ctx.beginPath(); ctx.arc(12, 12, 7.5, -0.4, Math.PI * 1.45); ctx.stroke()
            ctx.beginPath(); ctx.moveTo(18.2, 5.5); ctx.lineTo(19.2, 9.5); ctx.lineTo(15.2, 9.2); ctx.stroke()
            break
        case "search":
            ctx.beginPath(); ctx.arc(10.5, 10.5, 6.5, 0, Math.PI * 2); ctx.stroke()
            ctx.beginPath(); ctx.moveTo(15.5, 15.5); ctx.lineTo(20.5, 20.5); ctx.stroke()
            break
        case "close":
            ctx.beginPath()
            ctx.moveTo(6, 6); ctx.lineTo(18, 18)
            ctx.moveTo(18, 6); ctx.lineTo(6, 18)
            ctx.stroke()
            break
        case "chevron-left":
            ctx.beginPath(); ctx.moveTo(15, 5); ctx.lineTo(8, 12); ctx.lineTo(15, 19); ctx.stroke()
            break
        case "chevron-right":
            ctx.beginPath(); ctx.moveTo(9, 5); ctx.lineTo(16, 12); ctx.lineTo(9, 19); ctx.stroke()
            break
        case "chevron-up":
            ctx.beginPath(); ctx.moveTo(5, 15); ctx.lineTo(12, 8); ctx.lineTo(19, 15); ctx.stroke()
            break
        case "play":
            ctx.beginPath(); ctx.moveTo(7, 4.5); ctx.lineTo(19.5, 12); ctx.lineTo(7, 19.5); ctx.closePath(); ctx.fill()
            break
        case "pause":
            rrect(6, 4.5, 4.2, 15, 1.2); ctx.fill()
            rrect(13.8, 4.5, 4.2, 15, 1.2); ctx.fill()
            break
        case "prev":
            rrect(4.5, 5, 2.4, 14, 1); ctx.fill()
            ctx.beginPath(); ctx.moveTo(19, 5); ctx.lineTo(8.5, 12); ctx.lineTo(19, 19); ctx.closePath(); ctx.fill()
            break
        case "next":
            rrect(17.1, 5, 2.4, 14, 1); ctx.fill()
            ctx.beginPath(); ctx.moveTo(5, 5); ctx.lineTo(15.5, 12); ctx.lineTo(5, 19); ctx.closePath(); ctx.fill()
            break
        case "shuffle":
            ctx.beginPath()
            ctx.moveTo(3, 17); ctx.lineTo(8, 17); ctx.lineTo(15, 7); ctx.lineTo(20, 7)
            ctx.moveTo(17.5, 4.5); ctx.lineTo(20.5, 7); ctx.lineTo(17.5, 9.5)
            ctx.moveTo(3, 7); ctx.lineTo(8, 7); ctx.lineTo(10.2, 10)
            ctx.moveTo(13, 14); ctx.lineTo(15, 17); ctx.lineTo(20, 17)
            ctx.moveTo(17.5, 14.5); ctx.lineTo(20.5, 17); ctx.lineTo(17.5, 19.5)
            ctx.stroke()
            break
        case "repeat":
            ctx.beginPath()
            ctx.moveTo(17, 2.5); ctx.lineTo(20, 5.5); ctx.lineTo(17, 8.5)
            ctx.moveTo(4, 11); ctx.lineTo(4, 8.5); ctx.quadraticCurveTo(4, 5.5, 7, 5.5); ctx.lineTo(20, 5.5)
            ctx.moveTo(7, 21.5); ctx.lineTo(4, 18.5); ctx.lineTo(7, 15.5)
            ctx.moveTo(20, 13); ctx.lineTo(20, 15.5); ctx.quadraticCurveTo(20, 18.5, 17, 18.5); ctx.lineTo(4, 18.5)
            ctx.stroke()
            break
        case "trash":
            ctx.beginPath()
            ctx.moveTo(4, 6.5); ctx.lineTo(20, 6.5)
            ctx.moveTo(9, 6.5); ctx.lineTo(9.8, 3.8); ctx.lineTo(14.2, 3.8); ctx.lineTo(15, 6.5)
            ctx.moveTo(6.2, 6.5); ctx.lineTo(7.2, 20); ctx.lineTo(16.8, 20); ctx.lineTo(17.8, 6.5)
            ctx.stroke()
            break
        case "copy":
            rrect(8, 8, 12, 13, 2); ctx.stroke()
            ctx.beginPath(); ctx.moveTo(5.5, 15.5); ctx.lineTo(5.5, 5.5); ctx.quadraticCurveTo(5.5, 3.5, 7.5, 3.5); ctx.lineTo(15.5, 3.5); ctx.stroke()
            break
        case "mouse":
            rrect(6.5, 3, 11, 18, 5.5); ctx.stroke()
            ctx.beginPath(); ctx.moveTo(12, 3); ctx.lineTo(12, 10); ctx.moveTo(6.5, 10); ctx.lineTo(17.5, 10); ctx.stroke()
            break
        case "keyboard":
            rrect(2.5, 6, 19, 12, 2.5); ctx.stroke()
            ctx.beginPath()
            ctx.moveTo(6, 10); ctx.lineTo(7.5, 10); ctx.moveTo(10.5, 10); ctx.lineTo(12, 10); ctx.moveTo(15, 10); ctx.lineTo(18, 10)
            ctx.moveTo(7.5, 14.5); ctx.lineTo(16.5, 14.5)
            ctx.stroke()
            break
        case "headset":
            ctx.beginPath(); ctx.arc(12, 12, 7.5, Math.PI, 0, false); ctx.stroke()
            rrect(3.5, 12, 3.5, 7, 1.5); ctx.fill()
            rrect(17, 12, 3.5, 7, 1.5); ctx.fill()
            break
        case "earbuds":
            ctx.beginPath(); ctx.arc(7.5, 8.5, 3.2, 0, Math.PI * 2); ctx.fill()
            ctx.beginPath(); ctx.moveTo(9, 10); ctx.lineTo(9, 18.5); ctx.stroke()
            ctx.beginPath(); ctx.arc(16.5, 8.5, 3.2, 0, Math.PI * 2); ctx.fill()
            ctx.beginPath(); ctx.moveTo(15, 10); ctx.lineTo(15, 18.5); ctx.stroke()
            break
        case "controller":
            rrect(2.5, 6.5, 19, 11, 5.2); ctx.stroke()
            ctx.beginPath()
            ctx.moveTo(6.5, 12); ctx.lineTo(10.5, 12); ctx.moveTo(8.5, 10); ctx.lineTo(8.5, 14)
            ctx.stroke()
            ctx.beginPath(); ctx.arc(16, 10.5, 1, 0, Math.PI * 2); ctx.fill()
            ctx.beginPath(); ctx.arc(18, 12.8, 1, 0, Math.PI * 2); ctx.fill()
            break
        case "bolt":
            ctx.beginPath()
            ctx.moveTo(13.5, 2.5); ctx.lineTo(5.5, 13); ctx.lineTo(11.5, 13)
            ctx.lineTo(10.5, 21.5); ctx.lineTo(18.5, 11); ctx.lineTo(12.5, 11); ctx.closePath()
            ctx.fill()
            break
        case "file":
            ctx.beginPath()
            ctx.moveTo(6, 3); ctx.lineTo(14, 3); ctx.lineTo(19, 8); ctx.lineTo(19, 21); ctx.lineTo(6, 21); ctx.closePath(); ctx.stroke()
            ctx.beginPath(); ctx.moveTo(14, 3); ctx.lineTo(14, 8); ctx.lineTo(19, 8); ctx.stroke()
            break
        case "folder":
            ctx.beginPath()
            ctx.moveTo(3, 6.5); ctx.lineTo(9.5, 6.5); ctx.lineTo(11.5, 9); ctx.lineTo(21, 9); ctx.lineTo(21, 19.5); ctx.lineTo(3, 19.5); ctx.closePath(); ctx.stroke()
            break
        case "pin":
            ctx.beginPath()
            ctx.moveTo(9, 4); ctx.lineTo(15, 4); ctx.lineTo(14, 11); ctx.lineTo(17, 14); ctx.lineTo(7, 14); ctx.lineTo(10, 11); ctx.closePath(); ctx.stroke()
            ctx.beginPath(); ctx.moveTo(12, 14); ctx.lineTo(12, 21); ctx.stroke()
            break
        case "check":
            ctx.beginPath(); ctx.moveTo(4.5, 12.5); ctx.lineTo(9.5, 17.5); ctx.lineTo(19.5, 6.5); ctx.stroke()
            break
        case "plus":
            ctx.beginPath(); ctx.moveTo(12, 5); ctx.lineTo(12, 19); ctx.moveTo(5, 12); ctx.lineTo(19, 12); ctx.stroke()
            break
        case "heart":
            ctx.beginPath()
            ctx.moveTo(12, 20)
            ctx.bezierCurveTo(4, 14.5, 3, 9.5, 5.5, 6.5)
            ctx.bezierCurveTo(7.5, 4.2, 10.5, 4.8, 12, 7.2)
            ctx.bezierCurveTo(13.5, 4.8, 16.5, 4.2, 18.5, 6.5)
            ctx.bezierCurveTo(21, 9.5, 20, 14.5, 12, 20)
            if (root.filled) ctx.fill(); else ctx.stroke()
            break
        case "window":
            rrect(3.5, 4.5, 17, 15, 2.5); ctx.stroke()
            ctx.beginPath(); ctx.moveTo(3.5, 9); ctx.lineTo(20.5, 9); ctx.stroke()
            ctx.beginPath(); ctx.arc(6.5, 6.8, 0.9, 0, Math.PI * 2); ctx.fill()
            ctx.beginPath(); ctx.arc(9.5, 6.8, 0.9, 0, Math.PI * 2); ctx.fill()
            break
        case "focus":
            ctx.beginPath()
            ctx.moveTo(14, 4); ctx.lineTo(20, 4); ctx.lineTo(20, 10)
            ctx.moveTo(11, 13); ctx.lineTo(20, 4)
            ctx.moveTo(19, 14); ctx.lineTo(19, 18.5); ctx.quadraticCurveTo(19, 20, 17.5, 20)
            ctx.lineTo(5.5, 20); ctx.quadraticCurveTo(4, 20, 4, 18.5)
            ctx.lineTo(4, 6.5); ctx.quadraticCurveTo(4, 5, 5.5, 5); ctx.lineTo(10, 5)
            ctx.stroke()
            break
        case "kill":
            ctx.beginPath(); ctx.arc(12, 12, 8.5, 0, Math.PI * 2); ctx.stroke()
            ctx.beginPath()
            ctx.moveTo(9, 9); ctx.lineTo(15, 15)
            ctx.moveTo(15, 9); ctx.lineTo(9, 15)
            ctx.stroke()
            break
        default:
            ctx.beginPath(); ctx.arc(12, 12, 6, 0, Math.PI * 2); ctx.stroke()
            break
        }
        ctx.restore()
    }
}
