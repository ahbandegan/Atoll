import QtQuick

// Vector Seven-Segment LED Clock display for the CollapsedIsland
Canvas {
    id: root
    property string timeText: "12:00"
    property color digitColor: theme.clockColor
    property color offColor: Qt.rgba(digitColor.r, digitColor.g, digitColor.b, 0.14)

    implicitWidth: 56
    implicitHeight: 18

    onTimeTextChanged: requestPaint()
    onDigitColorChanged: requestPaint()

    onPaint: {
        const ctx = getContext("2d")
        ctx.reset()

        // Segment bitmask: a(top), b(tr), c(br), d(bot), e(bl), f(tl), g(mid)
        const map = {
            "0": [1,1,1,1,1,1,0],
            "1": [0,1,1,0,0,0,0],
            "2": [1,1,0,1,1,0,1],
            "3": [1,1,1,1,0,0,1],
            "4": [0,1,1,0,0,1,1],
            "5": [1,0,1,1,0,1,1],
            "6": [1,0,1,1,1,1,1],
            "7": [1,1,1,0,0,0,0],
            "8": [1,1,1,1,1,1,1],
            "9": [1,1,1,1,0,1,1]
        }

        const chars = root.timeText.split("")
        const h = height - 2
        const dw = h * 0.56
        const t = Math.max(1.6, h * 0.12)
        const gap = 3.2
        let x = 2

        function normalizeDigit(ch) {
            const code = ch.charCodeAt(0)
            if (code >= 0x06F0 && code <= 0x06F9) return String(code - 0x06F0) // Persian ۰-۹
            if (code >= 0x0660 && code <= 0x0669) return String(code - 0x0660) // Arabic ٠-٩
            return ch
        }

        for (let i = 0; i < chars.length; i++) {
            const ch = normalizeDigit(chars[i])
            if (ch === ":") {
                ctx.fillStyle = root.digitColor
                ctx.beginPath()
                ctx.arc(x + 2, height * 0.34, t * 0.65, 0, Math.PI * 2)
                ctx.arc(x + 2, height * 0.68, t * 0.65, 0, Math.PI * 2)
                ctx.fill()
                x += 7
                continue
            }
            const segs = map[ch]
            if (!segs) { x += dw * 0.5; continue }

            const y = 1
            const mid = y + h / 2
            const r = t / 2

            function segH(sx, sy, sw, on) {
                ctx.fillStyle = on ? root.digitColor : root.offColor
                ctx.fillRect(sx, sy, sw, t)
            }
            function segV(sx, sy, sh, on) {
                ctx.fillStyle = on ? root.digitColor : root.offColor
                ctx.fillRect(sx, sy, t, sh)
            }

            const innerW = dw - t * 1.4
            const halfH = (h - t * 2.2) / 2

            segH(x + t * 0.7, y, innerW, segs[0])                       // a
            segV(x + dw - t, y + t * 0.6, halfH, segs[1])               // b
            segV(x + dw - t, mid + t * 0.2, halfH, segs[2])             // c
            segH(x + t * 0.7, y + h - t, innerW, segs[3])               // d
            segV(x, mid + t * 0.2, halfH, segs[4])                      // e
            segV(x, y + t * 0.6, halfH, segs[5])                        // f
            segH(x + t * 0.7, mid - r, innerW, segs[6])                 // g

            x += dw + gap
        }
    }
}
