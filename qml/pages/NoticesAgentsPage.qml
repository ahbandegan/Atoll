import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../components"

Item {
    id: root

    readonly property bool narrow: width < 580
    property bool showMailSetup: false
    property bool showHookHelp: false
    property int selectedNoticeIdx: 0

    ColumnLayout {
        anchors.fill: parent
        spacing: 8

        // Top Filter & Integration Strip
        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Rectangle {
                height: 26; width: 210; radius: 8; color: theme.switchFill; border.width: 1; border.color: theme.hairline
                Row {
                    anchors.centerIn: parent; spacing: 2
                    Repeater {
                        model: [
                            { id: "all", label: "All" },
                            { id: "apps", label: "Apps" },
                            { id: "agents", label: "Agents" },
                            { id: "mail", label: "Mail" }
                        ]
                        delegate: Rectangle {
                            height: 22; width: 50; radius: 6
                            color: noticesModule.filter === modelData.id ? theme.fillSelected : "transparent"
                            Text { anchors.centerIn: parent; text: modelData.label; color: noticesModule.filter === modelData.id ? theme.textPrimary : theme.textTertiary; font.pixelSize: 10 }
                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: noticesModule.filter = modelData.id }
                        }
                    }
                }
            }

            Item { Layout.fillWidth: true }

            Text {
                text: "Agent Hooks"
                color: root.showHookHelp ? theme.accent : theme.textSecondary; font.pixelSize: 10
                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: { root.showHookHelp = !root.showHookHelp; root.showMailSetup = false } }
            }
            Text {
                text: "Mailbox"
                color: root.showMailSetup ? theme.accent : theme.textSecondary; font.pixelSize: 10
                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: { root.showMailSetup = !root.showMailSetup; root.showHookHelp = false } }
            }
            AtollIcon {
                name: "check"; width: 14; height: 14; color: noticesModule.unreadCount > 0 ? theme.accent : theme.textTertiary
                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: noticesModule.markAllRead() }
            }
        }

        // Collapsible Agent Hook Guide
        Rectangle {
            visible: root.showHookHelp
            Layout.fillWidth: true; height: 58; radius: 9; color: theme.fill; border.width: 1; border.color: theme.outline
            ColumnLayout {
                anchors.fill: parent; anchors.margins: 8; spacing: 2
                Text { text: "Local IPC Hook Listener active: " + noticesModule.hookServerName; color: theme.working; font.pixelSize: 10; font.weight: Font.DemiBold }
                Text { text: "Claude Code: " + noticesModule.hookSnippetFor("claude"); color: theme.textSecondary; font.pixelSize: 10; font.family: "monospace"; elide: Text.ElideMiddle; Layout.fillWidth: true }
                Text { text: "Codex: " + noticesModule.hookSnippetFor("codex"); color: theme.textSecondary; font.pixelSize: 10; font.family: "monospace"; elide: Text.ElideMiddle; Layout.fillWidth: true }
            }
        }

        // Collapsible IMAP TLS Mailbox Drawer
        Rectangle {
            visible: root.showMailSetup
            Layout.fillWidth: true; height: 64; radius: 9; color: theme.fill; border.width: 1; border.color: theme.outline
            ColumnLayout {
                anchors.fill: parent; anchors.margins: 8; spacing: 5
                RowLayout {
                    Layout.fillWidth: true; spacing: 6
                    Rectangle { Layout.preferredWidth: 145; height: 24; radius: 6; color: theme.inputBg; TextInput { id: mHost; anchors.fill: parent; anchors.margins: 4; color: theme.textPrimary; font.pixelSize: 10; Text { text: "imap.gmail.com"; color: theme.textTertiary; visible: mHost.text.length === 0; font.pixelSize: 10 } } }
                    Rectangle { Layout.fillWidth: true; height: 24; radius: 6; color: theme.inputBg; TextInput { id: mUser; anchors.fill: parent; anchors.margins: 4; color: theme.textPrimary; font.pixelSize: 10; Text { text: "you@example.com"; color: theme.textTertiary; visible: mUser.text.length === 0; font.pixelSize: 10 } } }
                    Rectangle { Layout.preferredWidth: 120; height: 24; radius: 6; color: theme.inputBg; TextInput { id: mPass; anchors.fill: parent; anchors.margins: 4; echoMode: TextInput.Password; color: theme.textPrimary; font.pixelSize: 10; Text { text: "App password"; color: theme.textTertiary; visible: mPass.text.length === 0; font.pixelSize: 10 } } }
                    Rectangle {
                        height: 24; width: 64; radius: 6; color: theme.accent
                        Text { anchors.centerIn: parent; text: "Connect"; color: theme.onAccent; font.pixelSize: 10; font.weight: Font.DemiBold }
                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: noticesModule.configureImap(mHost.text, mUser.text, mPass.text) }
                    }
                }
                Text { text: "IMAP TLS 993 (read-only): " + noticesModule.mailStatus; color: theme.textTertiary; font.pixelSize: 10 }
            }
        }

        // Master-Detail Split (matches BrimDeck notices.png)
        GridLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            columns: root.narrow ? 1 : 3
            columnSpacing: 16
            rowSpacing: 10

            // LEFT: Active Agent Sessions & Interactive Approval / Detail View
            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredWidth: root.narrow ? parent.width : parent.width * 0.48
                spacing: 8

                Text {
                    text: noticesModule.agentSessions.length > 0 ? ("Agent Sessions (" + noticesModule.agentSessions.length + ")") : "Notice Details"
                    color: theme.textSecondary; font.pixelSize: 11; font.weight: Font.Medium
                }

                // Active Agent Sessions with interactive Allow / Deny / Answer
                ListView {
                    visible: noticesModule.agentSessions.length > 0
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: 8
                    model: noticesModule.agentSessions

                    delegate: Rectangle {
                        width: ListView.view.width
                        height: agCol.implicitHeight + 16
                        radius: 10
                        color: theme.fill
                        border.width: 1
                        border.color: (modelData.state === "approval" || modelData.state === "question") ? theme.caution : theme.hairline

                        ColumnLayout {
                            id: agCol
                            anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; anchors.margins: 10
                            spacing: 6

                            RowLayout {
                                Layout.fillWidth: true; spacing: 8
                                Rectangle {
                                    width: 8; height: 8; radius: 4
                                    color: modelData.state === "approval" || modelData.state === "question" ? theme.caution
                                           : (modelData.state === "working" ? theme.working : (modelData.state === "done" ? theme.success : theme.textTertiary))
                                }
                                Text { text: modelData.toolName; color: theme.textPrimary; font.pixelSize: 13; font.weight: Font.DemiBold }
                                Text { text: modelData.project; color: theme.textTertiary; font.pixelSize: 10; elide: Text.ElideRight; Layout.fillWidth: true }
                                Text { text: modelData.state.toUpperCase(); color: theme.textSecondary; font.pixelSize: 9; font.weight: Font.DemiBold }
                            }

                            Text { visible: modelData.title.length > 0; text: modelData.title; color: theme.textPrimary; font.pixelSize: 12; wrapMode: Text.WordWrap; Layout.fillWidth: true }

                            Rectangle {
                                visible: modelData.codeSnippet.length > 0
                                Layout.fillWidth: true; height: Math.min(54, cTxt.implicitHeight + 10); radius: 6; color: theme.inputBg
                                Text { id: cTxt; anchors.fill: parent; anchors.margins: 6; text: modelData.codeSnippet; color: theme.accent; font.family: "monospace"; font.pixelSize: 10; wrapMode: Text.WrapAnywhere }
                            }

                            RowLayout {
                                visible: modelData.pendingRequestId.length > 0 && modelData.state === "approval"
                                spacing: 8
                                Rectangle {
                                    height: 26; width: 78; radius: 13; color: theme.textPrimary
                                    Text { anchors.centerIn: parent; text: "Allow"; color: theme.surface; font.pixelSize: 11; font.weight: Font.DemiBold }
                                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: noticesModule.respondToAgent(modelData.pendingRequestId, "allow") }
                                }
                                Rectangle {
                                    height: 26; width: 72; radius: 13; color: theme.fillSelected
                                    Text { anchors.centerIn: parent; text: "Deny"; color: theme.danger; font.pixelSize: 11; font.weight: Font.Medium }
                                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: noticesModule.respondToAgent(modelData.pendingRequestId, "deny") }
                                }
                            }

                            RowLayout {
                                visible: modelData.pendingRequestId.length > 0 && modelData.state === "question"
                                Layout.fillWidth: true; spacing: 6
                                Rectangle {
                                    Layout.fillWidth: true; height: 26; radius: 7; color: theme.inputBg
                                    TextInput { id: qAns; anchors.fill: parent; anchors.margins: 5; color: theme.textPrimary; font.pixelSize: 11; onAccepted: noticesModule.respondToAgent(modelData.pendingRequestId, "answer", text) }
                                }
                                Rectangle {
                                    height: 26; width: 58; radius: 7; color: theme.accent
                                    Text { anchors.centerIn: parent; text: "Send"; color: theme.onAccent; font.pixelSize: 10; font.weight: Font.DemiBold }
                                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: noticesModule.respondToAgent(modelData.pendingRequestId, "answer", qAns.text) }
                                }
                            }
                        }
                    }
                }

                // Selected Notice Detail View (when no agent session is open)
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
                        spacing: 8

                        Text { text: noticeDetailBox.curNotice ? (noticeDetailBox.curNotice.appName + " · " + noticeDetailBox.curNotice.timeText) : ""; color: theme.textTertiary; font.pixelSize: 10 }
                        Text { text: noticeDetailBox.curNotice ? noticeDetailBox.curNotice.title : ""; color: theme.textPrimary; font.pixelSize: 16; font.weight: Font.DemiBold; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                        Text { text: noticeDetailBox.curNotice ? noticeDetailBox.curNotice.body : ""; color: theme.textSecondary; font.pixelSize: 12; wrapMode: Text.WordWrap; Layout.fillWidth: true }

                        Item { Layout.fillHeight: true }

                        RowLayout {
                            Layout.fillWidth: true; spacing: 8
                            Rectangle {
                                visible: noticeDetailBox.curNotice !== null && noticeDetailBox.curNotice.otpCode.length > 0
                                height: 28; width: otpCopyLbl.implicitWidth + 24; radius: 14; color: theme.accent
                                Text { id: otpCopyLbl; anchors.centerIn: parent; text: "Copy code " + (noticeDetailBox.curNotice ? noticeDetailBox.curNotice.otpCode : ""); color: theme.onAccent; font.pixelSize: 11; font.weight: Font.DemiBold }
                                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: if (noticeDetailBox.curNotice) noticesModule.copyOtp(noticeDetailBox.curNotice.otpCode) }
                            }
                            Item { Layout.fillWidth: true }
                            Rectangle {
                                width: 28; height: 28; radius: 14; color: theme.fill
                                AtollIcon { anchors.centerIn: parent; width: 13; height: 13; name: "trash"; color: theme.textSecondary }
                                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: if (noticeDetailBox.curNotice) noticesModule.removeNotice(noticeDetailBox.curNotice.id) }
                            }
                        }
                    }

                    Column {
                        anchors.centerIn: parent; spacing: 6
                        visible: noticeDetailBox.curNotice === null
                        AtollIcon { anchors.horizontalCenter: parent.horizontalCenter; name: "notices"; width: 28; height: 28; color: theme.textTertiary }
                        Text { anchors.horizontalCenter: parent.horizontalCenter; text: "All caught up"; color: theme.textSecondary; font.pixelSize: 13 }
                        Text { anchors.horizontalCenter: parent.horizontalCenter; text: noticesModule.listenerStatus; color: theme.textTertiary; font.pixelSize: 10 }
                    }
                }
            }

            // Center 1px Hairline
            Rectangle {
                visible: !root.narrow
                Layout.fillHeight: true
                Layout.topMargin: 4; Layout.bottomMargin: 4
                width: 1; color: theme.hairline
            }

            // RIGHT: Notices List
            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredWidth: root.narrow ? parent.width : parent.width * 0.48
                spacing: 6

                RowLayout {
                    Layout.fillWidth: true
                    Text { text: "Notices"; color: theme.textPrimary; font.pixelSize: 14; font.weight: Font.DemiBold }
                    Text { text: noticesModule.notices.length + " items"; color: theme.textTertiary; font.pixelSize: 10 }
                    Item { Layout.fillWidth: true }
                    Text {
                        visible: noticesModule.notices.length > 0
                        text: "Clear"
                        color: theme.textTertiary; font.pixelSize: 10
                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: noticesModule.clearNotices() }
                    }
                }

                ListView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: 4
                    model: noticesModule.notices

                    delegate: Rectangle {
                        width: ListView.view.width
                        height: 46
                        radius: 9
                        color: root.selectedNoticeIdx === index ? theme.fillSelected : (nItemA.containsMouse ? theme.hover : "transparent")

                        RowLayout {
                            anchors.fill: parent; anchors.leftMargin: 10; anchors.rightMargin: 10; spacing: 8
                            Rectangle {
                                width: 6; height: 6; radius: 3
                                color: modelData.unread ? theme.accent : "transparent"
                            }
                            ColumnLayout {
                                Layout.fillWidth: true; spacing: 2
                                RowLayout {
                                    Layout.fillWidth: true
                                    Text { text: modelData.title.length > 0 ? modelData.title : modelData.appName; color: theme.textPrimary; font.pixelSize: 12; font.weight: Font.Medium; elide: Text.ElideRight; Layout.fillWidth: true }
                                    Text { text: modelData.timeText; color: theme.textTertiary; font.pixelSize: 10 }
                                }
                                Text { text: modelData.body.length > 0 ? modelData.body : modelData.appName; color: theme.textSecondary; font.pixelSize: 10; elide: Text.ElideRight; Layout.fillWidth: true }
                            }
                        }

                        MouseArea {
                            id: nItemA; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                            onClicked: { root.selectedNoticeIdx = index; noticesModule.markRead(modelData.id) }
                        }
                    }

                    Text {
                        anchors.centerIn: parent
                        visible: noticesModule.notices.length === 0
                        text: "No notifications yet"
                        color: theme.textTertiary; font.pixelSize: 12
                    }
                }
            }
        }
    }
}
