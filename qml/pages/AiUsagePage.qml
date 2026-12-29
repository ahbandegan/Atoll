import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../components"

Item {
    id: root

    LayoutMirroring.enabled: false
    LayoutMirroring.childrenInherit: false

    property bool configuringKeys: false
    property bool showingToolPicker: false

    ColumnLayout {
        anchors.fill: parent
        spacing: 8

        // =====================================================================
        // TOP TOOLBAR: Tool Filter Pills | Refresh | Used/Left | API Keys | Details
        // =====================================================================
        RowLayout {
            visible: !aiUsageModule.showingDetails
            Layout.fillWidth: true
            spacing: 6

            // Toggle visible AI provider columns
            Rectangle {
                Layout.preferredHeight: 25
                Layout.preferredWidth: tfRow.implicitWidth + 14
                radius: 8
                color: root.showingToolPicker ? theme.fillSelected : theme.fill
                border.width: 1
                border.color: root.showingToolPicker ? theme.accent : theme.hairline
                Row {
                    id: tfRow
                    anchors.centerIn: parent
                    spacing: 5
                    AtollIcon { name: "ai"; width: 12; height: 12; color: root.showingToolPicker ? theme.accent : theme.textSecondary; anchors.verticalCenter: parent.verticalCenter }
                    Text {
                        text: i18n.s.aiToolsFilter + " (" + i18n.digits(String(aiUsageModule.enabledTools.length)) + ")"
                        color: root.showingToolPicker ? theme.textPrimary : theme.textSecondary
                        font.pixelSize: 10
                        font.weight: root.showingToolPicker ? Font.DemiBold : Font.Normal
                        font.family: theme.persianFontFamily
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }
                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        root.showingToolPicker = !root.showingToolPicker
                        if (root.showingToolPicker) root.configuringKeys = false
                    }
                }
            }

            // Used % vs Remaining % Pill
            Rectangle {
                Layout.preferredHeight: 25
                Layout.preferredWidth: modeTxt.implicitWidth + 14
                radius: 8
                color: modeMa.containsMouse ? theme.hover : theme.fill
                border.width: 1; border.color: theme.hairline
                Text {
                    id: modeTxt
                    anchors.centerIn: parent
                    text: settings.quotaDisplayMode === "used" ? i18n.s.showingUsed : i18n.s.showingRemaining
                    color: theme.textSecondary
                    font.pixelSize: 10
                    font.family: theme.persianFontFamily
                }
                MouseArea {
                    id: modeMa; anchors.fill: parent; hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: settings.quotaDisplayMode = (settings.quotaDisplayMode === "used" ? "remaining" : "used")
                }
            }

            // Encrypted API Keys Toggle Pill
            Rectangle {
                Layout.preferredHeight: 25
                Layout.preferredWidth: keyTxt.implicitWidth + 14
                radius: 8
                color: root.configuringKeys ? theme.fillSelected : (keyMa.containsMouse ? theme.hover : theme.fill)
                border.width: 1
                border.color: root.configuringKeys ? theme.accent : theme.hairline
                Text {
                    id: keyTxt
                    anchors.centerIn: parent
                    text: root.configuringKeys ? i18n.s.hideApiKeys : i18n.s.apiKeys
                    color: root.configuringKeys ? theme.textPrimary : theme.textSecondary
                    font.pixelSize: 10
                    font.family: theme.persianFontFamily
                }
                MouseArea {
                    id: keyMa; anchors.fill: parent; hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        root.configuringKeys = !root.configuringKeys
                        if (root.configuringKeys) root.showingToolPicker = false
                    }
                }
            }

            Item { Layout.fillWidth: true }

            // Refresh Now
            Rectangle {
                Layout.preferredWidth: 25; Layout.preferredHeight: 25; radius: 8
                color: aiRefA.containsMouse ? theme.hover : theme.fill
                border.width: 1; border.color: theme.hairline
                AtollIcon { anchors.centerIn: parent; width: 12.5; height: 12.5; name: "refresh"; color: theme.textSecondary }
                MouseArea { id: aiRefA; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: aiUsageModule.refreshAll() }
            }

            // Model Breakdown Button
            Rectangle {
                Layout.preferredHeight: 25
                Layout.preferredWidth: mdTxt.implicitWidth + 14
                radius: 8
                color: mdMa.containsMouse ? theme.hover : theme.fill
                border.width: 1; border.color: theme.hairline
                Text {
                    id: mdTxt
                    anchors.centerIn: parent
                    text: i18n.s.modelDetails
                    color: theme.accent
                    font.pixelSize: 10
                    font.weight: Font.DemiBold
                    font.family: theme.persianFontFamily
                }
                MouseArea {
                    id: mdMa; anchors.fill: parent; hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        aiUsageModule.detailsToolFilter = "all"
                        aiUsageModule.showingDetails = true
                    }
                }
            }
        }

        // Collapsible AI Tool Column Selector Bar
        Rectangle {
            visible: root.showingToolPicker && !aiUsageModule.showingDetails
            Layout.fillWidth: true
            height: 36; radius: 10
            color: theme.fill
            border.width: 1; border.color: theme.outline

            Flickable {
                id: toolPickFlick
                anchors.fill: parent
                anchors.margins: 6
                contentWidth: toolToggleRow.implicitWidth
                contentHeight: height
                clip: true
                boundsBehavior: Flickable.StopAtBounds

                Row {
                    id: toolToggleRow
                    height: toolPickFlick.height
                    spacing: 5
                    Repeater {
                        model: [
                            { id: "claude",      lbl: "Claude" },
                            { id: "codex",       lbl: "Codex" },
                            { id: "antigravity", lbl: "Antigravity" },
                            { id: "grokBuild",   lbl: "Grok" },
                            { id: "opencode",    lbl: "OpenCode" },
                            { id: "deepseek",    lbl: "DeepSeek" },
                            { id: "openrouter",  lbl: "OpenRouter" }
                        ]
                        delegate: Rectangle {
                            readonly property bool on: aiUsageModule.enabledTools.indexOf(modelData.id) !== -1
                            height: 23
                            width: ttTxt.implicitWidth + 16
                            radius: 7
                            color: on ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.18) : theme.surface
                            border.width: 1
                            border.color: on ? theme.accent : theme.hairline
                            Text {
                                id: ttTxt
                                anchors.centerIn: parent
                                text: modelData.lbl
                                color: on ? theme.textPrimary : theme.textTertiary
                                font.pixelSize: 10
                                font.weight: on ? Font.DemiBold : Font.Normal
                            }
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: aiUsageModule.toggleColumnEnabled(modelData.id)
                            }
                        }
                    }
                }
            }
        }

        // Collapsible Encrypted API Key Drawer
        Rectangle {
            visible: root.configuringKeys && !aiUsageModule.showingDetails
            Layout.fillWidth: true
            height: 64
            radius: 11
            color: theme.fill
            border.width: 1; border.color: theme.outline

            RowLayout {
                anchors.fill: parent
                anchors.margins: 9
                spacing: 10

                ColumnLayout {
                    Layout.fillWidth: true; spacing: 4
                    Text { text: "DeepSeek API Key"; color: theme.textSecondary; font.pixelSize: 10 }
                    RowLayout {
                        spacing: 6
                        Rectangle {
                            Layout.fillWidth: true; height: 25; radius: 7; color: theme.inputBg
                            border.width: 1; border.color: dsKey.activeFocus ? theme.accent : theme.hairline
                            TextInput {
                                id: dsKey
                                anchors.fill: parent; anchors.margins: 5
                                echoMode: TextInput.Password
                                color: theme.textPrimary; font.pixelSize: 11
                                selectByMouse: true; clip: true
                                onActiveFocusChanged: {
                                    appController.textInputActive = activeFocus
                                    if (activeFocus) appController.activateWindow()
                                }
                                Component.onDestruction: if (activeFocus) appController.textInputActive = false
                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: aiUsageModule.hasApiKey("deepseek") ? i18n.s.savedEncrypted : "sk-..."
                                    color: aiUsageModule.hasApiKey("deepseek") ? theme.success : theme.textTertiary
                                    visible: dsKey.text.length === 0
                                    font.pixelSize: 10; font.family: theme.persianFontFamily
                                }
                            }
                        }
                        Rectangle {
                            height: 25; width: sv1.implicitWidth + 14; radius: 7; color: theme.accent
                            Text { id: sv1; anchors.centerIn: parent; text: i18n.s.save; color: theme.onAccent; font.pixelSize: 10; font.weight: Font.DemiBold; font.family: theme.persianFontFamily }
                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: { aiUsageModule.setApiKey("deepseek", dsKey.text); dsKey.text = ""; dsKey.focus = false } }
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
                            Layout.fillWidth: true; height: 25; radius: 7; color: theme.inputBg
                            border.width: 1; border.color: orKey.activeFocus ? theme.accent : theme.hairline
                            TextInput {
                                id: orKey
                                anchors.fill: parent; anchors.margins: 5
                                echoMode: TextInput.Password
                                color: theme.textPrimary; font.pixelSize: 11
                                selectByMouse: true; clip: true
                                onActiveFocusChanged: {
                                    appController.textInputActive = activeFocus
                                    if (activeFocus) appController.activateWindow()
                                }
                                Component.onDestruction: if (activeFocus) appController.textInputActive = false
                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: aiUsageModule.hasApiKey("openrouter") ? i18n.s.savedEncrypted : "sk-or-v1-..."
                                    color: aiUsageModule.hasApiKey("openrouter") ? theme.success : theme.textTertiary
                                    visible: orKey.text.length === 0
                                    font.pixelSize: 10; font.family: theme.persianFontFamily
                                }
                            }
                        }
                        Rectangle {
                            height: 25; width: sv2.implicitWidth + 14; radius: 7; color: theme.accent
                            Text { id: sv2; anchors.centerIn: parent; text: i18n.s.save; color: theme.onAccent; font.pixelSize: 10; font.weight: Font.DemiBold; font.family: theme.persianFontFamily }
                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: { aiUsageModule.setApiKey("openrouter", orKey.text); orKey.text = ""; orKey.focus = false } }
                        }
                    }
                }
            }
        }

        // =====================================================================
        // MAIN VIEW: Horizontal Glass Studio Cards per AI Provider
        // =====================================================================
        Flickable {
            id: aiColsFlick
            visible: !aiUsageModule.showingDetails
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentWidth: Math.max(width, aiUsageModule.columns.length * 144)
            contentHeight: height
            boundsBehavior: Flickable.StopAtBounds

            RowLayout {
                id: colsRow
                width: aiColsFlick.contentWidth
                height: aiColsFlick.height
                spacing: 8

                Repeater {
                    model: aiUsageModule.columns
                    delegate: Rectangle {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.minimumWidth: 136
                        radius: 13
                        color: theme.fill
                        border.width: 1
                        border.color: modelData.connected
                                      ? Qt.rgba(modelData.color.r, modelData.color.g, modelData.color.b, 0.28)
                                      : theme.hairline

                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 11
                            spacing: 9

                            // Header: Status Dot + Provider Name + Plan Badge
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 6

                                Rectangle {
                                    width: 7; height: 7; radius: 3.5
                                    color: modelData.connected ? modelData.color : theme.textTertiary
                                    opacity: modelData.connected ? 1.0 : 0.45
                                }

                                Text {
                                    Layout.fillWidth: true
                                    text: modelData.displayName
                                    color: theme.textPrimary
                                    font.pixelSize: 15
                                    font.weight: Font.DemiBold
                                    elide: Text.ElideRight
                                }

                                Rectangle {
                                    visible: modelData.planName.length > 0 && modelData.planName.toLowerCase() !== modelData.displayName.toLowerCase()
                                    Layout.preferredHeight: 18
                                    Layout.preferredWidth: Math.min(72, planLbl.implicitWidth + 10)
                                    radius: 5
                                    color: Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.55)
                                    border.width: 1
                                    border.color: theme.hairline
                                    Text {
                                        id: planLbl
                                        anchors.centerIn: parent
                                        text: modelData.planName
                                        color: theme.textSecondary
                                        font.pixelSize: 10
                                        elide: Text.ElideRight
                                        width: parent.width - 6
                                        horizontalAlignment: Text.AlignHCenter
                                    }
                                }
                            }

                            // Quota Progress Blocks (scrollable if provider exposes many quotas)
                            Flickable {
                                id: quotaFlick
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                visible: modelData.quotas.length > 0
                                contentWidth: width
                                contentHeight: quotaCol.implicitHeight
                                clip: true
                                interactive: contentHeight > height
                                boundsBehavior: Flickable.StopAtBounds

                                ColumnLayout {
                                    id: quotaCol
                                    width: quotaFlick.width
                                    spacing: 10

                                    Repeater {
                                        model: modelData.quotas
                                        delegate: ColumnLayout {
                                            Layout.fillWidth: true
                                            spacing: 3

                                            Text {
                                                text: modelData.label
                                                color: theme.textSecondary
                                                font.pixelSize: 10
                                            }

                                            RowLayout {
                                                Layout.fillWidth: true
                                                spacing: 4
                                                Text {
                                                    text: i18n.digits(modelData.valueText)
                                                    color: theme.textPrimary
                                                    font.pixelSize: 16
                                                    font.weight: Font.DemiBold
                                                    font.family: theme.persianFontFamily
                                                }
                                                Text {
                                                    visible: modelData.percent >= 0
                                                    text: settings.quotaDisplayMode === "used" ? i18n.s.used : i18n.s.left
                                                    color: theme.textTertiary
                                                    font.pixelSize: 10
                                                    font.family: theme.persianFontFamily
                                                    Layout.alignment: Qt.AlignBottom
                                                    Layout.bottomMargin: 2
                                                }
                                                Item { Layout.fillWidth: true }
                                                Text {
                                                    visible: modelData.resetText.length > 0
                                                    text: i18n.digits(modelData.resetText)
                                                    color: theme.textTertiary
                                                    font.pixelSize: 10
                                                    Layout.alignment: Qt.AlignBottom
                                                    Layout.bottomMargin: 2
                                                }
                                            }

                                            Rectangle {
                                                visible: modelData.percent >= 0
                                                Layout.fillWidth: true
                                                height: 5; radius: 2.5
                                                color: theme.track
                                                Rectangle {
                                                    height: parent.height; radius: parent.radius
                                                    width: parent.width * Math.max(0.02, Math.min(1, modelData.percent / 100.0))
                                                    color: modelData.barColor
                                                }
                                            }
                                        }
                                    }
                                }
                            }

                            // Disconnected / Local Sync Status
                            ColumnLayout {
                                visible: modelData.quotas.length === 0
                                Layout.fillWidth: true
                                spacing: 4
                                Text {
                                    text: modelData.connected
                                          ? (modelData.hasUsage ? i18n.s.localUsageSynced : (modelData.status === "Local daemon active" ? i18n.s.localDaemonActive : modelData.status))
                                          : i18n.s.notConnected
                                    color: modelData.connected ? theme.textSecondary : theme.textTertiary
                                    font.pixelSize: 12
                                    font.weight: Font.Medium
                                    font.family: theme.persianFontFamily
                                }
                                Text {
                                    visible: !modelData.connected
                                    text: i18n.s.signInLocally
                                    color: theme.textTertiary
                                    opacity: 0.78
                                    font.pixelSize: 10
                                    font.family: theme.persianFontFamily
                                    wrapMode: Text.WordWrap
                                    Layout.fillWidth: true
                                }
                            }

                            Item { Layout.fillHeight: modelData.quotas.length === 0 }

                            // Footer Card: Today & Week Totals
                            Rectangle {
                                Layout.fillWidth: true
                                height: 42; radius: 8
                                color: footMa.containsMouse ? theme.hover : Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.45)
                                border.width: 1; border.color: theme.hairline

                                ColumnLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 8; anchors.rightMargin: 8
                                    anchors.topMargin: 4; anchors.bottomMargin: 4
                                    spacing: 2

                                    RowLayout {
                                        Layout.fillWidth: true
                                        Text { text: i18n.s.today; color: theme.textTertiary; font.pixelSize: 10; font.family: theme.persianFontFamily; Layout.preferredWidth: 38 }
                                        Text { text: modelData.hasUsage ? i18n.digits(modelData.todayTokensText) : "—"; color: theme.textSecondary; font.pixelSize: 10 }
                                        Item { Layout.fillWidth: true }
                                        Text { text: modelData.hasUsage ? i18n.digits(modelData.todayCostText) : ""; color: theme.textPrimary; font.pixelSize: 11; font.weight: Font.DemiBold }
                                    }
                                    RowLayout {
                                        Layout.fillWidth: true
                                        Text { text: i18n.s.week; color: theme.textTertiary; font.pixelSize: 10; font.family: theme.persianFontFamily; Layout.preferredWidth: 38 }
                                        Text { text: modelData.hasUsage ? i18n.digits(modelData.weekTokensText) : "—"; color: theme.textSecondary; font.pixelSize: 10 }
                                        Item { Layout.fillWidth: true }
                                        Text { text: modelData.hasUsage ? i18n.digits(modelData.weekCostText) : ""; color: theme.textSecondary; font.pixelSize: 10 }
                                    }
                                }

                                MouseArea {
                                    id: footMa
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: {
                                        aiUsageModule.detailsToolFilter = modelData.id
                                        aiUsageModule.showingDetails = true
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }

        // =====================================================================
        // MODEL DETAILS SUB-VIEW STUDIO CARD
        // =====================================================================
        Rectangle {
            visible: aiUsageModule.showingDetails
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: 14
            color: theme.fill
            border.width: 1; border.color: theme.hairline

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 12
                spacing: 8

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Rectangle {
                        height: 25
                        width: bkRow.implicitWidth + 14
                        radius: 7
                        color: bkMa.containsMouse ? theme.hover : theme.surface
                        border.width: 1; border.color: theme.hairline
                        Row {
                            id: bkRow
                            anchors.centerIn: parent; spacing: 4
                            AtollIcon { name: "chevron-left"; width: 11; height: 11; color: theme.textPrimary; anchors.verticalCenter: parent.verticalCenter }
                            Text { text: i18n.s.back; color: theme.textPrimary; font.pixelSize: 10; font.family: theme.persianFontFamily; anchors.verticalCenter: parent.verticalCenter }
                        }
                        MouseArea {
                            id: bkMa; anchors.fill: parent; hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                aiUsageModule.showingDetails = false
                                aiUsageModule.detailsToolFilter = "all"
                            }
                        }
                    }

                    Text {
                        text: i18n.s.modelBreakdown
                        color: theme.textPrimary
                        font.pixelSize: 14
                        font.weight: Font.DemiBold
                        font.family: theme.persianFontFamily
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }

                    Rectangle {
                        height: 25
                        width: pdRow.implicitWidth + 6
                        radius: 8
                        color: theme.switchFill
                        border.width: 1; border.color: theme.hairline
                        Row {
                            id: pdRow
                            anchors.centerIn: parent; spacing: 2
                            Repeater {
                                model: [
                                    { id: "today", label: i18n.s.today },
                                    { id: "week",  label: i18n.s.days7 }
                                ]
                                delegate: Rectangle {
                                    height: 21
                                    width: Math.max(52, pdTxt.implicitWidth + 14)
                                    radius: 6
                                    color: aiUsageModule.detailsPeriod === modelData.id ? theme.fillSelected : "transparent"
                                    Text {
                                        id: pdTxt
                                        anchors.centerIn: parent
                                        text: modelData.label
                                        color: aiUsageModule.detailsPeriod === modelData.id ? theme.textPrimary : theme.textSecondary
                                        font.pixelSize: 10
                                        font.weight: aiUsageModule.detailsPeriod === modelData.id ? Font.DemiBold : Font.Normal
                                        font.family: theme.persianFontFamily
                                    }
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

                    delegate: Rectangle {
                        width: ListView.view.width
                        height: 30; radius: 8
                        color: Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.42)
                        border.width: 1; border.color: theme.hairline

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 10; anchors.rightMargin: 10
                            spacing: 10
                            Text {
                                text: modelData.model
                                color: theme.textPrimary
                                font.pixelSize: 12
                                font.weight: Font.Medium
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                            }
                            Text {
                                text: i18n.s.inTokens + " " + i18n.digits(modelData.inputText)
                                color: theme.textTertiary
                                font.pixelSize: 10
                                font.family: theme.persianFontFamily
                            }
                            Text {
                                text: i18n.s.outTokens + " " + i18n.digits(modelData.outputText)
                                color: theme.textTertiary
                                font.pixelSize: 10
                                font.family: theme.persianFontFamily
                            }
                            Text {
                                text: i18n.digits(modelData.sharePercent.toFixed(0) + "%")
                                color: theme.textSecondary
                                font.pixelSize: 10
                                Layout.preferredWidth: 36
                                horizontalAlignment: Text.AlignRight
                            }
                            Text {
                                text: i18n.digits(modelData.costText)
                                color: theme.accent
                                font.pixelSize: 12
                                font.weight: Font.DemiBold
                                Layout.preferredWidth: 56
                                horizontalAlignment: Text.AlignRight
                            }
                        }
                    }

                    Text {
                        anchors.centerIn: parent
                        visible: aiUsageModule.modelDetails.length === 0
                        text: i18n.s.noModelRecords
                        color: theme.textTertiary
                        font.pixelSize: 12
                        font.family: theme.persianFontFamily
                    }
                }
            }
        }
    }
}
