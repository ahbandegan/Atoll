import QtQuick
import QtQuick.Layouts
import "../components"

Item {
    id: root

    // Clean Empty State
    Column {
        anchors.centerIn: parent
        spacing: 8
        visible: devicesModule.devices.length === 0
        AtollIcon { anchors.horizontalCenter: parent.horizontalCenter; name: "devices"; width: 32; height: 32; color: theme.textTertiary }
        Text { anchors.horizontalCenter: parent.horizontalCenter; text: "No wireless peripherals reporting battery"; color: theme.textSecondary; font.pixelSize: 14; font.weight: Font.Medium }
        Text { anchors.horizontalCenter: parent.horizontalCenter; text: "Monitors UPower, BlueZ Bluetooth Battery1, and read-only HID devices automatically"; color: theme.textTertiary; font.pixelSize: 10 }
    }

    // BrimDeck-style Borderless Large Battery Rings Grid
    GridView {
        visible: devicesModule.devices.length > 0
        anchors.fill: parent
        anchors.topMargin: 8
        clip: true
        cellWidth: Math.max(136, Math.floor(width / Math.max(1, Math.min(5, Math.floor(width / 145)))))
        cellHeight: 168
        model: devicesModule.devices

        delegate: Item {
            width: GridView.view.cellWidth
            height: GridView.view.cellHeight

            ColumnLayout {
                anchors.centerIn: parent
                width: parent.width - 14
                spacing: 6

                // Large 68px Ring + Crisp Vector Device Icon + Charging Bolt Badge
                Item {
                    Layout.alignment: Qt.AlignHCenter
                    width: 68; height: 68

                    ConcentricRing {
                        anchors.fill: parent
                        outerProgress: modelData.percent >= 0 ? modelData.percent / 100.0 : 0
                        outerColor: modelData.color
                        strokeWidth: 4.5
                    }

                    AtollIcon {
                        anchors.centerIn: parent
                        width: 24; height: 24
                        name: modelData.kind === "other" ? "devices" : modelData.kind
                        color: theme.textPrimary
                    }

                    // Charging bolt badge at bottom-right (matches BrimDeck devices.png)
                    Rectangle {
                        visible: modelData.charging
                        width: 20; height: 20; radius: 10
                        anchors.right: parent.right; anchors.bottom: parent.bottom
                        color: theme.success
                        border.width: 2; border.color: theme.surface
                        AtollIcon { anchors.centerIn: parent; width: 11; height: 11; name: "bolt"; color: theme.onAccent }
                    }
                }

                // Bold Percentage
                Row {
                    Layout.alignment: Qt.AlignHCenter
                    spacing: 1
                    Text {
                        text: modelData.percent >= 0 ? String(modelData.percent) : "—"
                        color: (modelData.percent >= 0 && !modelData.charging && modelData.percent <= settings.deviceWarnThreshold)
                               ? modelData.color : theme.textPrimary
                        font.pixelSize: 20; font.weight: Font.Medium
                    }
                    Text {
                        visible: modelData.percent >= 0
                        text: "%"
                        color: theme.textSecondary; font.pixelSize: 11
                        anchors.bottom: parent.bottom; anchors.bottomMargin: 3
                    }
                }

                // Device Name
                Text {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: modelData.name
                    color: theme.textPrimary
                    font.pixelSize: 12; font.weight: Font.Medium
                    elide: Text.ElideRight
                }

                // Transport / Status / Time Estimate
                Text {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: modelData.estimateText.length > 0
                          ? modelData.estimateText
                          : (modelData.charging ? "Charging" : modelData.transport)
                    color: modelData.charging ? theme.success : theme.textTertiary
                    font.pixelSize: 10
                    elide: Text.ElideRight
                }
            }

            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: devicesModule.toggleCollapsedVisibility(modelData.id)
            }
        }
    }
}
