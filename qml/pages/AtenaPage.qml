import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../components"
import "../components/atena"

Item {
    id: root

    LayoutMirroring.enabled: false
    LayoutMirroring.childrenInherit: false

    readonly property bool compactBar: width < 560
    readonly property bool wideSplit: width >= 660
    property bool sidebarOpen: false
    property bool showModelPicker: false
    property bool showSettings: false
    property bool autoScrollLocked: true
    property string toastText: ""
    property bool toastIsError: false

    function dg(val) {
        void(i18n.isPersian); void(i18n.persianDigits)
        return i18n.digits(val)
    }

    Timer {
        id: toastTimer
        interval: 3200
        onTriggered: root.toastText = ""
    }

    Connections {
        target: atenaModule
        function onToastNotification(message, isError) {
            root.toastText = message
            root.toastIsError = isError
            toastTimer.restart()
        }
        function onCurrentConversationChanged() {
            root.autoScrollLocked = true
            Qt.callLater(function() {
                if (chatListView.count > 0)
                    chatListView.positionViewAtEnd()
            })
        }
    }

    Connections {
        target: atenaModule.messageModel
        function onStreamingUpdated() {
            if (root.autoScrollLocked && chatListView.count > 0)
                chatListView.positionViewAtEnd()
        }
        function onCountChanged() {
            if (root.autoScrollLocked && chatListView.count > 0) {
                Qt.callLater(function() {
                    chatListView.positionViewAtEnd()
                })
            }
        }
    }

    Component.onCompleted: {
        if (chatListView.count > 0) {
            Qt.callLater(function() {
                chatListView.positionViewAtEnd()
            })
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 7

        // =====================================================================
        // TOP TOOLBAR: Sidebar Toggle | + New | Title | Model Picker | Status | Settings
        // =====================================================================
        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 28
            spacing: 5

            // Sidebar / Chats history toggle
            Rectangle {
                Layout.preferredHeight: 26
                Layout.preferredWidth: sbBtnRow.implicitWidth + 14
                radius: 7
                color: root.sidebarOpen && !root.showSettings
                       ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.18)
                       : (sbHover.hovered ? theme.hover : theme.fill)
                border.width: 1
                border.color: root.sidebarOpen && !root.showSettings
                              ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.45)
                              : theme.hairline
                HoverHandler { id: sbHover }

                Row {
                    id: sbBtnRow
                    anchors.centerIn: parent
                    spacing: 4
                    AtollIcon {
                        name: "sidebar"; width: 12; height: 12
                        color: root.sidebarOpen && !root.showSettings ? theme.accent : theme.textSecondary
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    Text {
                        visible: !root.compactBar
                        text: i18n.s.atenaHistory
                        color: root.sidebarOpen && !root.showSettings ? theme.accent : theme.textPrimary
                        font.pixelSize: 11; font.weight: Font.Medium
                        font.family: theme.persianFontFamily
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    Text {
                        visible: atenaModule.conversationModel.count > 0
                        text: root.dg(String(atenaModule.conversationModel.count))
                        color: root.sidebarOpen && !root.showSettings ? theme.accent : theme.textTertiary
                        font.pixelSize: 10; font.weight: Font.DemiBold
                        font.family: theme.persianFontFamily
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        root.showSettings = false
                        root.showModelPicker = false
                        root.sidebarOpen = !root.sidebarOpen
                    }
                }
            }

            // New Chat quick button
            Rectangle {
                Layout.preferredHeight: 26
                Layout.preferredWidth: newRow.implicitWidth + 12
                radius: 7
                color: newHover.hovered ? theme.hover : theme.fill
                border.width: 1
                border.color: newHover.hovered ? theme.accent : theme.hairline
                HoverHandler { id: newHover }

                Row {
                    id: newRow
                    anchors.centerIn: parent
                    spacing: 3
                    AtollIcon { name: "plus"; width: 11; height: 11; color: theme.accent; anchors.verticalCenter: parent.verticalCenter }
                    Text {
                        visible: !root.compactBar
                        text: i18n.s.atenaNewChat
                        color: theme.textPrimary
                        font.pixelSize: 11; font.weight: Font.Medium
                        font.family: theme.persianFontFamily
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        root.showSettings = false
                        root.showModelPicker = false
                        atenaModule.newChat()
                        composer.focusInput()
                    }
                }
            }

            // Current conversation title
            Text {
                Layout.fillWidth: true
                Layout.minimumWidth: 20
                visible: !root.compactBar
                text: atenaModule.currentConversationTitle.length > 0
                      ? atenaModule.currentConversationTitle
                      : i18n.s.atenaNewChatTitle
                elide: Text.ElideRight
                font.family: theme.persianFontFamily
                font.pixelSize: 11
                font.weight: Font.DemiBold
                color: theme.textSecondary
                horizontalAlignment: atenaDirHelper.isRtl(text) ? Text.AlignRight : Text.AlignLeft
            }

            Item { visible: root.compactBar; Layout.fillWidth: true }

            // Model Selector Pill (opens inline picker drawer)
            Rectangle {
                Layout.preferredHeight: 26
                Layout.preferredWidth: Math.min(root.compactBar ? 150 : 210, modelBtnRow.implicitWidth + 16)
                radius: 7
                color: root.showModelPicker
                       ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.18)
                       : (modelBtnHover.hovered ? theme.hover : theme.fill)
                border.width: 1
                border.color: root.showModelPicker
                              ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.50)
                              : theme.hairline
                HoverHandler { id: modelBtnHover }

                Row {
                    id: modelBtnRow
                    anchors.centerIn: parent
                    spacing: 5

                    AtollIcon {
                        name: "sparkle"; width: 11; height: 11
                        color: atenaModule.isOnline ? theme.accent : theme.textTertiary
                        anchors.verticalCenter: parent.verticalCenter
                    }

                    Text {
                        text: atenaModule.selectedModel.length > 0
                              ? atenaModule.selectedModel
                              : (atenaModule.isOnline ? i18n.s.atenaSelectModel : i18n.s.atenaNoModels)
                        color: atenaModule.selectedModel.length > 0 ? theme.textPrimary : theme.textTertiary
                        font.family: "JetBrains Mono"
                        font.pixelSize: 11
                        font.weight: Font.Medium
                        elide: Text.ElideRight
                        width: Math.min(implicitWidth, root.compactBar ? 95 : 138)
                        anchors.verticalCenter: parent.verticalCenter
                    }

                    Rectangle {
                        visible: !root.compactBar && Boolean(atenaModule.currentModelInfo && atenaModule.currentModelInfo.parameterSize)
                        height: 15
                        width: paramTxt.implicitWidth + 8
                        radius: 7.5
                        color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.16)
                        anchors.verticalCenter: parent.verticalCenter
                        Text {
                            id: paramTxt
                            anchors.centerIn: parent
                            text: atenaModule.currentModelInfo.parameterSize || ""
                            font.family: "JetBrains Mono"
                            font.pixelSize: 9
                            color: theme.accent
                        }
                    }

                    AtollIcon {
                        name: root.showModelPicker ? "chevron-up" : "chevron-down"
                        width: 10; height: 10
                        color: theme.textTertiary
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        root.showSettings = false
                        root.showModelPicker = !root.showModelPicker
                        if (root.showModelPicker)
                            modelFilterField.text = ""
                    }
                }
            }

            // Ollama Online/Offline Status Pill (click to refresh)
            Rectangle {
                Layout.preferredHeight: 26
                Layout.preferredWidth: statusRow.implicitWidth + 12
                radius: 7
                color: atenaModule.isOnline
                       ? Qt.rgba(theme.success.r, theme.success.g, theme.success.b, statusHover.hovered ? 0.20 : 0.11)
                       : Qt.rgba(theme.danger.r, theme.danger.g, theme.danger.b, statusHover.hovered ? 0.24 : 0.13)
                border.width: 1
                border.color: atenaModule.isOnline
                              ? Qt.rgba(theme.success.r, theme.success.g, theme.success.b, 0.35)
                              : Qt.rgba(theme.danger.r, theme.danger.g, theme.danger.b, 0.42)
                HoverHandler { id: statusHover }

                Row {
                    id: statusRow
                    anchors.centerIn: parent
                    spacing: 4

                    Rectangle {
                        width: 6; height: 6; radius: 3
                        anchors.verticalCenter: parent.verticalCenter
                        color: atenaModule.isCheckingConnection
                               ? theme.caution
                               : (atenaModule.isOnline ? theme.success : theme.danger)
                    }

                    Text {
                        visible: !root.compactBar
                        text: atenaModule.isCheckingConnection
                              ? i18n.s.atenaConnecting
                              : (atenaModule.isOnline ? i18n.s.atenaOnline : i18n.s.atenaOffline)
                        color: atenaModule.isOnline ? theme.success : theme.danger
                        font.family: theme.persianFontFamily
                        font.pixelSize: 10
                        font.weight: Font.Medium
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: atenaModule.refreshModels()
                }
            }

            // Atena Settings Button
            Rectangle {
                Layout.preferredWidth: 26
                Layout.preferredHeight: 26
                radius: 7
                color: root.showSettings
                       ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.20)
                       : (setBtnHover.hovered ? theme.hover : theme.fill)
                border.width: 1
                border.color: root.showSettings ? theme.accent : theme.hairline
                HoverHandler { id: setBtnHover }

                AtollIcon {
                    anchors.centerIn: parent
                    name: "settings"; width: 12; height: 12
                    color: root.showSettings ? theme.accent : theme.textSecondary
                }
                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        root.showModelPicker = false
                        root.showSettings = !root.showSettings
                    }
                }
            }
        }

        // =====================================================================
        // INLINE MODEL PICKER DRAWER (Never clipped by Dynamic Island bounds!)
        // =====================================================================
        Rectangle {
            visible: root.showModelPicker && !root.showSettings
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(148, Math.max(76, modelListView.contentHeight + 48))
            radius: 11
            color: theme.fill
            border.width: 1
            border.color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.38)
            clip: true

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 7
                spacing: 6

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 5

                    TextField {
                        id: modelFilterField
                        Layout.fillWidth: true
                        Layout.preferredHeight: 26
                        placeholderText: i18n.s.atenaFilterModels
                        placeholderTextColor: theme.textTertiary
                        font.family: theme.persianFontFamily
                        font.pixelSize: 11
                        color: theme.textPrimary
                        leftPadding: 8; rightPadding: 8
                        onActiveFocusChanged: {
                            appController.textInputActive = activeFocus
                            if (activeFocus) appController.activateWindow()
                        }
                        Component.onDestruction: if (activeFocus) appController.textInputActive = false
                        background: Rectangle {
                            radius: 7
                            color: theme.inputBg
                            border.width: 1
                            border.color: modelFilterField.activeFocus ? theme.accent : theme.hairline
                        }
                    }

                    Rectangle {
                        Layout.preferredWidth: 26; Layout.preferredHeight: 26; radius: 7
                        color: refModelHover.hovered ? theme.hover : Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.55)
                        border.width: 1; border.color: theme.hairline
                        HoverHandler { id: refModelHover }
                        AtollIcon { anchors.centerIn: parent; name: "refresh"; width: 12; height: 12; color: theme.textSecondary }
                        MouseArea {
                            anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                            onClicked: atenaModule.refreshModels()
                        }
                    }
                }

                ListView {
                    id: modelListView
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: 3
                    boundsBehavior: Flickable.StopAtBounds

                    model: {
                        const q = modelFilterField.text.trim().toLowerCase()
                        const list = atenaModule.availableModels || []
                        if (q.length === 0) return list
                        return list.filter(function(item) {
                            return (item.name || "").toLowerCase().indexOf(q) !== -1
                        })
                    }

                    delegate: Rectangle {
                        required property var modelData
                        readonly property bool isSel: modelData.name === atenaModule.selectedModel

                        width: modelListView.width
                        height: 30
                        radius: 7
                        color: isSel
                               ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.18)
                               : (mHover.hovered ? theme.hover : Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.40))
                        border.width: 1
                        border.color: isSel ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.45) : "transparent"

                        HoverHandler { id: mHover }

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 9; anchors.rightMargin: 9
                            spacing: 8

                            Text {
                                Layout.fillWidth: true
                                text: modelData.name || ""
                                elide: Text.ElideRight
                                font.family: "JetBrains Mono"
                                font.pixelSize: 11
                                font.weight: isSel ? Font.DemiBold : Font.Normal
                                color: isSel ? theme.accent : theme.textPrimary
                            }

                            Text {
                                text: {
                                    const parts = []
                                    if (modelData.parameterSize) parts.push(modelData.parameterSize)
                                    if (modelData.quantization) parts.push(modelData.quantization)
                                    if (modelData.sizeFormatted) parts.push(modelData.sizeFormatted)
                                    return parts.join(" · ")
                                }
                                font.family: theme.fontFamily
                                font.pixelSize: 10
                                color: theme.textTertiary
                            }

                            AtollIcon {
                                visible: isSel
                                name: "check"; width: 11; height: 11
                                color: theme.accent
                            }
                        }

                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                atenaModule.selectModel(modelData.name)
                                root.showModelPicker = false
                            }
                        }
                    }

                    Text {
                        anchors.centerIn: parent
                        visible: modelListView.count === 0
                        text: atenaModule.isOnline ? i18n.s.atenaNoMatchingModels : i18n.s.atenaOllamaOfflineHint
                        font.family: theme.persianFontFamily
                        font.pixelSize: 11
                        color: theme.textTertiary
                    }
                }
            }
        }

        // =====================================================================
        // INLINE SETTINGS VIEW
        // =====================================================================
        AtenaSettingsPanel {
            visible: root.showSettings
            Layout.fillWidth: true
            Layout.fillHeight: true
            ollamaUrl: atenaModule.ollamaUrl
            systemPrompt: atenaModule.systemPrompt
            temperature: atenaModule.temperature
            topP: atenaModule.topP
            numCtx: atenaModule.numCtx
            keepAlive: atenaModule.keepAlive
            thinkingEnabled: atenaModule.thinkingEnabled
            onSettingsSaved: (map) => atenaModule.saveSettings(map)
            onCloseRequested: root.showSettings = false
        }

        // =====================================================================
        // MAIN WORKSPACE: SIDEBAR (SPLIT OR DRAWER) + CHAT STREAM + COMPOSER
        // =====================================================================
        Item {
            visible: !root.showSettings
            Layout.fillWidth: true
            Layout.fillHeight: true

            RowLayout {
                anchors.fill: parent
                spacing: 8

                // Side-by-side sidebar when panel is wide
                AtenaSidebar {
                    visible: root.sidebarOpen && root.wideSplit
                    Layout.fillHeight: true
                    Layout.preferredWidth: 196
                    Layout.minimumWidth: 175
                    conversationModel: atenaModule.conversationModel
                    activeConversationId: atenaModule.currentConversationId

                    onNewChatRequested: {
                        atenaModule.newChat()
                        composer.focusInput()
                    }
                    onConversationSelected: (id) => atenaModule.selectConversation(id)
                    onConversationRenamed: (id, title) => atenaModule.renameConversation(id, title)
                    onConversationDeleted: (id) => atenaModule.deleteConversation(id)
                }

                // Chat stream + composer column
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: 6

                    // Messages viewport / Empty welcome state
                    Item {
                        Layout.fillWidth: true
                        Layout.fillHeight: true

                        // Empty Welcome Screen (compact & responsive for Dynamic Island!)
                        Flickable {
                            anchors.fill: parent
                            visible: atenaModule.messageModel.count === 0
                            contentWidth: width
                            contentHeight: Math.max(height, welcomeCol.implicitHeight + 12)
                            clip: true
                            boundsBehavior: Flickable.StopAtBounds

                            ColumnLayout {
                                id: welcomeCol
                                width: Math.min(parent.width - 8, 560)
                                anchors.horizontalCenter: parent.horizontalCenter
                                anchors.verticalCenter: parent.verticalCenter
                                spacing: 10

                                // Brand header row (compact horizontal on short panels)
                                RowLayout {
                                    Layout.alignment: Qt.AlignHCenter
                                    spacing: 10

                                    Image {
                                        Layout.preferredWidth: root.height >= 360 ? 40 : 32
                                        Layout.preferredHeight: root.height >= 360 ? 40 : 32
                                        source: "qrc:/atoll/atena-logo.png"
                                        sourceSize: Qt.size(80, 80)
                                        smooth: true
                                    }

                                    ColumnLayout {
                                        spacing: 1
                                        Text {
                                            text: i18n.s.pageAtena
                                            font.family: theme.persianFontFamily
                                            font.pixelSize: 16
                                            font.weight: Font.Bold
                                            color: theme.textPrimary
                                        }
                                        Text {
                                            text: atenaModule.isOnline
                                                  ? (i18n.s.atenaReadyWith + " " + (atenaModule.selectedModel || "Ollama"))
                                                  : i18n.s.atenaOllamaOfflineHint
                                            font.family: theme.persianFontFamily
                                            font.pixelSize: 11
                                            color: atenaModule.isOnline ? theme.textSecondary : theme.caution
                                            elide: Text.ElideRight
                                            Layout.maximumWidth: Math.min(root.width - 90, 440)
                                        }
                                    }
                                }

                                // Starter prompt chips (English & Persian)
                                GridLayout {
                                    Layout.fillWidth: true
                                    columns: welcomeCol.width >= 380 ? 2 : 1
                                    columnSpacing: 7
                                    rowSpacing: 7

                                    Repeater {
                                        model: [
                                            {
                                                title: "Modern C++20 Review",
                                                subtitle: "RAII & smart pointers with example",
                                                prompt: "Explain RAII and std::unique_ptr vs std::shared_ptr in Modern C++20 with a concise code example.",
                                                rtl: false
                                            },
                                            {
                                                title: "پرسش فارسی با کد",
                                                subtitle: "مرتب‌سازی سریع (Quicksort) در پایتون",
                                                prompt: "الگوریتم Quicksort را به زبان فارسی ساده توضیح بده و پیاده‌سازی تمیز آن را به زبان Python بنویس.",
                                                rtl: true
                                            },
                                            {
                                                title: "Debug & Architecture",
                                                subtitle: "Thread-safe producer-consumer queue",
                                                prompt: "Design a clean thread-safe bounded producer-consumer queue in C++20 using std::mutex and std::condition_variable.",
                                                rtl: false
                                            },
                                            {
                                                title: "تحلیل و مقایسه",
                                                subtitle: "تفاوت کلیدی REST و GraphQL به فارسی",
                                                prompt: "تفاوت‌های کلیدی REST و GraphQL را به صورت فهرست‌وار به فارسی توضیح بده و بگو هر کدام برای چه پروژه‌ای مناسب‌تر است.",
                                                rtl: true
                                            }
                                        ]

                                        delegate: Rectangle {
                                            required property var modelData
                                            Layout.fillWidth: true
                                            Layout.preferredHeight: 46
                                            radius: 10
                                            color: chipHover.hovered ? theme.hover : theme.fill
                                            border.width: 1
                                            border.color: chipHover.hovered ? theme.accent : theme.hairline
                                            HoverHandler { id: chipHover }

                                            ColumnLayout {
                                                anchors.fill: parent
                                                anchors.leftMargin: 10; anchors.rightMargin: 10
                                                anchors.topMargin: 6; anchors.bottomMargin: 6
                                                spacing: 1

                                                Text {
                                                    Layout.fillWidth: true
                                                    text: modelData.title
                                                    font.family: theme.persianFontFamily
                                                    font.pixelSize: 11
                                                    font.weight: Font.DemiBold
                                                    color: theme.accent
                                                    horizontalAlignment: modelData.rtl ? Text.AlignRight : Text.AlignLeft
                                                    elide: Text.ElideRight
                                                }

                                                Text {
                                                    Layout.fillWidth: true
                                                    text: modelData.subtitle
                                                    font.family: theme.persianFontFamily
                                                    font.pixelSize: 10
                                                    color: theme.textTertiary
                                                    horizontalAlignment: modelData.rtl ? Text.AlignRight : Text.AlignLeft
                                                    elide: Text.ElideRight
                                                }
                                            }

                                            MouseArea {
                                                anchors.fill: parent
                                                cursorShape: Qt.PointingHandCursor
                                                onClicked: {
                                                    if (atenaModule.selectedModel.length > 0)
                                                        atenaModule.sendMessage(modelData.prompt)
                                                    else
                                                        atenaModule.refreshModels()
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }

                        // Chat Messages ListView
                        ListView {
                            id: chatListView
                            anchors.fill: parent
                            visible: atenaModule.messageModel.count > 0
                            model: atenaModule.messageModel
                            clip: true
                            topMargin: 4
                            bottomMargin: 8
                            spacing: 4
                            boundsBehavior: Flickable.StopAtBounds

                            onContentYChanged: {
                                const distFromBottom = contentHeight - (contentY + height)
                                root.autoScrollLocked = (distFromBottom < 48)
                            }

                            ScrollBar.vertical: ScrollBar {
                                policy: chatListView.contentHeight > chatListView.height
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

                            delegate: Item {
                                required property int index
                                required property string messageId
                                required property string role
                                required property string content
                                required property string thinking
                                required property real thinkingDurationMs
                                required property bool isThinkingActive
                                required property bool hasThinking
                                required property bool isStreaming
                                required property var attachments
                                required property var parsedBlocks
                                required property bool isRtl
                                required property string model
                                required property string errorMessage

                                width: chatListView.width
                                height: bubble.implicitHeight

                                AtenaMessageBubble {
                                    id: bubble
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.rightMargin: 6

                                    messageIndex: parent.index
                                    messageId: parent.messageId
                                    role: parent.role
                                    content: parent.content
                                    thinking: parent.thinking
                                    thinkingDurationMs: parent.thinkingDurationMs
                                    isThinkingActive: parent.isThinkingActive
                                    hasThinking: parent.hasThinking
                                    isStreaming: parent.isStreaming
                                    attachments: parent.attachments
                                    parsedBlocks: parent.parsedBlocks
                                    isRtl: parent.isRtl
                                    modelName: parent.model
                                    errorMessage: parent.errorMessage
                                    isLastAssistant: parent.role === "assistant" &&
                                                     parent.index === chatListView.count - 1
                                    appGenerating: atenaModule.isGenerating

                                    onCopyRequested: (txt) => atenaModule.copyToClipboard(txt)
                                    onRegenerateRequested: atenaModule.regenerateLastResponse()
                                    onEditSubmitted: (idx, newTxt) => atenaModule.editAndResend(idx, newTxt)
                                }
                            }
                        }

                        // Floating "Latest" pill
                        Rectangle {
                            visible: chatListView.visible && !root.autoScrollLocked
                            anchors.horizontalCenter: parent.horizontalCenter
                            anchors.bottom: parent.bottom
                            anchors.bottomMargin: 6
                            width: scrollBtnRow.implicitWidth + 16
                            height: 24
                            radius: 12
                            color: theme.surface
                            border.width: 1
                            border.color: theme.accent

                            Row {
                                id: scrollBtnRow
                                anchors.centerIn: parent
                                spacing: 4
                                AtollIcon { name: "chevron-down"; width: 10; height: 10; color: theme.accent; anchors.verticalCenter: parent.verticalCenter }
                                Text {
                                    text: i18n.s.atenaLatest
                                    font.family: theme.persianFontFamily
                                    font.pixelSize: 10
                                    font.weight: Font.Medium
                                    color: theme.accent
                                    anchors.verticalCenter: parent.verticalCenter
                                }
                            }

                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    root.autoScrollLocked = true
                                    chatListView.positionViewAtEnd()
                                }
                            }
                        }
                    }

                    // Bottom Composer
                    AtenaComposer {
                        id: composer
                        Layout.fillWidth: true
                        isGenerating: atenaModule.isGenerating
                        thinkingEnabled: atenaModule.thinkingEnabled
                        hasModel: atenaModule.selectedModel.length > 0
                        pendingAttachments: atenaModule.attachmentManager.pendingAttachments
                        attachmentCount: atenaModule.attachmentManager.count
                        draftText: atenaModule.draftText

                        onSendRequested: (txt) => {
                            root.autoScrollLocked = true
                            atenaModule.sendMessage(txt)
                        }
                        onStopRequested: atenaModule.stopGeneration()
                        onAttachClicked: atenaModule.openAttachmentPicker()
                        onRemoveAttachmentRequested: (id) => atenaModule.attachmentManager.removeAttachment(id)
                        onThinkingToggled: (enabled) => { atenaModule.thinkingEnabled = enabled }
                        onDraftEdited: (txt) => { atenaModule.draftText = txt }
                    }
                }
            }

            // Compact-width overlay drawer for Sidebar
            Item {
                visible: root.sidebarOpen && !root.wideSplit
                anchors.fill: parent
                z: 15

                Rectangle {
                    anchors.fill: parent
                    radius: 10
                    color: Qt.rgba(0, 0, 0, 0.42)
                    MouseArea {
                        anchors.fill: parent
                        onClicked: root.sidebarOpen = false
                    }
                }

                AtenaSidebar {
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    anchors.left: parent.left
                    width: Math.min(230, parent.width - 28)
                    color: theme.surface
                    conversationModel: atenaModule.conversationModel
                    activeConversationId: atenaModule.currentConversationId

                    onNewChatRequested: {
                        atenaModule.newChat()
                        root.sidebarOpen = false
                        composer.focusInput()
                    }
                    onConversationSelected: (id) => {
                        atenaModule.selectConversation(id)
                        root.sidebarOpen = false
                    }
                    onConversationRenamed: (id, title) => atenaModule.renameConversation(id, title)
                    onConversationDeleted: (id) => atenaModule.deleteConversation(id)
                }
            }

            // Drag & Drop Attachment Visual Overlay (when files dragged over Atoll while on Atena tab)
            Rectangle {
                anchors.fill: parent
                visible: typeof rootWindow !== "undefined" && rootWindow.dragActive
                radius: 12
                color: Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.88)
                border.width: 2
                border.color: theme.accent
                z: 20

                Column {
                    anchors.centerIn: parent
                    spacing: 5
                    AtollIcon {
                        anchors.horizontalCenter: parent.horizontalCenter
                        name: "paperclip"; width: 22; height: 22; color: theme.accent
                    }
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: i18n.s.atenaDropHint
                        font.family: theme.persianFontFamily
                        font.pixelSize: 12
                        font.weight: Font.DemiBold
                        color: theme.textPrimary
                    }
                }
            }

            // Inline Toast Banner
            Rectangle {
                visible: root.toastText.length > 0
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.top: parent.top
                anchors.topMargin: 6
                z: 25
                width: Math.min(toastLbl.implicitWidth + 24, parent.width - 24)
                height: 28
                radius: 14
                color: root.toastIsError
                       ? Qt.rgba(theme.danger.r, theme.danger.g, theme.danger.b, 0.18)
                       : theme.surface
                border.width: 1
                border.color: root.toastIsError ? theme.danger : theme.success

                Text {
                    id: toastLbl
                    anchors.centerIn: parent
                    width: Math.min(implicitWidth, parent.width - 16)
                    elide: Text.ElideRight
                    text: root.toastText
                    font.family: theme.persianFontFamily
                    font.pixelSize: 11
                    color: root.toastIsError ? theme.danger : theme.success
                }
            }
        }
    }
}
