import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../components"

Item {
    id: root

    LayoutMirroring.enabled: false
    LayoutMirroring.childrenInherit: false

    readonly property bool narrow: width < 580
    property bool showMailSetup: false
    property bool showHookHelp: false
    property int selectedNoticeIdx: 0

    ColumnLayout {
        anchors.fill: parent
        spacing: 8

        // =====================================================================
        // TOP TOOLBAR: Filter Switcher | Agent Hooks | Mailbox | Mark All Read
        // =====================================================================
        RowLayout {
            Layout.fillWidth: true
            spacing: 6

            Rectangle {
                Layout.preferredHeight: 27
                Layout.preferredWidth: nfRow.implicitWidth + 6
                radius: 8
                color: theme.switchFill
                border.width: 1; border.color: theme.hairline

                Row {
                    id: nfRow
                    anchors.centerIn: parent
                    spacing: 2
                    Repeater {
                        model: [
                            { id: "all",    label: i18n.s.all },
                            { id: "apps",   label: i18n.s.appsTab },
                            { id: "agents", label: i18n.s.agentsTab },
                            { id: "mail",   label: i18n.s.mailTab }
                        ]
                        delegate: Rectangle {
                            height: 23
                            width: Math.max(50, nfTxt.implicitWidth + 14)
                            radius: 6
                            color: noticesModule.filter === modelData.id ? theme.fillSelected : "transparent"
                            Text {
                                id: nfTxt
                                anchors.centerIn: parent
                                text: modelData.label
                                color: noticesModule.filter === modelData.id ? theme.textPrimary : theme.textTertiary
                                font.pixelSize: 10
                                font.weight: noticesModule.filter === modelData.id ? Font.DemiBold : Font.Normal
                                font.family: theme.persianFontFamily
                            }
                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: noticesModule.filter = modelData.id }
                        }
                    }
                }
            }

            Item { Layout.fillWidth: true }

            Rectangle {
                Layout.preferredHeight: 25
                Layout.preferredWidth: hkTxt.implicitWidth + 14
                radius: 8
                color: root.showHookHelp ? theme.fillSelected : theme.fill
                border.width: 1; border.color: root.showHookHelp ? theme.accent : theme.hairline
                Text {
                    id: hkTxt; anchors.centerIn: parent
                    text: i18n.s.agentHooks
                    color: root.showHookHelp ? theme.accent : theme.textSecondary
                    font.pixelSize: 10; font.family: theme.persianFontFamily
                }
                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: { root.showHookHelp = !root.showHookHelp; root.showMailSetup = false } }
            }

            Rectangle {
                Layout.preferredHeight: 25
                Layout.preferredWidth: mbTxt.implicitWidth + 14
                radius: 8
                color: root.showMailSetup ? theme.fillSelected : theme.fill
                border.width: 1; border.color: root.showMailSetup ? theme.accent : theme.hairline
                Text {
                    id: mbTxt; anchors.centerIn: parent
                    text: i18n.s.mailbox
                    color: root.showMailSetup ? theme.accent : theme.textSecondary
                    font.pixelSize: 10; font.family: theme.persianFontFamily
                }
                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: { root.showMailSetup = !root.showMailSetup; root.showHookHelp = false } }
            }

            Rectangle {
                Layout.preferredWidth: 25; Layout.preferredHeight: 25; radius: 8
                color: mrkA.containsMouse ? theme.hover : theme.fill
                border.width: 1; border.color: theme.hairline
                AtollIcon {
                    anchors.centerIn: parent
                    name: "check"; width: 13; height: 13
                    color: noticesModule.unreadCount > 0 ? theme.accent : theme.textTertiary
                }
                MouseArea { id: mrkA; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: noticesModule.markAllRead() }
            }
        }

        // Collapsible Agent Hook Guide (click snippet to copy!)
        Rectangle {
            visible: root.showHookHelp
            Layout.fillWidth: true
            height: 60; radius: 10
            color: theme.fill
            border.width: 1; border.color: theme.outline

            ColumnLayout {
                anchors.fill: parent; anchors.margins: 8; spacing: 3
                Text { text: "IPC Hook Socket: " + noticesModule.hookServerName; color: theme.working; font.pixelSize: 10; font.weight: Font.DemiBold }
                Text {
                    text: "Claude Code: " + noticesModule.hookSnippetFor("claude")
                    color: theme.textSecondary; font.pixelSize: 10; font.family: "monospace"
                    elide: Text.ElideMiddle; Layout.fillWidth: true
                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: noticesModule.copyOtp(noticesModule.hookSnippetFor("claude")) }
                }
                Text {
                    text: "Codex: " + noticesModule.hookSnippetFor("codex")
                    color: theme.textSecondary; font.pixelSize: 10; font.family: "monospace"
                    elide: Text.ElideMiddle; Layout.fillWidth: true
                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: noticesModule.copyOtp(noticesModule.hookSnippetFor("codex")) }
                }
            }
        }

        // Collapsible IMAP TLS Mailbox Drawer
        Rectangle {
            visible: root.showMailSetup
            Layout.fillWidth: true
            height: 66; radius: 10
            color: theme.fill
            border.width: 1; border.color: theme.outline

            ColumnLayout {
                anchors.fill: parent; anchors.margins: 8; spacing: 5
                RowLayout {
                    Layout.fillWidth: true; spacing: 6
                    Rectangle {
                        Layout.preferredWidth: 140; height: 25; radius: 7; color: theme.inputBg
                        border.width: 1; border.color: mHost.activeFocus ? theme.accent : theme.hairline
                        TextInput {
                            id: mHost; anchors.fill: parent; anchors.margins: 5
                            color: theme.textPrimary; font.pixelSize: 11; selectByMouse: true; clip: true
                            onActiveFocusChanged: { appController.textInputActive = activeFocus; if (activeFocus) appController.activateWindow() }
                            Component.onDestruction: if (activeFocus) appController.textInputActive = false
                            Text { anchors.verticalCenter: parent.verticalCenter; text: "imap.gmail.com"; color: theme.textTertiary; visible: mHost.text.length === 0; font.pixelSize: 10 }
                        }
                    }
                    Rectangle {
                        Layout.fillWidth: true; height: 25; radius: 7; color: theme.inputBg
                        border.width: 1; border.color: mUser.activeFocus ? theme.accent : theme.hairline
                        TextInput {
                            id: mUser; anchors.fill: parent; anchors.margins: 5
                            color: theme.textPrimary; font.pixelSize: 11; selectByMouse: true; clip: true
                            onActiveFocusChanged: { appController.textInputActive = activeFocus; if (activeFocus) appController.activateWindow() }
                            Component.onDestruction: if (activeFocus) appController.textInputActive = false
                            Text { anchors.verticalCenter: parent.verticalCenter; text: "you@example.com"; color: theme.textTertiary; visible: mUser.text.length === 0; font.pixelSize: 10 }
                        }
                    }
                    Rectangle {
                        Layout.preferredWidth: 120; height: 25; radius: 7; color: theme.inputBg
                        border.width: 1; border.color: mPass.activeFocus ? theme.accent : theme.hairline
                        TextInput {
                            id: mPass; anchors.fill: parent; anchors.margins: 5
                            echoMode: TextInput.Password; color: theme.textPrimary; font.pixelSize: 11; selectByMouse: true; clip: true
                            onActiveFocusChanged: { appController.textInputActive = activeFocus; if (activeFocus) appController.activateWindow() }
                            Component.onDestruction: if (activeFocus) appController.textInputActive = false
                            Text { anchors.verticalCenter: parent.verticalCenter; text: "App password"; color: theme.textTertiary; visible: mPass.text.length === 0; font.pixelSize: 10 }
                        }
                    }
                    Rectangle {
                        height: 25; width: connLbl.implicitWidth + 16; radius: 7; color: theme.accent
                        Text { id: connLbl; anchors.centerIn: parent; text: i18n.s.connect; color: theme.onAccent; font.pixelSize: 10; font.weight: Font.DemiBold; font.family: theme.persianFontFamily }
                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: noticesModule.configureImap(mHost.text, mUser.text, mPass.text) }
                    }
                }
                Text { text: "IMAP TLS 993 (read-only): " + noticesModule.mailStatus; color: theme.textTertiary; font.pixelSize: 10 }
            }
        }

        // =====================================================================
        // MASTER-DETAIL TWO-CARD SPLIT (scrolls smoothly when stacked narrow)
        // =====================================================================
        Flickable {
            id: noticesSplitFlick
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            interactive: root.narrow
            boundsBehavior: Flickable.StopAtBounds
            contentWidth: width
            contentHeight: root.narrow ? Math.max(height, 470) : height

            GridLayout {
                width: noticesSplitFlick.width
                height: noticesSplitFlick.contentHeight
                columns: root.narrow ? 1 : 2
                columnSpacing: 10
                rowSpacing: 10

            // LEFT STUDIO CARD: Agent Sessions OR Selected Notice Detail
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredWidth: root.narrow ? root.width : root.width * 0.50
                radius: 14
                color: theme.fill
                border.width: 1; border.color: theme.hairline

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 8

                    Text {
                        text: noticesModule.agentSessions.length > 0
                              ? (i18n.s.agentSessions + " (" + i18n.digits(String(noticesModule.agentSessions.length)) + ")")
                              : i18n.s.noticeDetails
                        color: theme.textSecondary
                        font.pixelSize: 12
                        font.weight: Font.DemiBold
                        font.family: theme.persianFontFamily
                    }

                    // Active Agent Sessions List
                    ListView {
                        visible: noticesModule.agentSessions.length > 0
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        spacing: 7
                        model: noticesModule.agentSessions

                        delegate: Rectangle {
                            width: ListView.view.width
                            height: agCol.implicitHeight + 16
                            radius: 10
                            color: Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.55)
                            border.width: 1
                            border.color: (modelData.state === "approval" || modelData.state === "question") ? theme.caution : theme.hairline

                            ColumnLayout {
                                id: agCol
                                anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
                                anchors.margins: 9
                                spacing: 6

                                RowLayout {
                                    Layout.fillWidth: true; spacing: 7
                                    Rectangle {
                                        width: 8; height: 8; radius: 4
                                        color: modelData.state === "approval" || modelData.state === "question" ? theme.caution
                                               : (modelData.state === "working" ? theme.working : (modelData.state === "done" ? theme.success : theme.textTertiary))
                                    }
                                    Text { text: modelData.toolName; color: theme.textPrimary; font.pixelSize: 13; font.weight: Font.DemiBold }
                                    Text { text: modelData.project; color: theme.textTertiary; font.pixelSize: 10; elide: Text.ElideRight; Layout.fillWidth: true }
                                    Text { text: modelData.state.toUpperCase(); color: theme.textSecondary; font.pixelSize: 9; font.weight: Font.DemiBold }
                                }

                                Text {
                                    visible: modelData.title.length > 0
                                    text: modelData.title
                                    color: theme.textPrimary
                                    font.pixelSize: 12
                                    font.family: theme.persianFontFamily
                                    wrapMode: Text.WordWrap
                                    Layout.fillWidth: true
                                }

                                Rectangle {
                                    visible: modelData.codeSnippet.length > 0
                                    Layout.fillWidth: true
                                    height: Math.min(54, cTxt.implicitHeight + 10)
                                    radius: 6; color: theme.inputBg
                                    Text {
                                        id: cTxt; anchors.fill: parent; anchors.margins: 6
                                        text: modelData.codeSnippet
                                        color: theme.accent; font.family: "monospace"; font.pixelSize: 10
                                        wrapMode: Text.WrapAnywhere
                                    }
                                }

                                RowLayout {
                                    visible: modelData.pendingRequestId.length > 0 && modelData.state === "approval"
                                    spacing: 8
                                    Rectangle {
                                        height: 26; width: alwTxt.implicitWidth + 22; radius: 13
                                        color: theme.accent
                                        Text { id: alwTxt; anchors.centerIn: parent; text: i18n.s.allow; color: theme.onAccent; font.pixelSize: 11; font.weight: Font.DemiBold; font.family: theme.persianFontFamily }
                                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: noticesModule.respondToAgent(modelData.pendingRequestId, "allow") }
                                    }
                                    Rectangle {
                                        height: 26; width: dnyTxt.implicitWidth + 22; radius: 13
                                        color: Qt.rgba(theme.danger.r, theme.danger.g, theme.danger.b, 0.16)
                                        border.width: 1; border.color: theme.danger
                                        Text { id: dnyTxt; anchors.centerIn: parent; text: i18n.s.deny; color: theme.danger; font.pixelSize: 11; font.weight: Font.Medium; font.family: theme.persianFontFamily }
                                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: noticesModule.respondToAgent(modelData.pendingRequestId, "deny") }
                                    }
                                }

                                RowLayout {
                                    visible: modelData.pendingRequestId.length > 0 && modelData.state === "question"
                                    Layout.fillWidth: true; spacing: 6
                                    Rectangle {
                                        Layout.fillWidth: true; height: 26; radius: 7; color: theme.inputBg
                                        border.width: 1; border.color: qAns.activeFocus ? theme.accent : theme.hairline
                                        TextInput {
                                            id: qAns; anchors.fill: parent; anchors.margins: 5
                                            color: theme.textPrimary; font.pixelSize: 11; font.family: theme.persianFontFamily
                                            selectByMouse: true; clip: true
                                            onActiveFocusChanged: { appController.textInputActive = activeFocus; if (activeFocus) appController.activateWindow() }
                                            Component.onDestruction: if (activeFocus) appController.textInputActive = false
                                            onAccepted: noticesModule.respondToAgent(modelData.pendingRequestId, "answer", text)
                                        }
                                    }
                                    Rectangle {
                                        height: 26; width: sndTxt.implicitWidth + 16; radius: 7; color: theme.accent
                                        Text { id: sndTxt; anchors.centerIn: parent; text: i18n.s.send; color: theme.onAccent; font.pixelSize: 10; font.weight: Font.DemiBold; font.family: theme.persianFontFamily }
                                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: noticesModule.respondToAgent(modelData.pendingRequestId, "answer", qAns.text) }
                                    }
                                }
                            }
                        }
                    }

                    // Selected Notice Detail View
                    Item {
                        id: noticeDetailBox
                        visible: noticesModule.agentSessions.length === 0
                        Layout.fillWidth: true
                        Layout.fillHeight: true

                        readonly property var curNotice: (noticesModule.notices.length > 0 && root.selectedNoticeIdx < noticesModule.notices.length)
                            ? noticesModule.notices[root.selectedNoticeIdx] : null

                        ColumnLayout {
                            anchors.fill: parent
                            visible: noticeDetailBox.curNotice !== null
                            spacing: 7

                            Text {
                                text: noticeDetailBox.curNotice ? (noticeDetailBox.curNotice.appName + " · " + i18n.digits(noticeDetailBox.curNotice.timeText)) : ""
                                color: theme.accent
                                font.pixelSize: 10
                                font.weight: Font.DemiBold
                                font.family: theme.persianFontFamily
                            }

                            Text {
                                text: noticeDetailBox.curNotice ? noticeDetailBox.curNotice.title : ""
                                color: theme.textPrimary
                                font.pixelSize: 15
                                font.weight: Font.DemiBold
                                font.family: theme.persianFontFamily
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                            }

                            Flickable {
                                id: noticeBodyFlick
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                contentWidth: width
                                contentHeight: bodyTxt.implicitHeight
                                clip: true
                                boundsBehavior: Flickable.StopAtBounds
                                Text {
                                    id: bodyTxt
                                    width: noticeBodyFlick.width
                                    text: noticeDetailBox.curNotice ? noticeDetailBox.curNotice.body : ""
                                    color: theme.textSecondary
                                    font.pixelSize: 12
                                    font.family: theme.persianFontFamily
                                    wrapMode: Text.WordWrap
                                }
                            }

                            RowLayout {
                                Layout.fillWidth: true; spacing: 8
                                Rectangle {
                                    visible: noticeDetailBox.curNotice !== null && noticeDetailBox.curNotice.otpCode.length > 0
                                    height: 27; width: otpCopyLbl.implicitWidth + 20; radius: 13.5
                                    color: theme.accent
                                    Text {
                                        id: otpCopyLbl
                                        anchors.centerIn: parent
                                        text: i18n.s.copyCode + " " + (noticeDetailBox.curNotice ? noticeDetailBox.curNotice.otpCode : "")
                                        color: theme.onAccent
                                        font.pixelSize: 11
                                        font.weight: Font.DemiBold
                                        font.family: theme.persianFontFamily
                                    }
                                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: if (noticeDetailBox.curNotice) noticesModule.copyOtp(noticeDetailBox.curNotice.otpCode) }
                                }
                                Item { Layout.fillWidth: true }
                                Rectangle {
                                    width: 27; height: 27; radius: 8
                                    color: delNtA.containsMouse ? Qt.rgba(theme.danger.r, theme.danger.g, theme.danger.b, 0.16) : theme.surface
                                    border.width: 1; border.color: theme.hairline
                                    AtollIcon { anchors.centerIn: parent; width: 13; height: 13; name: "trash"; color: delNtA.containsMouse ? theme.danger : theme.textSecondary }
                                    MouseArea { id: delNtA; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: if (noticeDetailBox.curNotice) noticesModule.removeNotice(noticeDetailBox.curNotice.id) }
                                }
                            }
                        }

                        Column {
                            anchors.centerIn: parent
                            spacing: 6
                            visible: noticeDetailBox.curNotice === null
                            AtollIcon { anchors.horizontalCenter: parent.horizontalCenter; name: "notices"; width: 28; height: 28; color: theme.textTertiary }
                            Text { anchors.horizontalCenter: parent.horizontalCenter; text: i18n.s.allCaughtUp; color: theme.textSecondary; font.pixelSize: 13; font.weight: Font.Medium; font.family: theme.persianFontFamily }
                            Text { anchors.horizontalCenter: parent.horizontalCenter; text: noticesModule.listenerStatus; color: theme.textTertiary; font.pixelSize: 10 }
                        }
                    }
                }
            }

            // RIGHT STUDIO CARD: Notices Feed
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredWidth: root.narrow ? root.width : root.width * 0.50
                radius: 14
                color: theme.fill
                border.width: 1; border.color: theme.hairline

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 7

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6
                        Text { text: i18n.s.noticesTitle; color: theme.textPrimary; font.pixelSize: 14; font.weight: Font.DemiBold; font.family: theme.persianFontFamily }
                        Text { text: i18n.digits(String(noticesModule.notices.length)) + " " + i18n.s.itemsCount; color: theme.textTertiary; font.pixelSize: 10; font.family: theme.persianFontFamily }
                        Item { Layout.fillWidth: true }
                        Rectangle {
                            visible: noticesModule.notices.length > 0
                            height: 22; width: clrNtTxt.implicitWidth + 12; radius: 6
                            color: clrNtA.containsMouse ? theme.hover : theme.surface
                            border.width: 1; border.color: theme.hairline
                            Text { id: clrNtTxt; anchors.centerIn: parent; text: i18n.s.clear; color: theme.textSecondary; font.pixelSize: 10; font.family: theme.persianFontFamily }
                            MouseArea { id: clrNtA; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: noticesModule.clearNotices() }
                        }
                    }

                    ListView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        spacing: 4
                        model: noticesModule.notices

                        delegate: Rectangle {
                            readonly property bool sel: root.selectedNoticeIdx === index
                            width: ListView.view.width
                            height: 48
                            radius: 9
                            color: sel ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.14)
                                       : (nItemA.containsMouse ? theme.hover : Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.32))
                            border.width: sel ? 1 : 0
                            border.color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.40)

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 9; anchors.rightMargin: 9
                                spacing: 8

                                Rectangle {
                                    width: 6; height: 6; radius: 3
                                    color: modelData.unread ? theme.accent : "transparent"
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2
                                    RowLayout {
                                        Layout.fillWidth: true
                                        Text {
                                            text: modelData.title.length > 0 ? modelData.title : modelData.appName
                                            color: theme.textPrimary
                                            font.pixelSize: 12
                                            font.weight: modelData.unread ? Font.DemiBold : Font.Medium
                                            font.family: theme.persianFontFamily
                                            elide: Text.ElideRight
                                            Layout.fillWidth: true
                                        }
                                        Text {
                                            text: i18n.digits(modelData.timeText)
                                            color: theme.textTertiary
                                            font.pixelSize: 10
                                            font.family: theme.persianFontFamily
                                        }
                                    }
                                    Text {
                                        text: modelData.body.replace(/\n/g, " ") || modelData.appName
                                        color: theme.textSecondary
                                        font.pixelSize: 11
                                        font.family: theme.persianFontFamily
                                        elide: Text.ElideRight
                                        Layout.fillWidth: true
                                    }
                                }
                            }

                            MouseArea {
                                id: nItemA; anchors.fill: parent; hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    root.selectedNoticeIdx = index
                                    noticesModule.markRead(modelData.id)
                                }
                            }
                        }

                        Text {
                            anchors.centerIn: parent
                            visible: noticesModule.notices.length === 0
                            text: i18n.s.noNotices
                            color: theme.textTertiary
                            font.pixelSize: 12
                            font.family: theme.persianFontFamily
                        }
                    }
                }
            }
            }
        }
    }
}
