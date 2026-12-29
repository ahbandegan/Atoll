import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../components"

Item {
    id: root

    LayoutMirroring.enabled: false
    LayoutMirroring.childrenInherit: false

    readonly property bool narrow: width < 580
    property string rightTab: "todos" // events | todos | note
    property bool addingEvent: false
    property string newEventRepeat: "none"
    property bool newEventAllDay: false

    Flickable {
        id: plannerFlick
        anchors.fill: parent
        clip: true
        interactive: root.narrow
        boundsBehavior: Flickable.StopAtBounds
        contentWidth: width
        contentHeight: root.narrow ? Math.max(height, 490) : height

        GridLayout {
            width: plannerFlick.width
            height: plannerFlick.contentHeight
            columns: root.narrow ? 1 : 2
            columnSpacing: 10
            rowSpacing: 10

        // =====================================================================
        // LEFT STUDIO CARD: 6-Week Solar Hijri / Gregorian Calendar
        // =====================================================================
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredWidth: root.narrow ? root.width : 264
            Layout.maximumWidth: root.narrow ? root.width : 292
            radius: 14
            color: theme.fill
            border.width: 1
            border.color: theme.hairline

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 11
                spacing: 7

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 4

                    Text {
                        Layout.fillWidth: true
                        text: plannerModule.monthTitle
                        color: theme.textPrimary
                        font.pixelSize: 14
                        font.weight: Font.DemiBold
                        font.family: theme.persianFontFamily
                        elide: Text.ElideRight
                    }

                    Rectangle {
                        visible: !plannerModule.selectedIsToday
                        Layout.preferredHeight: 22
                        Layout.preferredWidth: jumpTodayTxt.implicitWidth + 12
                        radius: 6
                        color: jtA.containsMouse ? theme.hover : theme.surface
                        border.width: 1; border.color: theme.hairline
                        Text {
                            id: jumpTodayTxt
                            anchors.centerIn: parent
                            text: i18n.s.today
                            color: theme.accent
                            font.pixelSize: 10
                            font.weight: Font.DemiBold
                            font.family: theme.persianFontFamily
                        }
                        MouseArea {
                            id: jtA; anchors.fill: parent; hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: plannerModule.goToday()
                        }
                    }

                    Rectangle {
                        Layout.preferredWidth: 24; Layout.preferredHeight: 24; radius: 7
                        color: prevM.containsMouse ? theme.hover : "transparent"
                        AtollIcon { anchors.centerIn: parent; width: 12; height: 12; name: "chevron-left"; color: theme.textSecondary }
                        MouseArea { id: prevM; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: plannerModule.prevMonth() }
                    }
                    Rectangle {
                        Layout.preferredWidth: 24; Layout.preferredHeight: 24; radius: 7
                        color: nextM.containsMouse ? theme.hover : "transparent"
                        AtollIcon { anchors.centerIn: parent; width: 12; height: 12; name: "chevron-right"; color: theme.textSecondary }
                        MouseArea { id: nextM; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: plannerModule.nextMonth() }
                    }
                }

                // Weekday Headers
                GridLayout {
                    Layout.fillWidth: true
                    columns: 7
                    columnSpacing: 2
                    Repeater {
                        model: plannerModule.weekdayHeaders
                        Text {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignHCenter
                            text: modelData
                            color: (modelData === "Fri" || modelData === "ج") && settings.solarFridayRed
                                   ? Qt.rgba(theme.danger.r, theme.danger.g, theme.danger.b, 0.88)
                                   : theme.textTertiary
                            font.pixelSize: 10
                            font.weight: Font.Medium
                            font.family: theme.persianFontFamily
                        }
                    }
                }

                // 42-Cell 6-Week Calendar Grid
                GridLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    columns: 7
                    rowSpacing: 3
                    columnSpacing: 3

                    Repeater {
                        model: plannerModule.monthGrid
                        delegate: Rectangle {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            radius: 8
                            color: modelData.isSelected
                                   ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.18)
                                   : (dayA.containsMouse ? theme.hover : "transparent")
                            border.width: (modelData.isToday || modelData.isSelected) ? 1 : 0
                            border.color: modelData.isToday ? theme.accent : Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.45)

                            Column {
                                anchors.centerIn: parent
                                spacing: 2
                                Text {
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    text: modelData.dayText
                                    color: modelData.isRedDay ? theme.danger
                                           : (modelData.isToday ? theme.accent
                                           : (modelData.inMonth ? theme.textPrimary : theme.textTertiary))
                                    opacity: modelData.inMonth ? 1.0 : 0.36
                                    font.pixelSize: 12
                                    font.family: theme.persianFontFamily
                                    font.weight: (modelData.isToday || modelData.isSelected) ? Font.DemiBold : Font.Normal
                                }
                                Row {
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    spacing: 3
                                    Rectangle { visible: modelData.hasEvent; width: 4.5; height: 4.5; radius: 2.25; color: theme.working }
                                    Rectangle { visible: modelData.hasUnfinishedTodo; width: 4.5; height: 4.5; radius: 2.25; color: "transparent"; border.width: 1; border.color: theme.accent }
                                    Rectangle { visible: modelData.hasNote; width: 5; height: 1.5; radius: 0.75; color: theme.textSecondary; anchors.verticalCenter: parent.verticalCenter }
                                }
                            }

                            MouseArea {
                                id: dayA; anchors.fill: parent; hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: plannerModule.selectedDate = modelData.iso
                            }
                        }
                    }
                }
            }
        }

        // =====================================================================
        // RIGHT STUDIO CARD: Occasions, Events, To-dos & Daily Note
        // =====================================================================
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: 14
            color: theme.fill
            border.width: 1
            border.color: theme.hairline

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 12
                spacing: 8

                // Date Heading + Segmented Tabs
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Text {
                        Layout.fillWidth: true
                        text: plannerModule.selectedDateHeading
                        color: theme.textPrimary
                        font.pixelSize: 15
                        font.weight: Font.DemiBold
                        font.family: theme.persianFontFamily
                        elide: Text.ElideRight
                    }

                    Rectangle {
                        Layout.preferredHeight: 26
                        Layout.preferredWidth: tabPillRow.implicitWidth + 6
                        radius: 8
                        color: theme.switchFill
                        border.width: 1; border.color: theme.hairline

                        Row {
                            id: tabPillRow
                            anchors.centerIn: parent
                            spacing: 2
                            Repeater {
                                model: [
                                    { id: "events", label: i18n.s.events },
                                    { id: "todos",  label: i18n.s.todos + (plannerModule.pendingTodoCount > 0 ? (" " + i18n.digits(String(plannerModule.pendingTodoCount))) : "") },
                                    { id: "note",   label: i18n.s.note }
                                ]
                                delegate: Rectangle {
                                    height: 22
                                    width: Math.max(54, ptTxt.implicitWidth + 14)
                                    radius: 6
                                    color: root.rightTab === modelData.id ? theme.fillSelected : "transparent"
                                    Text {
                                        id: ptTxt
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
                                        onClicked: {
                                            root.rightTab = modelData.id
                                            root.addingEvent = false
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                // Color-Coded Solar/Iranian Info Chips Row
                Flow {
                    visible: plannerModule.dayChips.length > 0
                    Layout.fillWidth: true
                    spacing: 5

                    Repeater {
                        model: plannerModule.dayChips
                        delegate: Rectangle {
                            readonly property color chipBase: {
                                switch (modelData.kind) {
                                case "dual":        return theme.working
                                case "holiday":     return theme.danger
                                case "occasion":    return theme.accent
                                case "nowruz":      return theme.success
                                case "nextHoliday": return theme.caution
                                default:            return theme.accent
                                }
                            }
                            height: 21
                            width: Math.min(root.width * 0.54, chipTxt.implicitWidth + 14)
                            radius: 7
                            color: Qt.rgba(chipBase.r, chipBase.g, chipBase.b, 0.14)
                            border.width: 1
                            border.color: Qt.rgba(chipBase.r, chipBase.g, chipBase.b, 0.28)

                            Text {
                                id: chipTxt
                                anchors.centerIn: parent
                                width: Math.min(implicitWidth, parent.width - 10)
                                text: modelData.text
                                color: chipBase
                                font.pixelSize: 10
                                font.weight: Font.Medium
                                font.family: theme.persianFontFamily
                                elide: Text.ElideRight
                            }
                        }
                    }
                }

                // -------------------------------------------------------------
                // TAB 1: EVENTS TIMELINE + THEMED ADD EVENT COMPOSER
                // -------------------------------------------------------------
                ColumnLayout {
                    visible: root.rightTab === "events"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: 7

                    // Sleek Inline Add Event Panel (no native white ComboBox!)
                    Rectangle {
                        visible: root.addingEvent
                        Layout.fillWidth: true
                        height: 92
                        radius: 10
                        color: Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.65)
                        border.width: 1
                        border.color: theme.outline

                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 8
                            spacing: 6

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 6

                                Rectangle {
                                    Layout.fillWidth: true
                                    height: 26; radius: 7
                                    color: theme.inputBg
                                    border.width: 1
                                    border.color: evTitle.activeFocus ? theme.accent : theme.hairline
                                    TextInput {
                                        id: evTitle
                                        anchors.fill: parent; anchors.margins: 5
                                        color: theme.textPrimary
                                        font.pixelSize: 12
                                        font.family: theme.persianFontFamily
                                        selectByMouse: true
                                        clip: true
                                        onActiveFocusChanged: {
                                            appController.textInputActive = activeFocus
                                            if (activeFocus) appController.activateWindow()
                                        }
                                        Component.onDestruction: if (activeFocus) appController.textInputActive = false
                                        onAccepted: saveEvBtn.triggerSave()
                                        Text {
                                            anchors.verticalCenter: parent.verticalCenter
                                            text: i18n.s.eventTitlePh
                                            color: theme.textTertiary
                                            visible: evTitle.text.length === 0
                                            font.pixelSize: 11
                                            font.family: theme.persianFontFamily
                                        }
                                    }
                                }

                                Rectangle {
                                    height: 26
                                    width: allDayLbl.implicitWidth + 14
                                    radius: 7
                                    color: root.newEventAllDay ? theme.fillSelected : theme.fill
                                    border.width: 1
                                    border.color: root.newEventAllDay ? theme.accent : theme.hairline
                                    Text {
                                        id: allDayLbl
                                        anchors.centerIn: parent
                                        text: i18n.s.allDay
                                        color: root.newEventAllDay ? theme.accent : theme.textSecondary
                                        font.pixelSize: 10
                                        font.weight: root.newEventAllDay ? Font.DemiBold : Font.Normal
                                        font.family: theme.persianFontFamily
                                    }
                                    MouseArea {
                                        anchors.fill: parent
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: root.newEventAllDay = !root.newEventAllDay
                                    }
                                }

                                Rectangle {
                                    visible: !root.newEventAllDay
                                    width: 48; height: 26; radius: 7
                                    color: theme.inputBg
                                    border.width: 1; border.color: evStart.activeFocus ? theme.accent : theme.hairline
                                    TextInput {
                                        id: evStart
                                        anchors.fill: parent; anchors.margins: 4
                                        horizontalAlignment: TextInput.AlignHCenter
                                        text: "10:00"
                                        color: theme.textPrimary
                                        font.pixelSize: 11
                                        selectByMouse: true
                                        onActiveFocusChanged: {
                                            appController.textInputActive = activeFocus
                                            if (activeFocus) appController.activateWindow()
                                        }
                                        Component.onDestruction: if (activeFocus) appController.textInputActive = false
                                    }
                                }

                                Rectangle {
                                    visible: !root.newEventAllDay
                                    width: 48; height: 26; radius: 7
                                    color: theme.inputBg
                                    border.width: 1; border.color: evEnd.activeFocus ? theme.accent : theme.hairline
                                    TextInput {
                                        id: evEnd
                                        anchors.fill: parent; anchors.margins: 4
                                        horizontalAlignment: TextInput.AlignHCenter
                                        text: "11:00"
                                        color: theme.textPrimary
                                        font.pixelSize: 11
                                        selectByMouse: true
                                        onActiveFocusChanged: {
                                            appController.textInputActive = activeFocus
                                            if (activeFocus) appController.activateWindow()
                                        }
                                        Component.onDestruction: if (activeFocus) appController.textInputActive = false
                                    }
                                }
                            }

                            // Repeat Pill Selector + Cancel / Save
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 4

                                Flickable {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 22
                                    contentWidth: repRow.implicitWidth
                                    clip: true
                                    boundsBehavior: Flickable.StopAtBounds

                                    Row {
                                        id: repRow
                                        spacing: 4
                                        Repeater {
                                            model: [
                                                { id: "none",     lbl: i18n.s.repNone },
                                                { id: "daily",    lbl: i18n.s.repDaily },
                                                { id: "weekdays", lbl: i18n.s.repWeekdays },
                                                { id: "weekly",   lbl: i18n.s.repWeekly },
                                                { id: "monthly",  lbl: i18n.s.repMonthly },
                                                { id: "yearly",   lbl: i18n.s.repYearly }
                                            ]
                                            delegate: Rectangle {
                                                readonly property bool act: root.newEventRepeat === modelData.id
                                                height: 22
                                                width: rChipTxt.implicitWidth + 12
                                                radius: 6
                                                color: act ? theme.fillSelected : theme.fill
                                                border.width: act ? 1 : 0
                                                border.color: theme.accent
                                                Text {
                                                    id: rChipTxt
                                                    anchors.centerIn: parent
                                                    text: modelData.lbl
                                                    color: act ? theme.textPrimary : theme.textTertiary
                                                    font.pixelSize: 10
                                                    font.weight: act ? Font.DemiBold : Font.Normal
                                                    font.family: theme.persianFontFamily
                                                }
                                                MouseArea {
                                                    anchors.fill: parent
                                                    cursorShape: Qt.PointingHandCursor
                                                    onClicked: root.newEventRepeat = modelData.id
                                                }
                                            }
                                        }
                                    }
                                }

                                Rectangle {
                                    height: 24; width: 52; radius: 7
                                    color: theme.fillSelected
                                    Text {
                                        anchors.centerIn: parent
                                        text: i18n.s.cancel
                                        color: theme.textSecondary
                                        font.pixelSize: 10
                                        font.family: theme.persianFontFamily
                                    }
                                    MouseArea {
                                        anchors.fill: parent
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: {
                                            evTitle.focus = false
                                            root.addingEvent = false
                                        }
                                    }
                                }

                                Rectangle {
                                    id: saveEvBtn
                                    height: 24; width: 54; radius: 7
                                    color: theme.accent
                                    function triggerSave() {
                                        if (evTitle.text.trim().length === 0) return
                                        plannerModule.addEvent(evTitle.text.trim(), evStart.text, evEnd.text, root.newEventAllDay, root.newEventRepeat, 10)
                                        evTitle.text = ""
                                        evTitle.focus = false
                                        root.newEventAllDay = false
                                        root.newEventRepeat = "none"
                                        root.addingEvent = false
                                    }
                                    Text {
                                        anchors.centerIn: parent
                                        text: i18n.s.save
                                        color: theme.onAccent
                                        font.pixelSize: 10
                                        font.weight: Font.DemiBold
                                        font.family: theme.persianFontFamily
                                    }
                                    MouseArea {
                                        anchors.fill: parent
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: saveEvBtn.triggerSave()
                                    }
                                }
                            }
                        }
                    }

                    ListView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        spacing: 5
                        model: plannerModule.selectedEvents

                        delegate: Rectangle {
                            width: ListView.view.width
                            height: 38
                            radius: 9
                            color: evRowHover.hovered ? theme.hover : Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.35)
                            opacity: modelData.ended ? 0.55 : 1.0
                            HoverHandler { id: evRowHover }

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 8; anchors.rightMargin: 8
                                spacing: 9

                                Text {
                                    text: i18n.digits(modelData.timeRange)
                                    color: theme.textSecondary
                                    font.pixelSize: 11
                                    font.family: theme.persianFontFamily
                                    Layout.preferredWidth: 74
                                    horizontalAlignment: Text.AlignRight
                                }

                                Rectangle {
                                    width: 3; height: 24; radius: 1.5
                                    color: modelData.ongoing ? theme.working : (modelData.ended ? theme.textTertiary : theme.accent)
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 1
                                    Text {
                                        text: modelData.title
                                        color: theme.textPrimary
                                        font.pixelSize: 12
                                        font.weight: Font.Medium
                                        font.family: modelData.isRtlText ? theme.persianFontFamily : theme.fontFamily
                                        horizontalAlignment: modelData.isRtlText ? Text.AlignRight : Text.AlignLeft
                                        elide: Text.ElideRight
                                        Layout.fillWidth: true
                                    }
                                    Text {
                                        text: modelData.ongoing ? i18n.s.inProgress : (modelData.ended ? i18n.s.ended : i18n.s.scheduled)
                                        color: modelData.ongoing ? theme.working : theme.textTertiary
                                        font.pixelSize: 10
                                        font.family: theme.persianFontFamily
                                    }
                                }

                                Rectangle {
                                    width: 20; height: 20; radius: 5
                                    visible: evRowHover.hovered
                                    color: delEvA.containsMouse ? Qt.rgba(theme.danger.r, theme.danger.g, theme.danger.b, 0.18) : "transparent"
                                    AtollIcon { anchors.centerIn: parent; name: "close"; width: 10.5; height: 10.5; color: delEvA.containsMouse ? theme.danger : theme.textTertiary }
                                    MouseArea {
                                        id: delEvA; anchors.fill: parent; hoverEnabled: true
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: plannerModule.deleteEvent(modelData.id)
                                    }
                                }
                            }
                        }

                        Text {
                            anchors.centerIn: parent
                            visible: plannerModule.selectedEvents.length === 0 && !root.addingEvent
                            text: i18n.s.noEvents
                            color: theme.textTertiary
                            font.pixelSize: 12
                            font.family: theme.persianFontFamily
                        }
                    }

                    // Bottom "+ Add event" & ".ics" export strip
                    RowLayout {
                        visible: !root.addingEvent
                        Layout.fillWidth: true
                        spacing: 6

                        Rectangle {
                            Layout.fillWidth: true
                            height: 29; radius: 8
                            color: addEvA.containsMouse ? theme.hover : Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.5)
                            border.width: 1; border.color: theme.hairline
                            Row {
                                anchors.centerIn: parent
                                spacing: 6
                                AtollIcon { name: "plus"; width: 12; height: 12; color: theme.accent; anchors.verticalCenter: parent.verticalCenter }
                                Text {
                                    text: i18n.s.addEvent
                                    color: theme.textPrimary
                                    font.pixelSize: 11
                                    font.weight: Font.Medium
                                    font.family: theme.persianFontFamily
                                    anchors.verticalCenter: parent.verticalCenter
                                }
                            }
                            MouseArea {
                                id: addEvA; anchors.fill: parent; hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    root.addingEvent = true
                                    evTitle.forceActiveFocus()
                                }
                            }
                        }

                        Rectangle {
                            height: 29
                            width: icsLbl.implicitWidth + 18
                            radius: 8
                            color: icsA.containsMouse ? theme.hover : Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.5)
                            border.width: 1; border.color: theme.hairline
                            Text {
                                id: icsLbl
                                anchors.centerIn: parent
                                text: i18n.s.exportIcs
                                color: theme.textSecondary
                                font.pixelSize: 10
                                font.family: theme.persianFontFamily
                            }
                            MouseArea {
                                id: icsA; anchors.fill: parent; hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    const p = plannerModule.exportIcsPath()
                                    if (p.length > 0) appController.showAlert(i18n.s.exportIcs, p, "info", 3000)
                                }
                            }
                        }
                    }
                }

                // -------------------------------------------------------------
                // TAB 2: TO-DOS VIEW
                // -------------------------------------------------------------
                ColumnLayout {
                    visible: root.rightTab === "todos"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: 7

                    ListView {
                        id: todoListView
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        spacing: 4
                        model: plannerModule.selectedTodos
                        onCountChanged: if (count > 0) positionViewAtEnd()

                        delegate: Rectangle {
                            width: ListView.view.width
                            height: 32; radius: 8
                            color: tdHover.hovered ? theme.hover : Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.30)
                            HoverHandler { id: tdHover }

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 8; anchors.rightMargin: 8
                                spacing: 8

                                Rectangle {
                                    width: 16; height: 16; radius: 5
                                    color: modelData.done ? theme.accent : "transparent"
                                    border.width: 1.5
                                    border.color: modelData.done ? theme.accent : theme.outline
                                    AtollIcon { visible: modelData.done; anchors.centerIn: parent; width: 10; height: 10; name: "check"; color: theme.onAccent }
                                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: plannerModule.toggleTodo(modelData.id) }
                                }

                                Text {
                                    text: modelData.title
                                    color: modelData.done ? theme.textTertiary : theme.textPrimary
                                    font.strikeout: modelData.done
                                    font.pixelSize: 12
                                    font.family: modelData.isRtlText ? theme.persianFontFamily : theme.fontFamily
                                    horizontalAlignment: modelData.isRtlText ? Text.AlignRight : Text.AlignLeft
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }

                                Rectangle {
                                    visible: modelData.anytime
                                    height: 17; width: anyLbl.implicitWidth + 10; radius: 5
                                    color: Qt.rgba(theme.caution.r, theme.caution.g, theme.caution.b, 0.14)
                                    Text {
                                        id: anyLbl; anchors.centerIn: parent
                                        text: i18n.s.anytime
                                        color: theme.caution; font.pixelSize: 10; font.family: theme.persianFontFamily
                                    }
                                }

                                Rectangle {
                                    visible: tdHover.hovered
                                    width: 18; height: 18; radius: 5
                                    color: rmTdA.containsMouse ? Qt.rgba(theme.danger.r, theme.danger.g, theme.danger.b, 0.18) : "transparent"
                                    AtollIcon { anchors.centerIn: parent; name: "close"; width: 10; height: 10; color: rmTdA.containsMouse ? theme.danger : theme.textTertiary }
                                    MouseArea {
                                        id: rmTdA; anchors.fill: parent; hoverEnabled: true
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: plannerModule.deleteTodo(modelData.id)
                                    }
                                }
                            }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6

                        Rectangle {
                            Layout.fillWidth: true
                            height: 29; radius: 8
                            color: theme.inputBg
                            border.width: 1
                            border.color: tdInput.activeFocus ? theme.accent : theme.hairline

                            TextInput {
                                id: tdInput
                                anchors.fill: parent; anchors.margins: 6
                                color: theme.textPrimary
                                font.pixelSize: 12
                                font.family: theme.persianFontFamily
                                selectByMouse: true
                                clip: true
                                onActiveFocusChanged: {
                                    appController.textInputActive = activeFocus
                                    if (activeFocus) appController.activateWindow()
                                }
                                Component.onDestruction: if (activeFocus) appController.textInputActive = false
                                onAccepted: {
                                    if (text.trim().length > 0) {
                                        plannerModule.addTodo(text.trim(), false)
                                        text = ""
                                    }
                                }
                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: i18n.s.addTodoPh
                                    color: theme.textTertiary
                                    visible: tdInput.text.length === 0
                                    font.pixelSize: 11
                                    font.family: theme.persianFontFamily
                                }
                            }
                        }

                        Rectangle {
                            Layout.preferredHeight: 29
                            Layout.preferredWidth: anyBtnTxt.implicitWidth + 16
                            radius: 8
                            color: anyBtnA.containsMouse ? theme.hover : Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.55)
                            border.width: 1; border.color: theme.hairline
                            Text {
                                id: anyBtnTxt
                                anchors.centerIn: parent
                                text: i18n.s.anytime
                                color: theme.textSecondary
                                font.pixelSize: 10
                                font.family: theme.persianFontFamily
                            }
                            MouseArea {
                                id: anyBtnA; anchors.fill: parent; hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    if (tdInput.text.trim().length > 0) {
                                        plannerModule.addTodo(tdInput.text.trim(), true)
                                        tdInput.text = ""
                                    }
                                }
                            }
                        }
                    }
                }

                // -------------------------------------------------------------
                // TAB 3: DAILY NOTE STUDIO
                // -------------------------------------------------------------
                Rectangle {
                    visible: root.rightTab === "note"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    radius: 10
                    color: theme.inputBg
                    border.width: 1
                    border.color: noteArea.activeFocus ? theme.accent : theme.hairline

                    TextArea {
                        id: noteArea
                        anchors.fill: parent
                        anchors.margins: 8
                        text: plannerModule.selectedNote
                        color: theme.textPrimary
                        placeholderText: i18n.s.notePlaceholder + plannerModule.selectedDateHeading + "..."
                        placeholderTextColor: theme.textTertiary
                        wrapMode: TextArea.Wrap
                        font.pixelSize: 12
                        font.family: theme.persianFontFamily
                        horizontalAlignment: i18n.isRtl ? Text.AlignRight : Text.AlignLeft
                        background: null
                        selectByMouse: true
                        onActiveFocusChanged: {
                            appController.textInputActive = activeFocus
                            if (activeFocus) appController.activateWindow()
                        }
                        Component.onDestruction: if (activeFocus) appController.textInputActive = false
                        onTextChanged: if (text !== plannerModule.selectedNote) plannerModule.selectedNote = text
                    }
                }
            }
        }
        }
    }
}
