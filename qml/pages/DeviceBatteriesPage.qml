import QtQuick
import QtQuick.Layouts
import "../components"

Item {
    id: root

    LayoutMirroring.enabled: false
    LayoutMirroring.childrenInherit: false

    property string editingDeviceId: ""

    ColumnLayout {
        anchors.fill: parent
        spacing: 8

        // Top Header + Refresh Button
        RowLayout {
            visible: devicesModule.devices.length > 0
            Layout.fillWidth: true
            spacing: 8

            Text {
                text: i18n.s.pageDevices + " (" + i18n.digits(String(devicesModule.devices.length)) + ")"
                color: theme.textPrimary
                font.pixelSize: 14
                font.weight: Font.DemiBold
                font.family: theme.persianFontFamily
            }

            Item { Layout.fillWidth: true }

            Rectangle {
                height: 25
                width: devRefRow.implicitWidth + 14
                radius: 8
                color: devRefA.containsMouse ? theme.hover : theme.fill
                border.width: 1; border.color: theme.hairline
                Row {
                    id: devRefRow
                    anchors.centerIn: parent; spacing: 5
                    AtollIcon { name: "refresh"; width: 12; height: 12; color: theme.textSecondary; anchors.verticalCenter: parent.verticalCenter }
                    Text { text: i18n.s.refresh; color: theme.textSecondary; font.pixelSize: 10; font.family: theme.persianFontFamily; anchors.verticalCenter: parent.verticalCenter }
                }
                MouseArea { id: devRefA; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: devicesModule.refreshNow() }
            }
        }

        // Clean Empty State Card
        Rectangle {
            visible: devicesModule.devices.length === 0
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: 14
            color: theme.fill
            border.width: 1; border.color: theme.hairline

            Column {
                anchors.centerIn: parent
                spacing: 8
                AtollIcon { anchors.horizontalCenter: parent.horizontalCenter; name: "devices"; width: 32; height: 32; color: theme.textTertiary }
                Text { anchors.horizontalCenter: parent.horizontalCenter; text: i18n.s.noDevices; color: theme.textPrimary; font.pixelSize: 14; font.weight: Font.DemiBold; font.family: theme.persianFontFamily }
                Text { anchors.horizontalCenter: parent.horizontalCenter; text: i18n.s.noDevicesSub; color: theme.textTertiary; font.pixelSize: 11; font.family: theme.persianFontFamily }
                Rectangle {
                    anchors.horizontalCenter: parent.horizontalCenter
                    height: 26; width: emptyRefLbl.implicitWidth + 18; radius: 8
                    color: emptyRefMa.containsMouse ? theme.hover : theme.surface
                    border.width: 1; border.color: theme.hairline
                    Text { id: emptyRefLbl; anchors.centerIn: parent; text: i18n.s.refresh; color: theme.accent; font.pixelSize: 11; font.weight: Font.DemiBold; font.family: theme.persianFontFamily }
                    MouseArea { id: emptyRefMa; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: devicesModule.refreshNow() }
                }
            }
        }

        // Peripheral Studio Cards Grid
        GridView {
            visible: devicesModule.devices.length > 0
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            cellWidth: Math.max(154, Math.floor(width / Math.max(1, Math.min(4, Math.floor(width / 160)))))
            cellHeight: 196
            model: devicesModule.devices

            delegate: Item {
                width: GridView.view.cellWidth
                height: GridView.view.cellHeight

                Rectangle {
                    id: cardBox
                    anchors.fill: parent
                    anchors.margins: 4
                    radius: 14
                    color: theme.fill
                    border.width: 1
                    border.color: cardHover.hovered ? theme.outline : theme.hairline
                    HoverHandler { id: cardHover }

                    // Top Hover Controls: Reorder (< / >) & Rename (edit)
                    RowLayout {
                        anchors.top: parent.top; anchors.left: parent.left; anchors.right: parent.right
                        anchors.margins: 7
                        visible: cardHover.hovered && root.editingDeviceId !== modelData.id
                        z: 2

                        Rectangle {
                            visible: devicesModule.devices.length > 1 && index > 0
                            width: 19; height: 19; radius: 5
                            color: mvL.containsMouse ? theme.hover : theme.surface
                            AtollIcon { anchors.centerIn: parent; name: "chevron-left"; width: 10; height: 10; color: theme.textSecondary }
                            MouseArea { id: mvL; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: devicesModule.moveDevice(modelData.id, -1) }
                        }
                        Rectangle {
                            visible: devicesModule.devices.length > 1 && index < devicesModule.devices.length - 1
                            width: 19; height: 19; radius: 5
                            color: mvR.containsMouse ? theme.hover : theme.surface
                            AtollIcon { anchors.centerIn: parent; name: "chevron-right"; width: 10; height: 10; color: theme.textSecondary }
                            MouseArea { id: mvR; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: devicesModule.moveDevice(modelData.id, 1) }
                        }

                        Item { Layout.fillWidth: true }

                        Rectangle {
                            width: 19; height: 19; radius: 5
                            color: renBtn.containsMouse ? theme.hover : theme.surface
                            AtollIcon { anchors.centerIn: parent; name: "edit"; width: 10; height: 10; color: theme.textSecondary }
                            MouseArea {
                                id: renBtn; anchors.fill: parent; hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    root.editingDeviceId = modelData.id
                                    renInput.text = modelData.name
                                    renInput.forceActiveFocus()
                                }
                            }
                        }
                    }

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 10
                        spacing: 5

                        // Large 62px Ring + Device Icon + Charging Bolt
                        Item {
                            Layout.alignment: Qt.AlignHCenter
                            width: 62; height: 62

                            ConcentricRing {
                                anchors.fill: parent
                                outerProgress: modelData.percent >= 0 ? modelData.percent / 100.0 : 0
                                outerColor: modelData.color
                                strokeWidth: 4.5
                            }

                            AtollIcon {
                                anchors.centerIn: parent
                                width: 22; height: 22
                                name: modelData.kind === "other" ? "devices" : modelData.kind
                                color: theme.textPrimary
                            }

                            Rectangle {
                                visible: modelData.charging
                                width: 19; height: 19; radius: 9.5
                                anchors.right: parent.right; anchors.bottom: parent.bottom
                                color: theme.success
                                border.width: 2; border.color: theme.surface
                                AtollIcon { anchors.centerIn: parent; width: 10.5; height: 10.5; name: "bolt"; color: theme.onAccent }
                            }
                        }

                        // Percentage
                        Row {
                            Layout.alignment: Qt.AlignHCenter
                            spacing: 1
                            Text {
                                text: modelData.percent >= 0 ? i18n.digits(String(modelData.percent)) : "—"
                                color: (modelData.percent >= 0 && !modelData.charging && modelData.percent <= settings.deviceWarnThreshold)
                                       ? modelData.color : theme.textPrimary
                                font.pixelSize: 19
                                font.weight: Font.DemiBold
                                font.family: theme.persianFontFamily
                            }
                            Text {
                                visible: modelData.percent >= 0
                                text: "%"
                                color: theme.textSecondary
                                font.pixelSize: 11
                                anchors.bottom: parent.bottom
                                anchors.bottomMargin: 2
                            }
                        }

                        // L / R / Case Earbuds Split Badges (when reported)
                        Row {
                            visible: modelData.leftPercent >= 0 || modelData.rightPercent >= 0 || modelData.casePercent >= 0
                            Layout.alignment: Qt.AlignHCenter
                            spacing: 4

                            Rectangle {
                                visible: modelData.leftPercent >= 0
                                height: 16; width: lTxt.implicitWidth + 8; radius: 4
                                color: theme.surface
                                Text { id: lTxt; anchors.centerIn: parent; text: "L " + i18n.digits(modelData.leftPercent + "%"); color: theme.textSecondary; font.pixelSize: 9 }
                            }
                            Rectangle {
                                visible: modelData.rightPercent >= 0
                                height: 16; width: rTxt.implicitWidth + 8; radius: 4
                                color: theme.surface
                                Text { id: rTxt; anchors.centerIn: parent; text: "R " + i18n.digits(modelData.rightPercent + "%"); color: theme.textSecondary; font.pixelSize: 9 }
                            }
                            Rectangle {
                                visible: modelData.casePercent >= 0
                                height: 16; width: cTxt.implicitWidth + 8; radius: 4
                                color: theme.surface
                                Text { id: cTxt; anchors.centerIn: parent; text: "C " + i18n.digits(modelData.casePercent + "%"); color: theme.textTertiary; font.pixelSize: 9 }
                            }
                        }

                        // Device Name OR Inline Rename Input
                        Text {
                            visible: root.editingDeviceId !== modelData.id
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignHCenter
                            text: modelData.name
                            color: theme.textPrimary
                            font.pixelSize: 12
                            font.weight: Font.Medium
                            font.family: theme.persianFontFamily
                            elide: Text.ElideRight
                        }

                        Rectangle {
                            visible: root.editingDeviceId === modelData.id
                            Layout.fillWidth: true
                            height: 22; radius: 6
                            color: theme.inputBg
                            border.width: 1; border.color: theme.accent
                            TextInput {
                                id: renInput
                                anchors.fill: parent; anchors.margins: 3
                                horizontalAlignment: TextInput.AlignHCenter
                                color: theme.textPrimary
                                font.pixelSize: 11
                                font.family: theme.persianFontFamily
                                selectByMouse: true; clip: true
                                onActiveFocusChanged: {
                                    appController.textInputActive = activeFocus
                                    if (activeFocus) appController.activateWindow()
                                }
                                Component.onDestruction: if (activeFocus) appController.textInputActive = false
                                onAccepted: {
                                    devicesModule.renameDevice(modelData.id, text)
                                    focus = false
                                    root.editingDeviceId = ""
                                }
                                Keys.onEscapePressed: {
                                    focus = false
                                    root.editingDeviceId = ""
                                }
                            }
                        }

                        // Transport / Drain Estimate
                        Text {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignHCenter
                            text: modelData.estimateText.length > 0
                                  ? i18n.digits(modelData.estimateText)
                                  : (modelData.charging ? i18n.s.charging : modelData.transport)
                            color: modelData.charging ? theme.success : theme.textTertiary
                            font.pixelSize: 10
                            font.family: theme.persianFontFamily
                            elide: Text.ElideRight
                        }

                        Item { Layout.fillHeight: true }

                        // Island Bar Visibility Toggle Pill
                        Rectangle {
                            Layout.alignment: Qt.AlignHCenter
                            height: 19
                            width: visTxt.implicitWidth + 12
                            radius: 6
                            color: modelData.showInCollapsed
                                   ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.15)
                                   : Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.45)
                            border.width: 1
                            border.color: modelData.showInCollapsed
                                          ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.35)
                                          : theme.hairline

                            Text {
                                id: visTxt
                                anchors.centerIn: parent
                                text: modelData.showInCollapsed ? i18n.s.shownInBar : i18n.s.hiddenInBar
                                color: modelData.showInCollapsed ? theme.accent : theme.textTertiary
                                font.pixelSize: 9
                                font.weight: modelData.showInCollapsed ? Font.DemiBold : Font.Normal
                                font.family: theme.persianFontFamily
                            }
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: devicesModule.toggleCollapsedVisibility(modelData.id)
                            }
                        }
                    }
                }
            }
        }
    }
}
