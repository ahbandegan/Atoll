import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../components"

Item {
    id: root

    property bool configuringKeys: false

    ColumnLayout {
        anchors.fill: parent
        spacing: 8

        // Compact inline API Key drawer (only visible when toggled)
        Rectangle {
            visible: root.configuringKeys
            Layout.fillWidth: true
            height: 62
            radius: 10
            color: theme.fill
            border.width: 1; border.color: theme.outline

            RowLayout {
                anchors.fill: parent; anchors.margins: 10; spacing: 10
                ColumnLayout {
                    Layout.fillWidth: true; spacing: 4
                    Text { text: "DeepSeek API Key"; color: theme.textSecondary; font.pixelSize: 10 }
                    RowLayout {
                        spacing: 6
                        Rectangle {
                            Layout.fillWidth: true; height: 24; radius: 6; color: theme.inputBg; border.width: 1; border.color: theme.hairline
                            TextInput {
                                id: dsKey; anchors.fill: parent; anchors.margins: 5; echoMode: TextInput.Password; color: theme.textPrimary; font.pixelSize: 10
                                Text { text: aiUsageModule.hasApiKey("deepseek") ? "Saved (encrypted)" : "sk-..."; color: theme.textTertiary; visible: dsKey.text.length === 0; font.pixelSize: 10 }
                            }
                        }
                        Rectangle {
                            height: 24; width: 46; radius: 6; color: theme.accent
                            Text { anchors.centerIn: parent; text: "Save"; color: theme.onAccent; font.pixelSize: 10; font.weight: Font.DemiBold }
                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: { aiUsageModule.setApiKey("deepseek", dsKey.text); dsKey.text = "" } }
                        }
                    }
                }
                Rectangle { Layout.fillHeight: true; width: 1; color: theme.hairline }
                ColumnLayout {
                    Layout.fillWidth: true; spacing: 4
                    Text { text: "OpenRouter API Key"; color: theme.textSecondary; font.pixelSize: 10 }
                    RowLayout {
                        spacing: 6
                        Rectangle {
                            Layout.fillWidth: true; height: 24; radius: 6; color: theme.inputBg; border.width: 1; border.color: theme.hairline
                            TextInput {
                                id: orKey; anchors.fill: parent; anchors.margins: 5; echoMode: TextInput.Password; color: theme.textPrimary; font.pixelSize: 10
                                Text { text: aiUsageModule.hasApiKey("openrouter") ? "Saved (encrypted)" : "sk-or-v1-..."; color: theme.textTertiary; visible: orKey.text.length === 0; font.pixelSize: 10 }
                            }
                        }
                        Rectangle {
                            height: 24; width: 46; radius: 6; color: theme.accent
                            Text { anchors.centerIn: parent; text: "Save"; color: theme.onAccent; font.pixelSize: 10; font.weight: Font.DemiBold }
                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: { aiUsageModule.setApiKey("openrouter", orKey.text); orKey.text = "" } }
                        }
                    }
                }
            }
        }

        // MAIN VIEW: Borderless BrimDeck-style Columns Separated by 1px Vertical Hairlines
        Flickable {
            visible: !aiUsageModule.showingDetails
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentWidth: Math.max(width, colsRow.implicitWidth)
            contentHeight: height
            boundsBehavior: Flickable.StopAtBounds

            RowLayout {
                id: colsRow
                width: Math.max(parent.width, aiUsageModule.columns.length * 165)
                height: parent.height
                spacing: 0

                Repeater {
                    model: aiUsageModule.columns
                    delegate: Item {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.minimumWidth: 152

                        // Crisp 1px vertical hairline between columns
                        Rectangle {
                            visible: index > 0
                            anchors.left: parent.left
                            anchors.top: parent.top; anchors.topMargin: 4
                            anchors.bottom: parent.bottom; anchors.bottomMargin: 4
                            width: 1
                            color: theme.hairline
                        }

                        ColumnLayout {
                            anchors.fill: parent
                            anchors.leftMargin: index > 0 ? 16 : 2
                            anchors.rightMargin: 14
                            anchors.topMargin: 2
                            anchors.bottomMargin: 2
                            spacing: 10

                            // Column Header: Name + Subtle Outlined Plan Badge
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 7
                                Text {
                                    text: modelData.displayName
                                    color: theme.textPrimary
                                    font.pixelSize: 16
                                    font.weight: Font.DemiBold
                                    font.family: theme.fontFamily
                                    elide: Text.ElideRight
                                }
                                Rectangle {
                                    visible: modelData.planName.length > 0
                                    height: 18
                                    width: Math.min(82, planLbl.implicitWidth + 12)
                                    radius: 5
                                    color: "transparent"
                                    border.width: 1
                                    border.color: theme.outline
                                    Text {
                                        id: planLbl
                                        anchors.centerIn: parent
                                        text: modelData.planName
                                        color: theme.textSecondary
                                        font.pixelSize: 10
                                        elide: Text.ElideRight
                                        width: parent.width - 8
                                        horizontalAlignment: Text.AlignHCenter
                                    }
                                }
                                Item { Layout.fillWidth: true }
                            }

                            // Quota Progress Blocks
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 12
                                visible: modelData.quotas.length > 0

                                Repeater {
                                    model: modelData.quotas
                                    delegate: ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: 4

                                        Text {
                                            text: modelData.label
                                            color: theme.textSecondary
                                            font.pixelSize: 10
                                        }

                                        RowLayout {
                                            Layout.fillWidth: true
                                            spacing: 4
                                            Text {
                                                text: modelData.valueText
                                                color: theme.textPrimary
                                                font.pixelSize: 17
                                                font.weight: Font.Medium
                                            }
                                            Text {
                                                visible: modelData.percent >= 0
                                                text: settings.quotaDisplayMode === "used" ? "used" : "left"
                                                color: theme.textTertiary
                                                font.pixelSize: 10
                                                Layout.alignment: Qt.AlignBottom
                                                Layout.bottomMargin: 2
                                            }
                                            Item { Layout.fillWidth: true }
                                            Text {
                                                visible: modelData.resetText.length > 0
                                                text: "in " + modelData.resetText
                                                color: theme.textTertiary
                                                font.pixelSize: 10
                                                Layout.alignment: Qt.AlignBottom
                                                Layout.bottomMargin: 2
                                            }
                                        }

                                        // Sleek 4px rounded progress track
                                        Rectangle {
                                            visible: modelData.percent >= 0
                                            Layout.fillWidth: true
                                            height: 4.5
                                            radius: 2.25
                                            color: theme.track
                                            Rectangle {
                                                height: parent.height
                                                radius: parent.radius
                                                width: parent.width * Math.max(0.02, Math.min(1, modelData.percent / 100.0))
                                                color: modelData.barColor
                                            }
                                        }
                                    }
                                }
                            }

                            // Honest Disconnected / Waiting State
                            ColumnLayout {
                                visible: modelData.quotas.length === 0
                                Layout.fillWidth: true
                                spacing: 4
                                Row {
                                    spacing: 6
                                    Rectangle {
                                        width: 7; height: 7; radius: 3.5; anchors.verticalCenter: parent.verticalCenter
                                        color: modelData.connected ? modelData.color : theme.textTertiary
                                        opacity: modelData.connected ? 1.0 : 0.45
                                    }
                                    Text {
                                        text: modelData.connected ? (modelData.hasUsage ? "Local usage synced" : modelData.status) : "Not connected"
                                        color: modelData.connected ? theme.textSecondary : theme.textTertiary
                                        font.pixelSize: 12
                                    }
                                }
                                Text {
                                    visible: !modelData.connected
                                    text: "Sign in locally or add API key"
                                    color: theme.textTertiary
                                    opacity: 0.7
                                    font.pixelSize: 10
                                    wrapMode: Text.WordWrap
                                    Layout.fillWidth: true
                                }
                            }

                            Item { Layout.fillHeight: true }

                            // Footer: Today & Week Totals (clickable to open Model Details)
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 4

                                MouseArea {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 34
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: {
                                        aiUsageModule.detailsToolFilter = modelData.id
                                        aiUsageModule.showingDetails = true
                                    }

                                    ColumnLayout {
                                        anchors.fill: parent
                                        spacing: 3
                                        RowLayout {
                                            Layout.fillWidth: true
                                            Text { text: "Today"; color: theme.textTertiary; font.pixelSize: 10; Layout.preferredWidth: 34 }
                                            Text { text: modelData.hasUsage ? modelData.todayTokensText : "—"; color: theme.textSecondary; font.pixelSize: 10 }
                                            Item { Layout.fillWidth: true }
                                            Text { text: modelData.hasUsage ? modelData.todayCostText : ""; color: theme.textPrimary; font.pixelSize: 11; font.weight: Font.Medium }
                                            AtollIcon { name: "chevron-right"; width: 10; height: 10; color: theme.textTertiary }
                                        }
                                        RowLayout {
                                            Layout.fillWidth: true
                                            Text { text: "Week"; color: theme.textTertiary; font.pixelSize: 10; Layout.preferredWidth: 34 }
                                            Text { text: modelData.hasUsage ? modelData.weekTokensText : "—"; color: theme.textSecondary; font.pixelSize: 10 }
                                            Item { Layout.fillWidth: true }
                                            Text { text: modelData.hasUsage ? modelData.weekCostText : ""; color: theme.textSecondary; font.pixelSize: 11 }
                                            AtollIcon { name: "chevron-right"; width: 10; height: 10; color: theme.textTertiary }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }

        // MODEL DETAILS SUB-VIEW
        ColumnLayout {
            visible: aiUsageModule.showingDetails
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 8

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Rectangle {
                    height: 24; width: 64; radius: 7; color: theme.fill
                    Row {
                        anchors.centerIn: parent; spacing: 4
                        AtollIcon { name: "chevron-left"; width: 11; height: 11; color: theme.textPrimary; anchors.verticalCenter: parent.verticalCenter }
                        Text { text: "Back"; color: theme.textPrimary; font.pixelSize: 10; anchors.verticalCenter: parent.verticalCenter }
                    }
                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: { aiUsageModule.showingDetails = false; aiUsageModule.detailsToolFilter = "all" } }
                }
                Text { text: "Model Token & Cost Breakdown"; color: theme.textPrimary; font.pixelSize: 13; font.weight: Font.DemiBold }
                Item { Layout.fillWidth: true }

                Rectangle {
                    height: 24; width: 116; radius: 8; color: theme.switchFill; border.width: 1; border.color: theme.hairline
                    Row {
                        anchors.centerIn: parent; spacing: 2
                        Repeater {
                            model: [{ id: "today", label: "Today" }, { id: "week", label: "7 Days" }]
                            delegate: Rectangle {
                                height: 20; width: 54; radius: 6
                                color: aiUsageModule.detailsPeriod === modelData.id ? theme.fillSelected : "transparent"
                                Text { anchors.centerIn: parent; text: modelData.label; color: aiUsageModule.detailsPeriod === modelData.id ? theme.textPrimary : theme.textSecondary; font.pixelSize: 10 }
                                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: aiUsageModule.detailsPeriod = modelData.id }
                            }
                        }
                    }
                }
            }

            ListView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                spacing: 4
                model: aiUsageModule.modelDetails
                delegate: RowLayout {
                    width: ListView.view.width
                    height: 28
                    spacing: 12
                    Text { text: modelData.model; color: theme.textPrimary; font.pixelSize: 12; font.weight: Font.Medium; Layout.fillWidth: true; elide: Text.ElideRight }
                    Text { text: "In " + modelData.inputText; color: theme.textTertiary; font.pixelSize: 10 }
                    Text { text: "Out " + modelData.outputText; color: theme.textTertiary; font.pixelSize: 10 }
                    Text { text: modelData.sharePercent.toFixed(0) + "%"; color: theme.textSecondary; font.pixelSize: 10; Layout.preferredWidth: 36; horizontalAlignment: Text.AlignRight }
                    Text { text: modelData.costText; color: theme.accent; font.pixelSize: 12; font.weight: Font.DemiBold; Layout.preferredWidth: 58; horizontalAlignment: Text.AlignRight }
                }
                Text {
                    anchors.centerIn: parent
                    visible: aiUsageModule.modelDetails.length === 0
                    text: "No local model token records found for this period"
                    color: theme.textTertiary; font.pixelSize: 12
                }
            }
        }

        // Subtle Bottom Strip: Mode Toggle + API Keys Link
        RowLayout {
            visible: !aiUsageModule.showingDetails
            Layout.fillWidth: true
            spacing: 12
            Text {
                text: settings.quotaDisplayMode === "used" ? "Showing used %" : "Showing remaining %"
                color: theme.textTertiary; font.pixelSize: 10
                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: settings.quotaDisplayMode = (settings.quotaDisplayMode === "used" ? "remaining" : "used") }
            }
            Text {
                text: root.configuringKeys ? "Hide API Keys" : "API Keys (DeepSeek / OpenRouter)"
                color: theme.textTertiary; font.pixelSize: 10
                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: root.configuringKeys = !root.configuringKeys }
            }
            Item { Layout.fillWidth: true }
            Text {
                text: "Model details ›"
                color: theme.textSecondary; font.pixelSize: 10
                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: { aiUsageModule.detailsToolFilter = "all"; aiUsageModule.showingDetails = true } }
            }
        }
    }
}
