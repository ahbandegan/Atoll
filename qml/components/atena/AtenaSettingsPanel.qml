import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../"

Rectangle {
    id: root

    property string ollamaUrl: "http://127.0.0.1:11434"
    property string systemPrompt: ""
    property real temperature: 0.7
    property real topP: 0.9
    property int numCtx: 8192
    property string keepAlive: "5m"
    property bool thinkingEnabled: true

    signal settingsSaved(var settingsMap)
    signal closeRequested()

    function loadFromController() {
        urlField.text = root.ollamaUrl
        sysPromptArea.text = root.systemPrompt
        tempSlider.value = root.temperature
        topPSlider.value = root.topP
        ctxField.text = String(root.numCtx)
        keepAliveField.text = root.keepAlive
        root.localThinking = root.thinkingEnabled
    }

    property bool localThinking: true

    onVisibleChanged: if (visible) loadFromController()
    Component.onCompleted: loadFromController()

    radius: 12
    color: theme.fill
    border.width: 1
    border.color: theme.hairline
    clip: true

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 10
        spacing: 8

        // Header
        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Image {
                Layout.preferredWidth: 22
                Layout.preferredHeight: 22
                source: "qrc:/atoll/atena-logo.png"
                sourceSize: Qt.size(44, 44)
                smooth: true
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0
                Text {
                    text: i18n.s.atenaSettingsTitle
                    font.family: theme.persianFontFamily
                    font.pixelSize: 12
                    font.weight: Font.DemiBold
                    color: theme.textPrimary
                }
                Text {
                    text: i18n.s.atenaSettingsSub
                    font.family: theme.persianFontFamily
                    font.pixelSize: 10
                    color: theme.textTertiary
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
            }

            Rectangle {
                Layout.preferredHeight: 24
                Layout.preferredWidth: cancelTxt.implicitWidth + 14
                radius: 7
                color: cancelHover.hovered ? theme.hover : Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.55)
                border.width: 1
                border.color: theme.hairline
                HoverHandler { id: cancelHover }

                Text {
                    id: cancelTxt
                    anchors.centerIn: parent
                    text: i18n.s.cancel
                    font.family: theme.persianFontFamily
                    font.pixelSize: 11
                    color: theme.textSecondary
                }
                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.closeRequested()
                }
            }

            Rectangle {
                Layout.preferredHeight: 24
                Layout.preferredWidth: saveTxt.implicitWidth + 18
                radius: 7
                color: saveHover.hovered ? Qt.lighter(theme.accent, 1.08) : theme.accent
                HoverHandler { id: saveHover }

                Text {
                    id: saveTxt
                    anchors.centerIn: parent
                    text: i18n.s.save
                    font.family: theme.persianFontFamily
                    font.pixelSize: 11
                    font.weight: Font.DemiBold
                    color: theme.onAccent
                }
                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        const parsedCtx = parseInt(ctxField.text, 10)
                        root.settingsSaved({
                            ollamaUrl: urlField.text,
                            systemPrompt: sysPromptArea.text,
                            temperature: tempSlider.value,
                            topP: topPSlider.value,
                            numCtx: isNaN(parsedCtx) ? 8192 : parsedCtx,
                            keepAlive: keepAliveField.text,
                            thinkingEnabled: root.localThinking
                        })
                        root.closeRequested()
                    }
                }
            }
        }

        Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: theme.hairline }

        // Scrollable form body
        Flickable {
            id: formFlick
            Layout.fillWidth: true
            Layout.fillHeight: true
            contentWidth: width
            contentHeight: formCol.implicitHeight + 8
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            ScrollBar.vertical: ScrollBar {
                policy: formFlick.contentHeight > formFlick.height
                        ? ScrollBar.AsNeeded
                        : ScrollBar.AlwaysOff
                implicitWidth: 5
                contentItem: Rectangle {
                    implicitWidth: 5
                    radius: 2.5
                    color: parent.pressed ? theme.accent : theme.outline
                }
                background: Item {}
            }

            ColumnLayout {
                id: formCol
                width: formFlick.width
                spacing: 10

                // Ollama URL + Thinking toggle row
                GridLayout {
                    Layout.fillWidth: true
                    columns: root.width >= 520 ? 2 : 1
                    columnSpacing: 12
                    rowSpacing: 8

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 4
                        Text {
                            text: i18n.s.atenaOllamaUrl
                            font.family: theme.persianFontFamily
                            font.pixelSize: 11
                            font.weight: Font.Medium
                            color: theme.textSecondary
                        }
                        TextField {
                            id: urlField
                            Layout.fillWidth: true
                            Layout.preferredHeight: 28
                            placeholderText: "http://127.0.0.1:11434"
                            placeholderTextColor: theme.textTertiary
                            font.family: "JetBrains Mono"
                            font.pixelSize: 11
                            color: theme.textPrimary
                            leftPadding: 9; rightPadding: 9
                            onActiveFocusChanged: {
                                appController.textInputActive = activeFocus
                                if (activeFocus) appController.activateWindow()
                            }
                            Component.onDestruction: if (activeFocus) appController.textInputActive = false
                            background: Rectangle {
                                radius: 7
                                color: theme.inputBg
                                border.width: 1
                                border.color: urlField.activeFocus ? theme.accent : theme.hairline
                            }
                        }
                    }

                    // Thinking switch card
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 46
                        radius: 8
                        color: Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.45)
                        border.width: 1
                        border.color: theme.hairline

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 10
                            spacing: 8

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 1
                                Text {
                                    text: i18n.s.atenaThinking
                                    font.family: theme.persianFontFamily
                                    font.pixelSize: 11
                                    font.weight: Font.Medium
                                    color: theme.textPrimary
                                }
                                Text {
                                    text: i18n.s.atenaThinkingDesc
                                    font.family: theme.persianFontFamily
                                    font.pixelSize: 10
                                    color: theme.textTertiary
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }
                            }

                            Rectangle {
                                width: 34; height: 19; radius: 9.5
                                color: root.localThinking ? theme.accent : theme.track
                                Behavior on color { enabled: settings.animationsEnabled; ColorAnimation { duration: 120 } }
                                Rectangle {
                                    width: 15; height: 15; radius: 7.5
                                    anchors.verticalCenter: parent.verticalCenter
                                    x: root.localThinking ? parent.width - width - 2 : 2
                                    color: root.localThinking ? theme.onAccent : theme.textPrimary
                                    Behavior on x { enabled: settings.animationsEnabled; NumberAnimation { duration: 120; easing.type: Easing.OutCubic } }
                                }
                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: root.localThinking = !root.localThinking
                                }
                            }
                        }
                    }
                }

                // Temperature & Top-P sliders
                GridLayout {
                    Layout.fillWidth: true
                    columns: root.width >= 520 ? 2 : 1
                    columnSpacing: 12
                    rowSpacing: 8

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        Text {
                            text: i18n.s.atenaTemperature + " " + tempSlider.value.toFixed(2)
                            font.family: theme.persianFontFamily
                            font.pixelSize: 11
                            color: theme.textSecondary
                            Layout.preferredWidth: 116
                        }
                        AtollSlider {
                            id: tempSlider
                            Layout.fillWidth: true
                            from: 0.0; to: 2.0; stepSize: 0.05; wheelEnabled: true
                            value: 0.7
                            onMoved: (v) => tempSlider.value = v
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        Text {
                            text: i18n.s.atenaTopP + " " + topPSlider.value.toFixed(2)
                            font.family: theme.persianFontFamily
                            font.pixelSize: 11
                            color: theme.textSecondary
                            Layout.preferredWidth: 92
                        }
                        AtollSlider {
                            id: topPSlider
                            Layout.fillWidth: true
                            from: 0.05; to: 1.0; stepSize: 0.05; wheelEnabled: true
                            value: 0.9
                            onMoved: (v) => topPSlider.value = v
                        }
                    }
                }

                // Context Size & Keep-Alive
                GridLayout {
                    Layout.fillWidth: true
                    columns: root.width >= 520 ? 2 : 1
                    columnSpacing: 12
                    rowSpacing: 8

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 4
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 6
                            Text {
                                text: i18n.s.atenaContextSize
                                font.family: theme.persianFontFamily
                                font.pixelSize: 11
                                color: theme.textSecondary
                            }
                            Item { Layout.fillWidth: true }
                            TextField {
                                id: ctxField
                                Layout.preferredWidth: 84
                                Layout.preferredHeight: 24
                                font.family: "JetBrains Mono"
                                font.pixelSize: 11
                                color: theme.textPrimary
                                horizontalAlignment: TextInput.AlignHCenter
                                validator: IntValidator { bottom: 512; top: 131072 }
                                onActiveFocusChanged: {
                                    appController.textInputActive = activeFocus
                                    if (activeFocus) appController.activateWindow()
                                }
                                Component.onDestruction: if (activeFocus) appController.textInputActive = false
                                background: Rectangle {
                                    radius: 6
                                    color: theme.inputBg
                                    border.width: 1
                                    border.color: ctxField.activeFocus ? theme.accent : theme.hairline
                                }
                            }
                        }

                        Flow {
                            Layout.fillWidth: true
                            spacing: 4
                            Repeater {
                                model: [2048, 4096, 8192, 16384, 32768]
                                delegate: Rectangle {
                                    required property int modelData
                                    readonly property bool sel: parseInt(ctxField.text, 10) === modelData
                                    height: 20
                                    width: ctxChipTxt.implicitWidth + 12
                                    radius: 6
                                    color: sel
                                           ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.22)
                                           : Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.5)
                                    border.width: 1
                                    border.color: sel ? theme.accent : theme.hairline
                                    Text {
                                        id: ctxChipTxt
                                        anchors.centerIn: parent
                                        text: (modelData / 1024) + "k"
                                        font.family: "JetBrains Mono"
                                        font.pixelSize: 10
                                        color: sel ? theme.accent : theme.textSecondary
                                    }
                                    MouseArea {
                                        anchors.fill: parent
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: ctxField.text = String(modelData)
                                    }
                                }
                            }
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 4
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 6
                            Text {
                                text: i18n.s.atenaKeepAlive
                                font.family: theme.persianFontFamily
                                font.pixelSize: 11
                                color: theme.textSecondary
                            }
                            Item { Layout.fillWidth: true }
                            TextField {
                                id: keepAliveField
                                Layout.preferredWidth: 84
                                Layout.preferredHeight: 24
                                placeholderText: "5m"
                                placeholderTextColor: theme.textTertiary
                                font.family: "JetBrains Mono"
                                font.pixelSize: 11
                                color: theme.textPrimary
                                horizontalAlignment: TextInput.AlignHCenter
                                onActiveFocusChanged: {
                                    appController.textInputActive = activeFocus
                                    if (activeFocus) appController.activateWindow()
                                }
                                Component.onDestruction: if (activeFocus) appController.textInputActive = false
                                background: Rectangle {
                                    radius: 6
                                    color: theme.inputBg
                                    border.width: 1
                                    border.color: keepAliveField.activeFocus ? theme.accent : theme.hairline
                                }
                            }
                        }

                        Flow {
                            Layout.fillWidth: true
                            spacing: 4
                            Repeater {
                                model: ["0", "5m", "15m", "1h", "-1"]
                                delegate: Rectangle {
                                    required property string modelData
                                    readonly property bool sel: keepAliveField.text === modelData
                                    height: 20
                                    width: kaChipTxt.implicitWidth + 12
                                    radius: 6
                                    color: sel
                                           ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.22)
                                           : Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.5)
                                    border.width: 1
                                    border.color: sel ? theme.accent : theme.hairline
                                    Text {
                                        id: kaChipTxt
                                        anchors.centerIn: parent
                                        text: modelData
                                        font.family: "JetBrains Mono"
                                        font.pixelSize: 10
                                        color: sel ? theme.accent : theme.textSecondary
                                    }
                                    MouseArea {
                                        anchors.fill: parent
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: keepAliveField.text = modelData
                                    }
                                }
                            }
                        }
                    }
                }

                // System Prompt
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4
                    Text {
                        text: i18n.s.atenaSystemPrompt
                        font.family: theme.persianFontFamily
                        font.pixelSize: 11
                        font.weight: Font.Medium
                        color: theme.textSecondary
                    }
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 64
                        radius: 8
                        color: theme.inputBg
                        border.width: 1
                        border.color: sysPromptArea.activeFocus ? theme.accent : theme.hairline

                        Flickable {
                            anchors.fill: parent
                            anchors.margins: 6
                            contentWidth: width
                            contentHeight: Math.max(height, sysPromptArea.implicitHeight)
                            clip: true

                            TextArea {
                                id: sysPromptArea
                                width: parent.width
                                wrapMode: TextEdit.Wrap
                                selectByMouse: true
                                font.family: theme.persianFontFamily
                                font.pixelSize: 11
                                color: theme.textPrimary
                                placeholderText: i18n.s.atenaSystemPromptPh
                                placeholderTextColor: theme.textTertiary
                                horizontalAlignment: atenaDirHelper.isRtl(text) ? TextEdit.AlignRight : TextEdit.AlignLeft
                                background: null
                                onActiveFocusChanged: {
                                    appController.textInputActive = activeFocus
                                    if (activeFocus) appController.activateWindow()
                                }
                                Component.onDestruction: if (activeFocus) appController.textInputActive = false
                            }
                        }
                    }
                }
            }
        }
    }
}
