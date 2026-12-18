import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import Kryu

Item {
    id: page

    property string avdName: ""
    property string systemImagePath: ""
    property string deviceId: ""

    function refresh() {
        sdkManager.refresh()
        avdManager.refresh()
    }

    Component.onCompleted: refresh()

    RowLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 16

        // ---------- Left: AVD list ----------
        Rectangle {
            Layout.preferredWidth: 340
            Layout.fillHeight: true
            radius: Theme.radiusLarge
            color: Theme.surfaceContainer

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 16
                spacing: 10

                RowLayout {
                    Layout.fillWidth: true
                    Text {
                        text: qsTr("Emulator (AVD)")
                        color: Theme.onSurface
                        font.pixelSize: Theme.fontSizeTitle
                        font.weight: Font.DemiBold
                        Layout.fillWidth: true
                    }
                    MButton {
                        text: "Refresh"
                        variant: "text"
                        enabled: !avdManager.busy && !sdkManager.busy
                        onClicked: page.refresh()
                    }
                }

                Text {
                    visible: avdManager.avds.length === 0
                    text: qsTr("No AVD yet.\nCreate one in the panel on the right.")
                    color: Theme.onSurfaceVariant
                    horizontalAlignment: Text.AlignHCenter
                    Layout.fillWidth: true
                    topPadding: 24
                }

                ListView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: 8
                    model: avdManager.avds

                    delegate: Rectangle {
                        required property var modelData
                        required property int index

                        width: ListView.view.width
                        height: avdCol.implicitHeight + 24
                        radius: Theme.radiusMedium
                        color: Theme.surface
                        border.color: Theme.outlineVariant
                        border.width: 1

                        ColumnLayout {
                            id: avdCol
                            anchors.fill: parent
                            anchors.margins: 12
                            spacing: 6

                            RowLayout {
                                Layout.fillWidth: true
                                Text {
                                    text: modelData.name
                                    color: Theme.onSurface
                                    font.pixelSize: Theme.fontSizeBody
                                    font.weight: Font.Medium
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }
                            }
                            Text {
                                text: [modelData.target, modelData.abi, modelData.ramSize ? modelData.ramSize + " MB RAM" : ""].filter(s => s && s !== "").join("  ·  ")
                                color: Theme.onSurfaceVariant
                                font.pixelSize: Theme.fontSizeSmall
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }
                            RowLayout {
                                spacing: 8
                                MButton {
                                    text: qsTr("Start")
                                    variant: "tonal"
                                    onClicked: avdManager.launchAvd(modelData.name)
                                }
                                MButton {
                                    text: qsTr("Delete")
                                    variant: "text"
                                    onClicked: {
                                        deleteDialog.name = modelData.name
                                        deleteDialog.open()
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }

        // ---------- Right: create form + system images ----------
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 16

            ScrollView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                contentWidth: availableWidth

                ColumnLayout {
                    width: parent.width
                    spacing: 16

                    MCard {
                        Layout.fillWidth: true
                        ColumnLayout {
                            spacing: 14
                            Text {
                                text: qsTr("Create New AVD")
                                color: Theme.onSurface
                                font.pixelSize: Theme.fontSizeTitle
                                font.weight: Font.DemiBold
                            }

                            MTextField {
                                label: qsTr("AVD name")
                                placeholderText: qsTr("e.g. Pixel_6_API_34")
                                text: page.avdName
                                onTextEdited: page.avdName = text
                                Layout.fillWidth: true
                            }

                            ColumnLayout {
                                spacing: 6
                                Layout.fillWidth: true
                                Text {
                                    text: "System Image"
                                    color: Theme.onSurfaceVariant
                                    font.pixelSize: Theme.fontSizeSmall
                                }
                                ComboBox {
                                    id: imageCombo
                                    Layout.fillWidth: true
                                    model: avdManager.systemImages
                                    textRole: "path"
                                    displayText: page.systemImagePath !== "" ? page.systemImagePath : qsTr("Select a system image…")
                                    popup.width: imageCombo.width
                                    onActivated: function(index) {
                                        page.systemImagePath = avdManager.systemImages[index].path
                                    }
                                    delegate: ItemDelegate {
                                        required property var modelData
                                        width: imageCombo.width
                                        text: modelData.path
                                        font.pixelSize: Theme.fontSizeSmall
                                    }
                                }
                            }

                            ColumnLayout {
                                spacing: 6
                                Layout.fillWidth: true
                                Text {
                                    text: qsTr("Device Profile (optional)")
                                    color: Theme.onSurfaceVariant
                                    font.pixelSize: Theme.fontSizeSmall
                                }
                                ComboBox {
                                    id: deviceCombo
                                    Layout.fillWidth: true
                                    model: avdManager.devices
                                    displayText: {
                                        if (page.deviceId === "") return qsTr("Default")
                                        for (const d of avdManager.devices)
                                            if (d.id === page.deviceId) return d.name + " (" + d.id + ")"
                                        return page.deviceId
                                    }
                                    popup.width: deviceCombo.width
                                    onActivated: function(index) {
                                        page.deviceId = avdManager.devices[index].id
                                    }
                                    delegate: ItemDelegate {
                                        required property var modelData
                                        width: deviceCombo.width
                                        text: modelData.name + " (" + modelData.id + ")"
                                        font.pixelSize: Theme.fontSizeSmall
                                    }
                                }
                            }

                            RowLayout {
                                spacing: 12
                                MButton {
                                    text: qsTr("Create AVD")
                                    variant: "filled"
                                    enabled: page.avdName.trim() !== "" && page.systemImagePath !== ""
                                             && !avdManager.busy && !sdkManager.busy
                                    onClicked: avdManager.createAvd(page.avdName.trim(), page.systemImagePath, page.deviceId)
                                }
                                Text {
                                    visible: avdManager.systemImages.length === 0
                                    text: qsTr("No system image installed — install one via SDK Packages.")
                                    color: Theme.warning
                                    font.pixelSize: Theme.fontSizeSmall
                                    Layout.fillWidth: true
                                    wrapMode: Text.WordWrap
                                }
                            }
                        }
                    }

                    MCard {
                        Layout.fillWidth: true
                        ColumnLayout {
                            spacing: 8
                            Text {
                                text: qsTr("Installed System Images")
                                color: Theme.onSurface
                                font.pixelSize: Theme.fontSizeTitle
                                font.weight: Font.DemiBold
                            }
                            Repeater {
                                model: avdManager.systemImages
                                delegate: Text {
                                    required property var modelData
                                    text: "• " + modelData.path
                                    color: Theme.onSurfaceVariant
                                    font.family: Theme.monoFamily
                                    font.pixelSize: Theme.fontSizeSmall
                                    elide: Text.ElideMiddle
                                    Layout.fillWidth: true
                                }
                            }
                            Text {
                                visible: avdManager.systemImages.length === 0
                                text: qsTr("No system image installed.")
                                color: Theme.onSurfaceVariant
                                font.pixelSize: Theme.fontSizeBody
                            }
                        }
                    }
                }
            }
        }
    }

    Dialog {
        id: deleteDialog
        property string name: ""
        modal: true
        title: qsTr("Delete AVD")
        width: 460
        height: 190
        standardButtons: Dialog.Yes | Dialog.No
        onAccepted: avdManager.deleteAvd(name)

        contentItem: Text {
            text: qsTr("Delete emulator '%1'? This cannot be undone.").arg(deleteDialog.name)
            color: Theme.onSurface
            font.pixelSize: Theme.fontSizeBody
            wrapMode: Text.WordWrap
            width: 380
        }
    }
}
