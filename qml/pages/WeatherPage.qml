import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../components"

Item {
    id: root

    LayoutMirroring.enabled: false
    LayoutMirroring.childrenInherit: false

    readonly property bool narrow: width < 580
    property string rightTab: "hourly" // hourly | daily | details
    property bool searchingCity: false

    function iconAccent(iconName) {
        if (iconName === "weather-sun") return theme.caution
        if (iconName === "weather-partly") return theme.accent
        if (iconName === "weather-rain" || iconName === "weather-storm") return theme.working
        if (iconName === "weather-snow") return "#89DCEB"
        return theme.textPrimary
    }

    function localizedDayName(item) {
        if (!item) return ""
        if (item.isToday === true || item.dayLabel === "Today")
            return i18n.s.today
        if (i18n.isPersian && item.dayOfWeek >= 1 && item.dayOfWeek <= 7) {
            const faDays = ["دوشنبه", "سه‌شنبه", "چهارشنبه", "پنج‌شنبه", "جمعه", "شنبه", "یکشنبه"]
            return faDays[item.dayOfWeek - 1]
        }
        return item.dayLabel || ""
    }

    Flickable {
        id: weatherFlick
        anchors.fill: parent
        clip: true
        interactive: root.narrow
        boundsBehavior: Flickable.StopAtBounds
        contentWidth: width
        contentHeight: root.narrow ? Math.max(height, 490) : height

        GridLayout {
            width: weatherFlick.width
            height: weatherFlick.contentHeight
            columns: root.narrow ? 1 : 2
            columnSpacing: 10
            rowSpacing: 10

        // =====================================================================
        // LEFT STUDIO CARD: Current Conditions, City Manager, Precip & 4 Stats
        // =====================================================================
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredWidth: root.narrow ? root.width : root.width * 0.41
            radius: 14
            color: theme.fill
            border.width: 1
            border.color: theme.hairline

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 12
                spacing: 8

                // City Header + Refresh + Add City Toggle
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6

                    Text {
                        Layout.fillWidth: true
                        text: weatherModule.cityName
                        color: theme.textPrimary
                        font.pixelSize: 15
                        font.weight: Font.DemiBold
                        font.family: theme.persianFontFamily
                        elide: Text.ElideRight
                    }

                    Rectangle {
                        Layout.preferredWidth: 24; Layout.preferredHeight: 24; radius: 7
                        color: refA.containsMouse ? theme.hover : "transparent"
                        border.width: refA.containsMouse ? 1 : 0
                        border.color: theme.hairline
                        AtollIcon {
                            anchors.centerIn: parent
                            width: 12.5; height: 12.5
                            name: "refresh"
                            color: weatherModule.loading ? theme.accent : theme.textSecondary
                        }
                        MouseArea {
                            id: refA; anchors.fill: parent; hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: weatherModule.refresh()
                        }
                    }

                    Rectangle {
                        Layout.preferredWidth: 24; Layout.preferredHeight: 24; radius: 7
                        color: root.searchingCity ? theme.fillSelected : (addCityA.containsMouse ? theme.hover : "transparent")
                        border.width: 1
                        border.color: root.searchingCity ? theme.accent : theme.hairline
                        AtollIcon {
                            anchors.centerIn: parent
                            width: 12.5; height: 12.5
                            name: root.searchingCity ? "close" : "plus"
                            color: root.searchingCity ? theme.accent : theme.textSecondary
                        }
                        MouseArea {
                            id: addCityA; anchors.fill: parent; hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                root.searchingCity = !root.searchingCity
                                if (root.searchingCity) citySearchBox.forceActiveFocus()
                                else citySearchBox.focus = false
                            }
                        }
                    }
                }

                // Saved Cities Strip with Remove Button
                Flickable {
                    visible: weatherModule.cities.length > 1 && !root.searchingCity
                    Layout.fillWidth: true
                    Layout.preferredHeight: 22
                    contentWidth: cityPillsRow.implicitWidth
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds

                    Row {
                        id: cityPillsRow
                        spacing: 5
                        Repeater {
                            model: weatherModule.cities
                            delegate: Rectangle {
                                readonly property bool sel: weatherModule.selectedCityIndex === modelData.index
                                height: 21
                                width: cInner.implicitWidth + 14
                                radius: 7
                                color: sel ? theme.fillSelected : (cpA.containsMouse ? theme.hover : theme.surface)
                                border.width: 1
                                border.color: sel ? theme.accent : theme.hairline

                                Row {
                                    id: cInner
                                    anchors.centerIn: parent
                                    spacing: 5

                                    Text {
                                        anchors.verticalCenter: parent.verticalCenter
                                        text: modelData.name
                                        color: sel ? theme.textPrimary : theme.textSecondary
                                        font.pixelSize: 10
                                        font.weight: sel ? Font.DemiBold : Font.Normal
                                        font.family: theme.persianFontFamily
                                    }

                                    Item {
                                        visible: weatherModule.cities.length > 1
                                        width: 11; height: 11
                                        anchors.verticalCenter: parent.verticalCenter
                                        AtollIcon {
                                            anchors.centerIn: parent
                                            width: 8.5; height: 8.5
                                            name: "close"
                                            color: rmCityA.containsMouse ? theme.danger : theme.textTertiary
                                        }
                                        MouseArea {
                                            id: rmCityA
                                            anchors.fill: parent
                                            hoverEnabled: true
                                            cursorShape: Qt.PointingHandCursor
                                            onClicked: weatherModule.removeCity(modelData.index)
                                        }
                                    }
                                }

                                MouseArea {
                                    id: cpA
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    z: -1
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: weatherModule.selectCity(modelData.index)
                                }
                            }
                        }
                    }
                }

                // Inline City Search Drawer
                ColumnLayout {
                    visible: root.searchingCity
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: 5

                    Rectangle {
                        Layout.fillWidth: true
                        height: 28; radius: 8
                        color: theme.inputBg
                        border.width: 1
                        border.color: citySearchBox.activeFocus ? theme.accent : theme.outline

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 8; anchors.rightMargin: 8
                            spacing: 6
                            AtollIcon { name: "search"; width: 12; height: 12; color: theme.textTertiary }
                            TextInput {
                                id: citySearchBox
                                Layout.fillWidth: true
                                color: theme.textPrimary
                                font.pixelSize: 11
                                font.family: theme.persianFontFamily
                                selectByMouse: true
                                clip: true
                                onActiveFocusChanged: {
                                    appController.textInputActive = activeFocus
                                    if (activeFocus) appController.activateWindow()
                                }
                                Component.onDestruction: if (activeFocus) appController.textInputActive = false
                                onTextChanged: weatherModule.searchCity(text)
                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: i18n.s.searchCityPh
                                    color: theme.textTertiary
                                    visible: citySearchBox.text.length === 0
                                    font.pixelSize: 11
                                    font.family: theme.persianFontFamily
                                }
                            }
                        }
                    }

                    ListView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        spacing: 3
                        model: weatherModule.searchResults
                        delegate: Rectangle {
                            width: ListView.view.width
                            height: 26; radius: 7
                            color: srA.containsMouse ? theme.hover : "transparent"
                            RowLayout {
                                anchors.fill: parent; anchors.leftMargin: 8; anchors.rightMargin: 8; spacing: 6
                                AtollIcon { name: "globe"; width: 11; height: 11; color: theme.accent }
                                Text {
                                    Layout.fillWidth: true
                                    text: modelData.label
                                    color: theme.textPrimary
                                    font.pixelSize: 11
                                    elide: Text.ElideRight
                                }
                            }
                            MouseArea {
                                id: srA; anchors.fill: parent; hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    weatherModule.addCityFromSearch(index)
                                    citySearchBox.text = ""
                                    citySearchBox.focus = false
                                    root.searchingCity = false
                                }
                            }
                        }
                    }
                }

                // Hero Temperature + Crisp Vector Weather Badge
                RowLayout {
                    visible: !root.searchingCity
                    Layout.fillWidth: true
                    spacing: 12

                    Rectangle {
                        width: 50; height: 50; radius: 14
                        color: Qt.rgba(root.iconAccent(weatherModule.conditionIcon).r,
                                       root.iconAccent(weatherModule.conditionIcon).g,
                                       root.iconAccent(weatherModule.conditionIcon).b, 0.14)
                        border.width: 1
                        border.color: Qt.rgba(root.iconAccent(weatherModule.conditionIcon).r,
                                              root.iconAccent(weatherModule.conditionIcon).g,
                                              root.iconAccent(weatherModule.conditionIcon).b, 0.28)
                        AtollIcon {
                            anchors.centerIn: parent
                            width: 26; height: 26
                            name: weatherModule.conditionIcon
                            color: root.iconAccent(weatherModule.conditionIcon)
                        }
                    }

                    Text {
                        text: i18n.digits(weatherModule.temperatureText)
                        color: theme.textPrimary
                        font.pixelSize: 38
                        font.weight: Font.Light
                        font.family: theme.persianFontFamily
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        Text {
                            Layout.fillWidth: true
                            text: weatherModule.conditionText
                            color: theme.textPrimary
                            font.pixelSize: 13
                            font.weight: Font.DemiBold
                            font.family: theme.persianFontFamily
                            elide: Text.ElideRight
                        }
                        Text {
                            Layout.fillWidth: true
                            text: i18n.digits(weatherModule.todayRangeText)
                            color: theme.textSecondary
                            font.pixelSize: 12
                            font.family: theme.persianFontFamily
                            elide: Text.ElideRight
                        }
                    }
                }

                // Severe Weather Warning Pill
                Rectangle {
                    visible: !root.searchingCity && weatherModule.warnings.length > 0
                    Layout.fillWidth: true
                    height: 24; radius: 7
                    color: Qt.rgba(theme.danger.r, theme.danger.g, theme.danger.b, 0.16)
                    border.width: 1; border.color: theme.danger
                    Text {
                        anchors.centerIn: parent
                        width: parent.width - 12
                        horizontalAlignment: Text.AlignHCenter
                        elide: Text.ElideRight
                        text: weatherModule.warnings.length > 0 ? weatherModule.warnings[0].event : ""
                        color: theme.danger
                        font.pixelSize: 10
                        font.weight: Font.DemiBold
                    }
                }

                // Rain Summary & 2-Hour Minutely Precipitation Bars
                ColumnLayout {
                    visible: !root.searchingCity && (weatherModule.rainSummary.length > 0 || weatherModule.minutelyBars.length > 0)
                    Layout.fillWidth: true
                    spacing: 4
                    Text {
                        visible: weatherModule.rainSummary.length > 0
                        text: weatherModule.rainSummary
                        color: theme.textSecondary
                        font.pixelSize: 11
                        font.family: theme.persianFontFamily
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }
                    Row {
                        visible: weatherModule.minutelyBars.length > 0
                        Layout.fillWidth: true
                        height: 14
                        spacing: 4
                        Repeater {
                            model: weatherModule.minutelyBars
                            delegate: Item {
                                width: Math.max(8, (parent.width - 28) / 8)
                                height: parent.height
                                Rectangle {
                                    anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
                                    height: Math.max(3, parent.height * modelData.heightNorm)
                                    radius: 1.5
                                    color: modelData.mm > 0.05 ? theme.working : theme.track
                                }
                            }
                        }
                    }
                }

                Item { visible: !root.searchingCity; Layout.fillHeight: true }

                // 2×2 Compact Bottom Readings Grid
                GridLayout {
                    visible: !root.searchingCity
                    Layout.fillWidth: true
                    columns: 2
                    columnSpacing: 8
                    rowSpacing: 6

                    Repeater {
                        model: [
                            { lbl: i18n.s.feelsLike, val: i18n.digits(weatherModule.feelsLikeText), dot: "transparent" },
                            { lbl: i18n.s.humidity,  val: i18n.digits(weatherModule.humidity + "%"), dot: "transparent" },
                            { lbl: i18n.s.wind,      val: i18n.digits(weatherModule.windText), dot: "transparent" },
                            {
                                lbl: i18n.s.air,
                                val: weatherModule.aqi >= 0 ? (i18n.digits(String(weatherModule.aqi)) + " · " + weatherModule.aqiCategory) : "--",
                                dot: weatherModule.aqi < 0 ? "transparent" : (weatherModule.aqi <= 50 ? theme.success : (weatherModule.aqi <= 100 ? theme.caution : theme.danger))
                            }
                        ]
                        delegate: Rectangle {
                            Layout.fillWidth: true
                            height: 36; radius: 8
                            color: Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.45)
                            border.width: 1; border.color: theme.hairline

                            Column {
                                anchors.verticalCenter: parent.verticalCenter
                                anchors.left: parent.left; anchors.right: parent.right
                                anchors.leftMargin: 8; anchors.rightMargin: 8
                                spacing: 1
                                Text {
                                    text: modelData.lbl
                                    color: theme.textTertiary
                                    font.pixelSize: 10
                                    font.family: theme.persianFontFamily
                                }
                                Row {
                                    spacing: 4
                                    Rectangle {
                                        visible: modelData.dot !== "transparent"
                                        width: 6; height: 6; radius: 3
                                        color: modelData.dot
                                        anchors.verticalCenter: parent.verticalCenter
                                    }
                                    Text {
                                        text: modelData.val
                                        color: theme.textPrimary
                                        font.pixelSize: 12
                                        font.weight: Font.DemiBold
                                        font.family: theme.persianFontFamily
                                    }
                                }
                            }
                        }
                    }
                }

                // Updated Timestamp Footer
                Text {
                    visible: !root.searchingCity
                    text: (weatherModule.lastUpdatedText
                           ? (i18n.s.updated + " " + i18n.digits(weatherModule.lastUpdatedText) + " · ")
                           : "") + weatherModule.sourceName
                    color: theme.textTertiary
                    font.pixelSize: 10
                    font.family: theme.persianFontFamily
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
            }
        }

        // =====================================================================
        // RIGHT STUDIO CARD: Hourly Curve | 7-Day Range Bars | Details Grid
        // =====================================================================
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredWidth: root.narrow ? root.width : root.width * 0.59
            radius: 14
            color: theme.fill
            border.width: 1
            border.color: theme.hairline

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 12
                spacing: 8

                // Header + Segmented Pill Switcher
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Text {
                        text: root.rightTab === "hourly"
                              ? i18n.s.hourlyForecast
                              : (root.rightTab === "daily" ? i18n.s.dailyForecast : i18n.s.detailsTab)
                        color: theme.textPrimary
                        font.pixelSize: 14
                        font.weight: Font.DemiBold
                        font.family: theme.persianFontFamily
                    }

                    Item { Layout.fillWidth: true }

                    Rectangle {
                        Layout.preferredHeight: 26
                        Layout.preferredWidth: tabSwitchRow.implicitWidth + 6
                        radius: 8
                        color: theme.switchFill
                        border.width: 1; border.color: theme.hairline

                        Row {
                            id: tabSwitchRow
                            anchors.centerIn: parent
                            spacing: 2
                            Repeater {
                                model: [
                                    { id: "hourly",  label: i18n.s.hourlyTab },
                                    { id: "daily",   label: i18n.s.dailyTab },
                                    { id: "details", label: i18n.s.detailsTab }
                                ]
                                delegate: Rectangle {
                                    height: 22
                                    width: Math.max(52, rtTxt.implicitWidth + 14)
                                    radius: 6
                                    color: root.rightTab === modelData.id ? theme.fillSelected : "transparent"
                                    Text {
                                        id: rtTxt
                                        anchors.centerIn: parent
                                        text: modelData.label
                                        color: root.rightTab === modelData.id ? theme.textPrimary : theme.textTertiary
                                        font.pixelSize: 10
                                        font.weight: root.rightTab === modelData.id ? Font.DemiBold : Font.Normal
                                        font.family: theme.persianFontFamily
                                    }
                                    MouseArea {
                                        anchors.fill: parent
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: root.rightTab = modelData.id
                                    }
                                }
                            }
                        }
                    }
                }

                // -------------------------------------------------------------
                // TAB 1: HOURLY VECTOR ICONS + SPLINE CURVE + PRECIP BARS
                // -------------------------------------------------------------
                Flickable {
                    id: hourlyFlick
                    visible: root.rightTab === "hourly"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    readonly property int hourCount: Math.min(24, Math.max(0, weatherModule.hourlyForecast.length))
                    contentWidth: Math.max(width, Math.max(1, hourCount) * 52)
                    contentHeight: height
                    boundsBehavior: Flickable.StopAtBounds

                    // Synchronized Crisp Vector Weather Icons Row at Top
                    Row {
                        x: 0; y: 2
                        width: hourlyFlick.contentWidth
                        height: 22
                        Repeater {
                            model: hourlyFlick.hourCount
                            delegate: Item {
                                readonly property var hItem: weatherModule.hourlyForecast[index]
                                width: hourlyFlick.contentWidth / Math.max(1, hourlyFlick.hourCount)
                                height: 22
                                AtollIcon {
                                    anchors.centerIn: parent
                                    width: 15; height: 15
                                    name: hItem ? (hItem.icon || "weather-cloud") : "weather-cloud"
                                    color: hItem && hItem.isPast
                                           ? theme.textTertiary
                                           : root.iconAccent(hItem ? hItem.icon : "")
                                }
                            }
                        }
                    }

                    Canvas {
                        id: hourlyCanvas
                        width: hourlyFlick.contentWidth
                        height: hourlyFlick.height
                        antialiasing: true

                        property var hoursData: weatherModule.hourlyForecast
                        property color lineCol: theme.accent
                        property color textCol: theme.textPrimary
                        property color barCol: theme.working
                        property color textTer: theme.textTertiary
                        property color hairCol: theme.hairline
                        property string nowWord: i18n.s.nowLbl
                        property bool useFaDigits: i18n.isPersian && settings.persianDigits

                        onHoursDataChanged: requestPaint()
                        onLineColChanged: requestPaint()
                        onNowWordChanged: requestPaint()
                        onUseFaDigitsChanged: requestPaint()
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

                            const topY = 46
                            const curveBottomY = height - 56
                            const curveH = Math.max(24, curveBottomY - topY)
                            const barBaseY = height - 22

                            ctx.strokeStyle = hairCol
                            ctx.lineWidth = 1
                            ctx.beginPath(); ctx.moveTo(0, barBaseY); ctx.lineTo(width, barBaseY); ctx.stroke()

                            let pts = []
                            for (let i = 0; i < count; ++i) {
                                const h = raw[i]
                                const cx = i * colW + colW / 2
                                const cy = topY + (1.0 - (h.tempC - minT) / span) * curveH
                                pts.push({ x: cx, y: cy, h: h })

                                if (h.isNow) {
                                    ctx.save()
                                    ctx.strokeStyle = Qt.rgba(lineCol.r, lineCol.g, lineCol.b, 0.35)
                                    ctx.lineWidth = 1
                                    ctx.beginPath(); ctx.moveTo(cx, 26); ctx.lineTo(cx, barBaseY); ctx.stroke()
                                    ctx.restore()
                                }

                                const prob = h.precipProb || 0
                                if (prob >= 10) {
                                    const bh = Math.max(4, (prob / 100.0) * 30)
                                    const bx = cx - 10, by = barBaseY - bh, bw = 20, br = Math.min(4, bh / 2)
                                    ctx.fillStyle = Qt.rgba(barCol.r, barCol.g, barCol.b, 0.72)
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
                                    ctx.font = "9.5px sans-serif"
                                    ctx.textAlign = "center"
                                    ctx.fillText(i18n.digits(prob + "%"), cx, barBaseY - bh - 3)
                                }

                                ctx.font = h.isNow ? "bold 10px sans-serif" : "10px sans-serif"
                                ctx.textAlign = "center"
                                ctx.fillStyle = h.isNow ? lineCol : textTer
                                ctx.fillText(h.isNow ? nowWord : i18n.digits(h.time), cx, height - 6)
                            }

                            if (pts.length > 1) {
                                // Soft gradient fill beneath temperature spline
                                const grad = ctx.createLinearGradient(0, topY, 0, barBaseY)
                                grad.addColorStop(0.0, Qt.rgba(lineCol.r, lineCol.g, lineCol.b, 0.22))
                                grad.addColorStop(1.0, Qt.rgba(lineCol.r, lineCol.g, lineCol.b, 0.0))
                                ctx.beginPath()
                                ctx.moveTo(pts[0].x, barBaseY)
                                ctx.lineTo(pts[0].x, pts[0].y)
                                for (let i = 1; i < pts.length; ++i) {
                                    const prev = pts[i - 1]
                                    const midX = (prev.x + pts[i].x) / 2
                                    ctx.bezierCurveTo(midX, prev.y, midX, pts[i].y, pts[i].x, pts[i].y)
                                }
                                ctx.lineTo(pts[pts.length - 1].x, barBaseY)
                                ctx.closePath()
                                ctx.fillStyle = grad
                                ctx.fill()
                            }

                            // Smooth spline stroke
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
                            ctx.lineWidth = 2.0
                            ctx.stroke()

                            // Nodes & Temperature Labels
                            for (let i = 0; i < pts.length; ++i) {
                                const p = pts[i]
                                ctx.beginPath()
                                ctx.arc(p.x, p.y, p.h.isNow ? 3.8 : 2.5, 0, Math.PI * 2)
                                ctx.fillStyle = p.h.isNow ? textCol : lineCol
                                ctx.fill()

                                ctx.font = p.h.isNow ? "bold 11px sans-serif" : "10.5px sans-serif"
                                ctx.textAlign = "center"
                                ctx.fillStyle = p.h.isPast ? textTer : textCol
                                ctx.fillText(i18n.digits(p.h.tempText), p.x, p.y - 8)
                            }
                        }
                    }
                }

                // -------------------------------------------------------------
                // TAB 2: 7-DAY FORECAST WITH VECTOR ICONS & RANGE BARS
                // -------------------------------------------------------------
                ListView {
                    visible: root.rightTab === "daily"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: 5
                    model: weatherModule.dailyForecast

                    delegate: Rectangle {
                        width: ListView.view.width
                        height: 30
                        radius: 8
                        color: index === 0 ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.09) : "transparent"

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 8; anchors.rightMargin: 8
                            spacing: 8

                            Text {
                                text: root.localizedDayName(modelData)
                                color: index === 0 ? theme.accent : theme.textPrimary
                                font.pixelSize: 12
                                font.weight: index === 0 ? Font.DemiBold : Font.Normal
                                font.family: theme.persianFontFamily
                                Layout.preferredWidth: 58
                                elide: Text.ElideRight
                            }

                            AtollIcon {
                                width: 16; height: 16
                                name: modelData.icon || "weather-cloud"
                                color: root.iconAccent(modelData.icon)
                            }

                            Text {
                                text: modelData.precipProb >= 20 ? i18n.digits(modelData.precipProb + "%") : ""
                                color: theme.working
                                font.pixelSize: 10
                                font.weight: Font.Medium
                                Layout.preferredWidth: 30
                            }

                            Text {
                                text: i18n.digits(modelData.lowText)
                                color: theme.textTertiary
                                font.pixelSize: 11
                                font.family: theme.persianFontFamily
                                Layout.preferredWidth: 34
                                horizontalAlignment: Text.AlignRight
                            }

                            Item {
                                Layout.fillWidth: true
                                height: 6
                                Rectangle {
                                    anchors.fill: parent
                                    radius: 3
                                    color: theme.track
                                    Rectangle {
                                        x: parent.width * Math.max(0, Math.min(0.92, modelData.barStart))
                                        width: Math.max(12, Math.min(parent.width - x, parent.width * modelData.barWidth))
                                        height: parent.height
                                        radius: 3
                                        gradient: Gradient {
                                            orientation: Gradient.Horizontal
                                            GradientStop { position: 0.0; color: theme.working }
                                            GradientStop { position: 1.0; color: theme.accent }
                                        }
                                    }
                                }
                            }

                            Text {
                                text: i18n.digits(modelData.highText)
                                color: theme.textPrimary
                                font.pixelSize: 12
                                font.weight: Font.DemiBold
                                font.family: theme.persianFontFamily
                                Layout.preferredWidth: 34
                            }
                        }
                    }
                }

                // -------------------------------------------------------------
                // TAB 3: ATMOSPHERIC DETAILS 2x2 CARDS
                // -------------------------------------------------------------
                GridLayout {
                    visible: root.rightTab === "details"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    columns: 2
                    rowSpacing: 8
                    columnSpacing: 8

                    Repeater {
                        model: [
                            { icon: "weather-sun", label: i18n.s.uvIndex,    value: i18n.digits(weatherModule.uvIndex.toFixed(1)) },
                            { icon: "globe",       label: i18n.s.pressure,   value: i18n.digits(Math.round(weatherModule.pressureHpa) + " hPa") },
                            { icon: "weather-fog", label: i18n.s.visibility, value: i18n.digits(weatherModule.visibilityKm.toFixed(1) + " km") },
                            {
                                icon: "sparkle",
                                label: i18n.s.airQuality,
                                value: weatherModule.aqi >= 0
                                       ? ("AQI " + i18n.digits(String(weatherModule.aqi)) + " · " + weatherModule.aqiCategory)
                                       : i18n.s.unavailable
                            }
                        ]
                        delegate: Rectangle {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            radius: 11
                            color: Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.50)
                            border.width: 1
                            border.color: theme.hairline

                            ColumnLayout {
                                anchors.centerIn: parent
                                width: parent.width - 16
                                spacing: 5

                                Row {
                                    Layout.alignment: Qt.AlignHCenter
                                    spacing: 5
                                    AtollIcon {
                                        width: 13; height: 13
                                        name: modelData.icon
                                        color: theme.accent
                                        anchors.verticalCenter: parent.verticalCenter
                                    }
                                    Text {
                                        text: modelData.label
                                        color: theme.textTertiary
                                        font.pixelSize: 11
                                        font.family: theme.persianFontFamily
                                        anchors.verticalCenter: parent.verticalCenter
                                    }
                                }

                                Text {
                                    Layout.fillWidth: true
                                    horizontalAlignment: Text.AlignHCenter
                                    text: modelData.value
                                    color: theme.textPrimary
                                    font.pixelSize: 15
                                    font.weight: Font.DemiBold
                                    font.family: theme.persianFontFamily
                                    elide: Text.ElideRight
                                }
                            }
                        }
                    }
                }
            }
        }
        }
    }
}
