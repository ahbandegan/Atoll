import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../components"

Item {
    id: root

    readonly property bool narrow: width < 580
    property string rightTab: "hourly" // hourly | daily | details
    property bool searchingCity: false

    GridLayout {
        anchors.fill: parent
        columns: root.narrow ? 1 : 3
        columnSpacing: 16
        rowSpacing: 12

        // LEFT: Current Weather, 2h Precip Bar, 4 Clean Readings (matches BrimDeck weather.png)
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredWidth: root.narrow ? parent.width : parent.width * 0.38
            spacing: 8

            // City Name + Add City + Switcher
            RowLayout {
                Layout.fillWidth: true
                spacing: 6
                Text {
                    text: weatherModule.cityName
                    color: theme.textPrimary
                    font.pixelSize: 14; font.weight: Font.Medium
                    elide: Text.ElideRight
                }
                Item { Layout.fillWidth: true }
                Rectangle {
                    height: 22; width: 22; radius: 6
                    color: addCityA.containsMouse ? theme.hover : "transparent"
                    AtollIcon { anchors.centerIn: parent; width: 13; height: 13; name: "plus"; color: theme.textSecondary }
                    MouseArea { id: addCityA; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: root.searchingCity = !root.searchingCity }
                }
            }

            // Saved Cities Pills
            Row {
                spacing: 6
                visible: weatherModule.cities.length > 1 && !root.searchingCity
                Repeater {
                    model: weatherModule.cities
                    delegate: Rectangle {
                        height: 19; width: cTxt.implicitWidth + 12; radius: 9.5
                        color: weatherModule.selectedCityIndex === modelData.index ? theme.fillSelected : "transparent"
                        border.width: weatherModule.selectedCityIndex === modelData.index ? 1 : 0; border.color: theme.outline
                        Text { id: cTxt; anchors.centerIn: parent; text: modelData.name; color: weatherModule.selectedCityIndex === modelData.index ? theme.textPrimary : theme.textTertiary; font.pixelSize: 10 }
                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: weatherModule.selectCity(modelData.index) }
                    }
                }
            }

            // Inline City Search
            ColumnLayout {
                visible: root.searchingCity
                Layout.fillWidth: true
                spacing: 4
                Rectangle {
                    Layout.fillWidth: true; height: 26; radius: 7; color: theme.inputBg; border.width: 1; border.color: theme.outline
                    TextInput {
                        id: citySearchBox
                        anchors.fill: parent; anchors.margins: 5; color: theme.textPrimary; font.pixelSize: 11
                        onTextChanged: weatherModule.searchCity(text)
                        Text { text: "Search city..."; color: theme.textTertiary; visible: citySearchBox.text.length === 0; font.pixelSize: 11 }
                    }
                }
                Repeater {
                    model: weatherModule.searchResults
                    delegate: Rectangle {
                        Layout.fillWidth: true; height: 24; radius: 6; color: srA.containsMouse ? theme.hover : "transparent"
                        Text { anchors.verticalCenter: parent.verticalCenter; anchors.left: parent.left; anchors.leftMargin: 6; text: modelData.label; color: theme.textPrimary; font.pixelSize: 10; elide: Text.ElideRight; width: parent.width - 12 }
                        MouseArea {
                            id: srA; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                            onClicked: { weatherModule.addCityFromSearch(index); citySearchBox.text = ""; root.searchingCity = false }
                        }
                    }
                }
            }

            // Giant Crisp Temperature + Condition + Today Range
            RowLayout {
                visible: !root.searchingCity
                Layout.fillWidth: true
                spacing: 12

                Text {
                    text: weatherModule.temperatureText
                    color: theme.textPrimary
                    font.pixelSize: 40
                    font.weight: Font.Light
                }
                ColumnLayout {
                    spacing: 2
                    Row {
                        spacing: 6
                        Text { text: weatherModule.conditionIcon; font.pixelSize: 16; anchors.verticalCenter: parent.verticalCenter }
                        Text { text: weatherModule.conditionText; color: theme.textPrimary; font.pixelSize: 14; font.weight: Font.Medium; anchors.verticalCenter: parent.verticalCenter }
                    }
                    Text { text: weatherModule.todayRangeText; color: theme.textSecondary; font.pixelSize: 12 }
                }
            }

            // Severe Weather Warning Pill
            Rectangle {
                visible: !root.searchingCity && weatherModule.warnings.length > 0
                Layout.fillWidth: true; height: 24; radius: 6
                color: Qt.rgba(theme.danger.r, theme.danger.g, theme.danger.b, 0.18)
                border.width: 1; border.color: theme.danger
                Text {
                    anchors.centerIn: parent
                    text: weatherModule.warnings.length > 0 ? weatherModule.warnings[0].event : ""
                    color: theme.danger; font.pixelSize: 10; font.weight: Font.DemiBold
                }
            }

            // Rain Summary & 2-Hour Precipitation Bars
            ColumnLayout {
                visible: !root.searchingCity
                Layout.fillWidth: true
                spacing: 5
                Text {
                    visible: weatherModule.rainSummary.length > 0
                    text: weatherModule.rainSummary
                    color: theme.textPrimary; font.pixelSize: 12
                    wrapMode: Text.WordWrap; Layout.fillWidth: true
                }
                Row {
                    visible: weatherModule.minutelyBars.length > 0
                    Layout.fillWidth: true
                    height: 16
                    spacing: 4
                    Repeater {
                        model: weatherModule.minutelyBars
                        delegate: Item {
                            width: (parent.width - 28) / 8; height: parent.height
                            Rectangle {
                                anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
                                height: Math.max(2.5, parent.height * modelData.heightNorm)
                                radius: 1.5
                                color: modelData.mm > 0.05 ? theme.working : theme.track
                            }
                        }
                    }
                }
            }

            Item { Layout.fillHeight: true }

            // 4 Clean Bottom Stats (Feels like | Humidity | Wind | Air)
            RowLayout {
                visible: !root.searchingCity
                Layout.fillWidth: true
                spacing: 10
                Column {
                    spacing: 2
                    Text { text: "Feels like"; color: theme.textTertiary; font.pixelSize: 10 }
                    Text { text: weatherModule.feelsLikeText; color: theme.textPrimary; font.pixelSize: 12; font.weight: Font.Medium }
                }
                Column {
                    spacing: 2
                    Text { text: "Humidity"; color: theme.textTertiary; font.pixelSize: 10 }
                    Text { text: weatherModule.humidity + "%"; color: theme.textPrimary; font.pixelSize: 12; font.weight: Font.Medium }
                }
                Column {
                    spacing: 2
                    Text { text: "Wind"; color: theme.textTertiary; font.pixelSize: 10 }
                    Text { text: weatherModule.windText; color: theme.textPrimary; font.pixelSize: 12; font.weight: Font.Medium }
                }
                Column {
                    spacing: 2
                    Text { text: "Air"; color: theme.textTertiary; font.pixelSize: 10 }
                    Row {
                        spacing: 4
                        Rectangle { visible: weatherModule.aqi >= 0; width: 6; height: 6; radius: 3; color: weatherModule.aqi <= 50 ? theme.success : (weatherModule.aqi <= 100 ? theme.caution : theme.danger); anchors.verticalCenter: parent.verticalCenter }
                        Text { text: weatherModule.aqi >= 0 ? (weatherModule.aqi + " " + weatherModule.aqiCategory) : "--"; color: theme.textPrimary; font.pixelSize: 12; font.weight: Font.Medium }
                    }
                }
            }

            Text {
                text: (weatherModule.lastUpdatedText ? ("Updated " + weatherModule.lastUpdatedText + " · ") : "") + weatherModule.sourceName
                color: theme.textTertiary; font.pixelSize: 10
            }
        }

        // Center Hairline
        Rectangle {
            visible: !root.narrow
            Layout.fillHeight: true
            Layout.topMargin: 4; Layout.bottomMargin: 4
            width: 1
            color: theme.hairline
        }

        // RIGHT: Hourly Spline Curve | Daily Range Bars | Details
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredWidth: root.narrow ? parent.width : parent.width * 0.58
            spacing: 8

            // Header + Hourly / Daily / Details Segmented Pill
            RowLayout {
                Layout.fillWidth: true
                Text { text: root.rightTab === "hourly" ? "Hourly forecast" : (root.rightTab === "daily" ? "7-day forecast" : "Details"); color: theme.textPrimary; font.pixelSize: 14; font.weight: Font.Medium }
                Item { Layout.fillWidth: true }

                Rectangle {
                    height: 26; width: 168; radius: 8; color: theme.switchFill; border.width: 1; border.color: theme.hairline
                    Row {
                        anchors.centerIn: parent; spacing: 2
                        Repeater {
                            model: [{ id: "hourly", label: "Hourly" }, { id: "daily", label: "Daily" }, { id: "details", label: "Details" }]
                            delegate: Rectangle {
                                height: 22; width: 53; radius: 6
                                color: root.rightTab === modelData.id ? theme.fillSelected : "transparent"
                                Text { anchors.centerIn: parent; text: modelData.label; color: root.rightTab === modelData.id ? theme.textPrimary : theme.textTertiary; font.pixelSize: 10 }
                                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: root.rightTab = modelData.id }
                            }
                        }
                    }
                }
            }

            // HOURLY SMOOTH TEMPERATURE CURVE + PRECIP BARS (Canvas matching BrimDeck weather.png)
            Flickable {
                id: hourlyFlick
                visible: root.rightTab === "hourly"
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                contentWidth: Math.max(width, Math.min(24, Math.max(1, weatherModule.hourlyForecast.length)) * 52)
                contentHeight: height
                boundsBehavior: Flickable.StopAtBounds

                Canvas {
                    id: hourlyCanvas
                    width: hourlyFlick.contentWidth
                    height: hourlyFlick.height
                    antialiasing: true

                    property var hoursData: weatherModule.hourlyForecast
                    property color lineCol: theme.textPrimary
                    property color barCol: theme.working
                    property color textSec: theme.textSecondary
                    property color textTer: theme.textTertiary
                    property color hairCol: theme.hairline
                    onHoursDataChanged: requestPaint()
                    onLineColChanged: requestPaint()
                    onWidthChanged: requestPaint()
                    onHeightChanged: requestPaint()
                    onVisibleChanged: if (visible) requestPaint()
                    Component.onCompleted: requestPaint()

                    onPaint: {
                        const ctx = getContext("2d")
                        ctx.reset()
                        const raw = hoursData
                        if (!raw || raw.length === 0) return
                        const count = Math.min(24, raw.length)
                        const colW = width / count

                        let minT = 100, maxT = -100
                        for (let i = 0; i < count; ++i) {
                            const t = raw[i].tempC
                            if (t < minT) minT = t
                            if (t > maxT) maxT = t
                        }
                        const span = Math.max(4, maxT - minT)

                        const topY = 44
                        const curveBottomY = height - 60
                        const curveH = Math.max(24, curveBottomY - topY)
                        const barBaseY = height - 24

                        // Subtle horizontal baseline
                        ctx.strokeStyle = hairCol
                        ctx.lineWidth = 1
                        ctx.beginPath(); ctx.moveTo(0, barBaseY); ctx.lineTo(width, barBaseY); ctx.stroke()

                        // Compute curve points
                        let pts = []
                        for (let i = 0; i < count; ++i) {
                            const h = raw[i]
                            const cx = i * colW + colW / 2
                            const cy = topY + (1.0 - (h.tempC - minT) / span) * curveH
                            pts.push({ x: cx, y: cy, h: h })

                            // Vertical "Now" guide
                            if (h.isNow) {
                                ctx.save()
                                ctx.strokeStyle = Qt.rgba(barCol.r, barCol.g, barCol.b, 0.5)
                                ctx.lineWidth = 1
                                ctx.beginPath(); ctx.moveTo(cx, 20); ctx.lineTo(cx, barBaseY); ctx.stroke()
                                ctx.restore()
                            }

                            // Precip probability bar (top-rounded rect using standard Context2D paths)
                            const prob = h.precipProb || 0
                            if (prob >= 10) {
                                const bh = Math.max(4, (prob / 100.0) * 34)
                                const bx = cx - 12, by = barBaseY - bh, bw = 24, br = Math.min(4, bh / 2)
                                ctx.fillStyle = barCol
                                ctx.beginPath()
                                ctx.moveTo(bx, barBaseY)
                                ctx.lineTo(bx, by + br)
                                ctx.quadraticCurveTo(bx, by, bx + br, by)
                                ctx.lineTo(bx + bw - br, by)
                                ctx.quadraticCurveTo(bx + bw, by, bx + bw, by + br)
                                ctx.lineTo(bx + bw, barBaseY)
                                ctx.closePath()
                                ctx.fill()

                                ctx.fillStyle = barCol
                                ctx.font = "10px sans-serif"
                                ctx.textAlign = "center"
                                ctx.fillText(prob + "%", cx, barBaseY - bh - 4)
                            }

                            // Weather icon at top
                            ctx.font = "14px sans-serif"
                            ctx.textAlign = "center"
                            ctx.fillStyle = lineCol
                            ctx.fillText(h.icon || "", cx, 18)

                            // Time label at bottom
                            ctx.font = h.isNow ? "bold 10px sans-serif" : "10px sans-serif"
                            ctx.fillStyle = h.isNow ? lineCol : textTer
                            ctx.fillText(h.isNow ? "Now" : h.time, cx, height - 8)
                        }

                        // Smooth curve stroke
                        ctx.beginPath()
                        for (let i = 0; i < pts.length; ++i) {
                            if (i === 0) ctx.moveTo(pts[i].x, pts[i].y)
                            else {
                                const prev = pts[i - 1]
                                const midX = (prev.x + pts[i].x) / 2
                                ctx.bezierCurveTo(midX, prev.y, midX, pts[i].y, pts[i].x, pts[i].y)
                            }
                        }
                        ctx.strokeStyle = lineCol
                        ctx.lineWidth = 1.8
                        ctx.stroke()

                        // Dots + Temperature labels
                        for (let i = 0; i < pts.length; ++i) {
                            const p = pts[i]
                            ctx.beginPath()
                            ctx.arc(p.x, p.y, p.h.isNow ? 3.5 : 2.5, 0, Math.PI * 2)
                            ctx.fillStyle = p.h.isNow ? barCol : lineCol
                            ctx.fill()

                            ctx.font = "11px sans-serif"
                            ctx.textAlign = "center"
                            ctx.fillStyle = p.h.isPast ? textTer : lineCol
                            ctx.fillText(p.h.tempText, p.x, p.y - 8)
                        }
                    }
                }
            }

            // DAILY RANGE BARS
            ListView {
                visible: root.rightTab === "daily"
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                spacing: 6
                model: weatherModule.dailyForecast

                delegate: RowLayout {
                    width: ListView.view.width
                    height: 26
                    spacing: 10
                    Text { text: modelData.dayLabel; color: theme.textPrimary; font.pixelSize: 12; font.weight: index === 0 ? Font.DemiBold : Font.Normal; Layout.preferredWidth: 46 }
                    Text { text: modelData.icon; font.pixelSize: 15; Layout.preferredWidth: 22 }
                    Text { text: modelData.precipProb >= 25 ? (modelData.precipProb + "%") : ""; color: theme.working; font.pixelSize: 10; Layout.preferredWidth: 32 }
                    Text { text: modelData.lowText; color: theme.textTertiary; font.pixelSize: 11; Layout.preferredWidth: 36; horizontalAlignment: Text.AlignRight }
                    Rectangle {
                        Layout.fillWidth: true; height: 5; radius: 2.5; color: theme.track
                        Rectangle {
                            x: parent.width * modelData.barStart
                            width: Math.max(12, parent.width * modelData.barWidth)
                            height: parent.height; radius: 2.5
                            color: theme.accent
                        }
                    }
                    Text { text: modelData.highText; color: theme.textPrimary; font.pixelSize: 12; font.weight: Font.Medium; Layout.preferredWidth: 36 }
                }
            }

            // DETAILS GRID
            GridLayout {
                visible: root.rightTab === "details"
                Layout.fillWidth: true
                Layout.fillHeight: true
                columns: 2
                rowSpacing: 10
                columnSpacing: 12

                Repeater {
                    model: [
                        { label: "UV Index", value: weatherModule.uvIndex.toFixed(1) },
                        { label: "Pressure", value: Math.round(weatherModule.pressureHpa) + " hPa" },
                        { label: "Visibility", value: weatherModule.visibilityKm.toFixed(1) + " km" },
                        { label: "Air Quality", value: weatherModule.aqi >= 0 ? ("US AQI " + weatherModule.aqi + " · " + weatherModule.aqiCategory) : "Unavailable" }
                    ]
                    delegate: Rectangle {
                        Layout.fillWidth: true; Layout.fillHeight: true; radius: 10; color: theme.fill
                        Column {
                            anchors.centerIn: parent; spacing: 4
                            Text { anchors.horizontalCenter: parent.horizontalCenter; text: modelData.label; color: theme.textTertiary; font.pixelSize: 10 }
                            Text { anchors.horizontalCenter: parent.horizontalCenter; text: modelData.value; color: theme.textPrimary; font.pixelSize: 15; font.weight: Font.Medium }
                        }
                    }
                }
            }
        }
    }
}
