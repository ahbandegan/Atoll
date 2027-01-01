import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../"

Rectangle {
    id: root

    property var conversationModel: null
    property string activeConversationId: ""

    signal newChatRequested()
    signal conversationSelected(string id)
    signal conversationRenamed(string id, string newTitle)
    signal conversationDeleted(string id)
    signal closeRequested()

    property string renamingId: ""

    radius: 12
    color: theme.fill
    border.width: 1
    border.color: theme.hairline
    clip: true

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 7
        spacing: 6

        // Search + New Chat header row
        RowLayout {
            Layout.fillWidth: true
            spacing: 5

            TextField {
                id: searchField
                Layout.fillWidth: true
                Layout.preferredHeight: 26
                placeholderText: i18n.s.atenaSearchChats
                placeholderTextColor: theme.textTertiary
                font.family: theme.persianFontFamily
                font.pixelSize: 11
                color: theme.textPrimary
                leftPadding: 8
                rightPadding: searchField.text.length > 0 ? 22 : 8
                horizontalAlignment: atenaDirHelper.isRtl(text) ? TextInput.AlignRight : TextInput.AlignLeft
                onTextChanged: {
                    if (root.conversationModel)
                        root.conversationModel.searchQuery = text
                }
                onActiveFocusChanged: {
                    appController.textInputActive = activeFocus
                    if (activeFocus) appController.activateWindow()
                }
                Component.onDestruction: if (activeFocus) appController.textInputActive = false

                background: Rectangle {
                    radius: 7
                    color: theme.inputBg
                    border.width: 1
                    border.color: searchField.activeFocus ? theme.accent : theme.hairline
                }

                Rectangle {
                    visible: searchField.text.length > 0
                    anchors.right: parent.right
                    anchors.rightMargin: 5
                    anchors.verticalCenter: parent.verticalCenter
                    width: 14; height: 14; radius: 7
                    color: clrSearchMa.containsMouse ? theme.hover : "transparent"
                    AtollIcon { anchors.centerIn: parent; name: "close"; width: 8; height: 8; color: theme.textTertiary }
                    MouseArea {
                        id: clrSearchMa; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                        onClicked: searchField.clear()
                    }
                }
            }

            Rectangle {
                Layout.preferredWidth: 26
                Layout.preferredHeight: 26
                radius: 7
                color: newBtnHover.hovered ? theme.fillSelected : Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.16)
                border.width: 1
                border.color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.40)
                HoverHandler { id: newBtnHover }

                AtollIcon { anchors.centerIn: parent; name: "plus"; width: 12; height: 12; color: theme.accent }
                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.newChatRequested()
                }
            }
        }

        // Conversations List
        ListView {
            id: convListView
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 4
            clip: true
            model: root.conversationModel
            boundsBehavior: Flickable.StopAtBounds

            ScrollBar.vertical: ScrollBar {
                policy: convListView.contentHeight > convListView.height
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

            delegate: Rectangle {
                id: convItem
                required property string conversationId
                required property string title
                required property string model
                required property string relativeTime
                required property bool isRtl

                readonly property bool isActive: conversationId === root.activeConversationId
                readonly property bool isRenaming: conversationId === root.renamingId

                width: convListView.width
                height: 44
                radius: 8
                color: isActive
                       ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.16)
                       : (rowHover.hovered ? theme.hover : Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.42))
                border.width: 1
                border.color: isActive
                              ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.45)
                              : (rowHover.hovered ? theme.hairline : "transparent")

                HoverHandler { id: rowHover }

                Rectangle {
                    visible: convItem.isActive
                    width: 2.5
                    height: 20
                    radius: 1.25
                    anchors.left: parent.left
                    anchors.leftMargin: 2
                    anchors.verticalCenter: parent.verticalCenter
                    color: theme.accent
                }

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    enabled: !convItem.isRenaming
                    onClicked: root.conversationSelected(convItem.conversationId)
                }

                // Normal row
                RowLayout {
                    visible: !convItem.isRenaming
                    anchors.fill: parent
                    anchors.leftMargin: 9
                    anchors.rightMargin: 6
                    spacing: 4

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2

                        Text {
                            Layout.fillWidth: true
                            text: convItem.title
                            elide: Text.ElideRight
                            font.family: theme.persianFontFamily
                            font.pixelSize: 11
                            font.weight: convItem.isActive ? Font.DemiBold : Font.Normal
                            color: convItem.isActive ? theme.textPrimary : theme.textSecondary
                            horizontalAlignment: convItem.isRtl ? Text.AlignRight : Text.AlignLeft
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 4

                            Text {
                                Layout.fillWidth: true
                                text: convItem.model
                                elide: Text.ElideRight
                                font.family: "JetBrains Mono"
                                font.pixelSize: 9
                                color: theme.textTertiary
                            }

                            Text {
                                text: convItem.relativeTime
                                font.family: theme.fontFamily
                                font.pixelSize: 9
                                color: theme.textTertiary
                            }
                        }
                    }

                    RowLayout {
                        visible: rowHover.hovered || convItem.isActive
                        spacing: 2

                        Rectangle {
                            Layout.preferredWidth: 20
                            Layout.preferredHeight: 20
                            radius: 5
                            color: renHover.hovered ? theme.fillSelected : "transparent"
                            HoverHandler { id: renHover }

                            AtollIcon {
                                anchors.centerIn: parent
                                name: "edit"
                                width: 10; height: 10
                                color: renHover.hovered ? theme.accent : theme.textTertiary
                            }
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    renameField.text = convItem.title
                                    root.renamingId = convItem.conversationId
                                    appController.activateWindow()
                                    renameField.forceActiveFocus()
                                    renameField.selectAll()
                                }
                            }
                        }

                        Rectangle {
                            Layout.preferredWidth: 20
                            Layout.preferredHeight: 20
                            radius: 5
                            color: delHover.hovered ? Qt.rgba(theme.danger.r, theme.danger.g, theme.danger.b, 0.20) : "transparent"
                            HoverHandler { id: delHover }

                            AtollIcon {
                                anchors.centerIn: parent
                                name: "trash"
                                width: 10; height: 10
                                color: delHover.hovered ? theme.danger : theme.textTertiary
                            }
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: root.conversationDeleted(convItem.conversationId)
                            }
                        }
                    }
                }

                // Inline rename editor
                RowLayout {
                    visible: convItem.isRenaming
                    anchors.fill: parent
                    anchors.leftMargin: 6
                    anchors.rightMargin: 6
                    spacing: 4

                    TextField {
                        id: renameField
                        Layout.fillWidth: true
                        Layout.preferredHeight: 26
                        font.family: theme.persianFontFamily
                        font.pixelSize: 11
                        color: theme.textPrimary
                        horizontalAlignment: atenaDirHelper.isRtl(text) ? TextInput.AlignRight : TextInput.AlignLeft
                        background: Rectangle {
                            radius: 6
                            color: theme.inputBg
                            border.width: 1
                            border.color: theme.accent
                        }
                        onActiveFocusChanged: {
                            appController.textInputActive = activeFocus
                            if (activeFocus) appController.activateWindow()
                        }
                        Component.onDestruction: if (activeFocus) appController.textInputActive = false

                        onAccepted: {
                            if (text.trim().length > 0)
                                root.conversationRenamed(convItem.conversationId, text)
                            root.renamingId = ""
                        }
                        Keys.onEscapePressed: root.renamingId = ""
                    }

                    Rectangle {
                        Layout.preferredWidth: 22
                        Layout.preferredHeight: 22
                        radius: 6
                        color: theme.accent

                        AtollIcon { anchors.centerIn: parent; name: "check"; width: 11; height: 11; color: theme.onAccent }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                if (renameField.text.trim().length > 0)
                                    root.conversationRenamed(convItem.conversationId, renameField.text)
                                root.renamingId = ""
                            }
                        }
                    }
                }
            }

            Text {
                anchors.centerIn: parent
                visible: convListView.count === 0
                text: searchField.text.length > 0 ? i18n.s.atenaNoMatchingChats : i18n.s.atenaNoChats
                font.family: theme.persianFontFamily
                font.pixelSize: 11
                color: theme.textTertiary
            }
        }
    }
}
