import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../components"

Item {
    id: root

    readonly property bool narrow: width < 580
    property string rightTab: "events" // events | todos | note
    property bool addingEvent: false

    GridLayout {
        anchors.fill: parent
        columns: root.narrow ? 1 : 3
        columnSpacing: 16
        rowSpacing: 10

        // LEFT: Clean Borderless 6-Week Month Calendar (matches BrimDeck planner.png)
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredWidth: root.narrow ? parent.width : 254
            Layout.maximumWidth: root.narrow ? parent.width : 280
            spacing: 8

            RowLayout {
                Layout.fillWidth: true
                Text {
                    text: plannerModule.monthTitle
                    color: theme.textPrimary
                    font.pixelSize: 14; font.weight: Font.Medium
                }
                Item { Layout.fillWidth: true }
                Rectangle {
                    width: 24; height: 24; radius: 6; color: prevM.containsMouse ? theme.hover : "transparent"
                    AtollIcon { anchors.centerIn: parent; width: 12; height: 12; name: "chevron-left"; color: theme.textSecondary }
                    MouseArea { id: prevM; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: plannerModule.prevMonth() }
                }
                Rectangle {
                    width: 24; height: 24; radius: 6; color: nextM.containsMouse ? theme.hover : "transparent"
                    AtollIcon { anchors.centerIn: parent; width: 12; height: 12; name: "chevron-right"; color: theme.textSecondary }
                    MouseArea { id: nextM; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: plannerModule.nextMonth() }
                }
            }

            GridLayout {
                Layout.fillWidth: true
                columns: 7
                columnSpacing: 2
                Repeater {
                    model: ["Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"]
                    Text {
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        text: modelData
                        color: theme.textTertiary
                        font.pixelSize: 10
                    }
                }
            }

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
                        color: modelData.isSelected ? theme.fillSelected
                               : (dayA.containsMouse ? theme.hover : "transparent")
                        border.width: modelData.isSelected ? 1 : 0
                        border.color: theme.accent

                        Column {
                            anchors.centerIn: parent
                            spacing: 2
                            Text {
                                anchors.horizontalCenter: parent.horizontalCenter
                                text: String(modelData.day)
                                color: modelData.isToday ? theme.accent
                                       : (modelData.inMonth ? theme.textPrimary : theme.textTertiary)
                                opacity: modelData.inMonth ? 1.0 : 0.42
                                font.pixelSize: 12
                                font.weight: (modelData.isToday || modelData.isSelected) ? Font.DemiBold : Font.Normal
                            }
                            Row {
                                anchors.horizontalCenter: parent.horizontalCenter
                                spacing: 3
                                Rectangle { visible: modelData.hasEvent; width: 4.5; height: 4.5; radius: 2.25; color: theme.working }
                                Rectangle { visible: modelData.hasUnfinishedTodo; width: 4.5; height: 4.5; radius: 2.25; color: "transparent"; border.width: 1; border.color: theme.textSecondary }
                                Rectangle { visible: modelData.hasNote; width: 5; height: 1.5; radius: 0.75; color: theme.textTertiary; anchors.verticalCenter: parent.verticalCenter }
                            }
                        }

                        MouseArea {
                            id: dayA; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                            onClicked: plannerModule.selectedDate = modelData.iso
                        }
                    }
                }
            }
        }

        // Center 1px Vertical Hairline
        Rectangle {
            visible: !root.narrow
            Layout.fillHeight: true
            Layout.topMargin: 4; Layout.bottomMargin: 4
            width: 1
            color: theme.hairline
        }

        // RIGHT: Day Agenda — Events | To-dos | Note
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 10

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Text { text: plannerModule.selectedDate; color: theme.textPrimary; font.pixelSize: 14; font.weight: Font.Medium }
                Text {
                    text: "Today"
                    color: theme.textTertiary; font.pixelSize: 11
                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: plannerModule.goToday() }
                }
                Item { Layout.fillWidth: true }

                Rectangle {
                    height: 26; width: 176; radius: 8; color: theme.switchFill; border.width: 1; border.color: theme.hairline
                    Row {
                        anchors.centerIn: parent; spacing: 2
                        Repeater {
                            model: [
                                { id: "events", label: "Events" },
                                { id: "todos",  label: "To-dos" },
                                { id: "note",   label: "Note" }
                            ]
                            delegate: Rectangle {
                                height: 22; width: 56; radius: 6
                                color: root.rightTab === modelData.id ? theme.fillSelected : "transparent"
                                Text { anchors.centerIn: parent; text: modelData.label; color: root.rightTab === modelData.id ? theme.textPrimary : theme.textTertiary; font.pixelSize: 10 }
                                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: { root.rightTab = modelData.id; root.addingEvent = false } }
                            }
                        }
                    }
                }
            }

            // EVENTS TIMELINE
            ColumnLayout {
                visible: root.rightTab === "events"
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 8

                // Inline Add Event Panel
                Rectangle {
                    visible: root.addingEvent
                    Layout.fillWidth: true; height: 74; radius: 10
                    color: theme.fill; border.width: 1; border.color: theme.outline

                    ColumnLayout {
                        anchors.fill: parent; anchors.margins: 8; spacing: 6
                        RowLayout {
                            Layout.fillWidth: true; spacing: 6
                            Rectangle {
                                Layout.fillWidth: true; height: 24; radius: 6; color: theme.inputBg
                                TextInput {
                                    id: evTitle; anchors.fill: parent; anchors.margins: 4; color: theme.textPrimary; font.pixelSize: 12
                                    Text { text: "Event title..."; color: theme.textTertiary; visible: evTitle.text.length === 0; font.pixelSize: 12 }
                                }
                            }
                            Rectangle {
                                width: 50; height: 24; radius: 6; color: theme.inputBg
                                TextInput { id: evStart; anchors.fill: parent; anchors.margins: 4; text: "10:00"; color: theme.textPrimary; font.pixelSize: 11 }
                            }
                            Rectangle {
                                width: 50; height: 24; radius: 6; color: theme.inputBg
                                TextInput { id: evEnd; anchors.fill: parent; anchors.margins: 4; text: "11:00"; color: theme.textPrimary; font.pixelSize: 11 }
                            }
                        }
                        RowLayout {
                            Layout.fillWidth: true; spacing: 6
                            ComboBox { id: repCombo; model: ["none", "daily", "weekdays", "weekly", "monthly", "yearly"]; Layout.preferredWidth: 96; Layout.preferredHeight: 24 }
                            Item { Layout.fillWidth: true }
                            Rectangle {
                                height: 24; width: 54; radius: 6; color: theme.fillSelected
                                Text { anchors.centerIn: parent; text: "Cancel"; color: theme.textSecondary; font.pixelSize: 10 }
                                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: root.addingEvent = false }
                            }
                            Rectangle {
                                height: 24; width: 54; radius: 6; color: theme.accent
                                Text { anchors.centerIn: parent; text: "Save"; color: theme.onAccent; font.pixelSize: 10; font.weight: Font.DemiBold }
                                MouseArea {
                                    anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                                    onClicked: { plannerModule.addEvent(evTitle.text, evStart.text, evEnd.text, false, repCombo.currentText, 10); evTitle.text = ""; root.addingEvent = false }
                                }
                            }
                        }
                    }
                }

                ListView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: 8
                    model: plannerModule.selectedEvents

                    delegate: RowLayout {
                        width: ListView.view.width
                        spacing: 10
                        opacity: modelData.ended ? 0.50 : 1.0

                        Text {
                            text: modelData.timeRange
                            color: theme.textSecondary; font.pixelSize: 11
                            Layout.preferredWidth: 74; horizontalAlignment: Text.AlignRight
                        }
                        Rectangle {
                            width: 2.5; height: 28; radius: 1.25
                            color: modelData.ongoing ? theme.working : (modelData.ended ? theme.textTertiary : theme.accent)
                        }
                        ColumnLayout {
                            Layout.fillWidth: true; spacing: 2
                            Text { text: modelData.title; color: theme.textPrimary; font.pixelSize: 12; font.weight: Font.Medium; elide: Text.ElideRight; Layout.fillWidth: true }
                            Text {
                                text: modelData.ongoing ? "In progress" : (modelData.ended ? "Ended" : (modelData.repeatRule !== "none" ? ("Repeats " + modelData.repeatRule) : "Scheduled"))
                                color: modelData.ongoing ? theme.working : theme.textTertiary
                                font.pixelSize: 10
                            }
                        }
                        AtollIcon {
                            name: "close"; width: 12; height: 12; color: theme.textTertiary
                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: plannerModule.deleteEvent(modelData.id) }
                        }
                    }

                    Text {
                        anchors.centerIn: parent
                        visible: plannerModule.selectedEvents.length === 0 && !root.addingEvent
                        text: "No events scheduled"
                        color: theme.textTertiary; font.pixelSize: 12
                    }
                }

                // Bottom "+ Add event" bar matching BrimDeck planner.png
                Rectangle {
                    visible: !root.addingEvent
                    Layout.fillWidth: true; height: 32; radius: 9
                    color: addEvA.containsMouse ? theme.hover : theme.fill
                    Row {
                        anchors.verticalCenter: parent.verticalCenter; anchors.left: parent.left; anchors.leftMargin: 12; spacing: 8
                        AtollIcon { name: "plus"; width: 13; height: 13; color: theme.textSecondary; anchors.verticalCenter: parent.verticalCenter }
                        Text { text: "Add event"; color: theme.textSecondary; font.pixelSize: 12; anchors.verticalCenter: parent.verticalCenter }
                    }
                    MouseArea { id: addEvA; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: root.addingEvent = true }
                }
            }

            // TO-DOS VIEW
            ColumnLayout {
                visible: root.rightTab === "todos"
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 8

                ListView {
                    Layout.fillWidth: true; Layout.fillHeight: true; clip: true; spacing: 4
                    model: plannerModule.selectedTodos
                    delegate: Rectangle {
                        width: ListView.view.width; height: 32; radius: 7; color: tdA.containsMouse ? theme.hover : "transparent"
                        RowLayout {
                            anchors.fill: parent; anchors.leftMargin: 6; anchors.rightMargin: 6; spacing: 8
                            Rectangle {
                                width: 16; height: 16; radius: 4
                                color: modelData.done ? theme.accent : "transparent"
                                border.width: 1.5; border.color: modelData.done ? theme.accent : theme.outline
                                AtollIcon { visible: modelData.done; anchors.centerIn: parent; width: 10; height: 10; name: "check"; color: theme.onAccent }
                                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: plannerModule.toggleTodo(modelData.id) }
                            }
                            Text {
                                text: modelData.title
                                color: modelData.done ? theme.textTertiary : theme.textPrimary
                                font.strikeout: modelData.done; font.pixelSize: 12
                                elide: Text.ElideRight; Layout.fillWidth: true
                            }
                            Text { visible: modelData.anytime; text: "Anytime"; color: theme.caution; font.pixelSize: 10 }
                            AtollIcon {
                                visible: tdA.containsMouse; name: "close"; width: 12; height: 12; color: theme.textTertiary
                                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: plannerModule.deleteTodo(modelData.id) }
                            }
                        }
                        MouseArea { id: tdA; anchors.fill: parent; hoverEnabled: true; z: -1 }
                    }
                }

                RowLayout {
                    Layout.fillWidth: true; spacing: 6
                    Rectangle {
                        Layout.fillWidth: true; height: 30; radius: 8; color: theme.inputBg; border.width: 1; border.color: theme.hairline
                        TextInput {
                            id: tdInput; anchors.fill: parent; anchors.margins: 6; color: theme.textPrimary; font.pixelSize: 12
                            onAccepted: { plannerModule.addTodo(text, false); text = "" }
                            Text { text: "Add a to-do and press Enter..."; color: theme.textTertiary; visible: tdInput.text.length === 0; font.pixelSize: 12 }
                        }
                    }
                    Rectangle {
                        height: 30; width: 68; radius: 8; color: theme.fill
                        Text { anchors.centerIn: parent; text: "Anytime"; color: theme.textSecondary; font.pixelSize: 10 }
                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: { plannerModule.addTodo(tdInput.text, true); tdInput.text = "" } }
                    }
                }
            }

            // DAILY NOTE VIEW
            Rectangle {
                visible: root.rightTab === "note"
                Layout.fillWidth: true; Layout.fillHeight: true; radius: 10
                color: theme.fill
                TextArea {
                    anchors.fill: parent; anchors.margins: 6
                    text: plannerModule.selectedNote
                    color: theme.textPrimary
                    placeholderText: "Write your note for " + plannerModule.selectedDate + "..."
                    placeholderTextColor: theme.textTertiary
                    wrapMode: TextArea.Wrap; font.pixelSize: 12
                    background: null
                    onTextChanged: if (text !== plannerModule.selectedNote) plannerModule.selectedNote = text
                }
            }
        }
    }
}
