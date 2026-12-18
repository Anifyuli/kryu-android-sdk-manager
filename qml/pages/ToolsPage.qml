import QtQuick
import QtQuick.Layouts
import Kryu
import Kryu.components

Item {
    id: page

    function toolCount() {
        let found = 0
        for (const t of toolDetector.tools)
            if (t.installed) found++
        return found
    }

    Component.onCompleted: toolDetector.refresh()

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 12

        RowLayout {
            Layout.fillWidth: true
            spacing: 12
            Text {
                text: "Toolchain Terdeteksi"
                color: Theme.onSurface
                font.pixelSize: Theme.fontSizeTitle
                font.weight: Font.DemiBold
                Layout.fillWidth: true
            }
            MChip { text: toolCount() + " / " + toolDetector.tools.length + " terpasang" }
            MButton {
                text: "Pindai Ulang"
                variant: "tonal"
                enabled: !toolDetector.scanning
                onClicked: toolDetector.refresh()
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: Theme.radiusLarge
            color: Theme.surfaceContainer
            clip: true

            ListView {
                anchors.fill: parent
                anchors.margins: 8
                clip: true
                spacing: 4
                model: toolDetector.tools

                delegate: Rectangle {
                    required property var modelData
                    required property int index

                    width: ListView.view.width
                    height: 56
                    radius: Theme.radiusMedium
                    color: hover.hovered ? Theme.surfaceContainerHigh : "transparent"

                    HoverHandler { id: hover }

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 16
                        anchors.rightMargin: 16
                        spacing: 14

                        Rectangle {
                            width: 10; height: 10; radius: 5
                            color: modelData.installed ? Theme.success : Theme.error
                            Layout.alignment: Qt.AlignVCenter
                        }
                        Text {
                            text: modelData.name
                            color: Theme.onSurface
                            font.pixelSize: Theme.fontSizeBody
                            font.weight: Font.Medium
                            Layout.preferredWidth: 110
                        }
                        Text {
                            text: modelData.path !== "" ? modelData.path : "tidak ditemukan"
                            color: modelData.installed ? Theme.onSurfaceVariant : Theme.error
                            font.family: Theme.monoFamily
                            font.pixelSize: Theme.fontSizeSmall
                            elide: Text.ElideMiddle
                            Layout.fillWidth: true
                        }
                        Text {
                            visible: modelData.version !== undefined && modelData.version !== ""
                            text: modelData.version
                            color: Theme.onSurfaceVariant
                            font.pixelSize: Theme.fontSizeSmall
                            elide: Text.ElideRight
                            Layout.maximumWidth: 320
                        }
                    }
                }
            }
        }
    }
}
