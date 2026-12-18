import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import Kryu

Item {
    id: page

    property var selectedShells: ({})
    property string previewShell: "bash"

    // Default: bash + zsh selected.
    Component.onCompleted: {
        selectedShells = { "bash": true, "zsh": true, "fish": false, "powershell": false }
    }

    function applySelected() {
        for (const shell of envManager.shells) {
            if (selectedShells[shell.id] === true)
                envManager.applyToShell(shell.id)
        }
    }

    function applyAll() {
        envManager.applyAll()
    }

    Flickable {
        anchors.fill: parent
        contentHeight: contentCol.implicitHeight + 32
        clip: true

        ColumnLayout {
            id: contentCol
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: 16
            spacing: 16

            // Variables card
            MCard {
                Layout.fillWidth: true
                ColumnLayout {
                    spacing: 8
                    RowLayout {
                        Layout.fillWidth: true
                        Text {
                            text: qsTr("Environment Variables")
                            color: Theme.onSurface
                            font.pixelSize: Theme.fontSizeTitle
                            font.weight: Font.DemiBold
                            Layout.fillWidth: true
                        }
                        MChip { text: qsTr("auto from settings") }
                    }
                    Repeater {
                        model: envManager.variables
                        delegate: RowLayout {
                            required property var modelData
                            Layout.fillWidth: true
                            spacing: 16
                            Text {
                                text: modelData.name
                                color: Theme.primary
                                font.family: Theme.monoFamily
                                font.pixelSize: Theme.fontSizeBody
                                Layout.preferredWidth: 200
                            }
                            Text {
                                text: modelData.value
                                color: Theme.onSurface
                                font.family: Theme.monoFamily
                                font.pixelSize: Theme.fontSizeBody
                                elide: Text.ElideMiddle
                                Layout.fillWidth: true
                            }
                            Text {
                                text: modelData.description
                                color: Theme.onSurfaceVariant
                                font.pixelSize: Theme.fontSizeSmall
                                Layout.preferredWidth: 260
                                elide: Text.ElideRight
                            }
                        }
                    }
                    Text {
                        visible: envManager.variables.length === 0
                        text: qsTr("Set the Android SDK path in Settings first.")
                        color: Theme.warning
                        font.pixelSize: Theme.fontSizeBody
                    }
                }
            }

            // Shell targets card
            MCard {
                Layout.fillWidth: true
                ColumnLayout {
                    spacing: 12
                    Text {
                        text: qsTr("Apply to Shell")
                        color: Theme.onSurface
                        font.pixelSize: Theme.fontSizeTitle
                        font.weight: Font.DemiBold
                    }
                    Text {
                        text: qsTr("An environment block will be written between the '# >>> kryu-android-sdk-manager >>>' markers so it can be safely updated again.")
                        color: Theme.onSurfaceVariant
                        font.pixelSize: Theme.fontSizeSmall
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }
                    GridLayout {
                        columns: 2
                        columnSpacing: 24
                        rowSpacing: 8
                        Repeater {
                            model: envManager.shells
                            delegate: RowLayout {
                                required property var modelData
                                spacing: 10
                                CheckBox {
                                    checked: page.selectedShells[modelData.id] === true
                                    onToggled: {
                                        const copy = Object.assign({}, page.selectedShells)
                                        copy[modelData.id] = checked
                                        page.selectedShells = copy
                                    }
                                }
                                Text {
                                    text: modelData.label
                                    color: Theme.onSurface
                                    font.pixelSize: Theme.fontSizeBody
                                }
                            }
                        }
                    }
                    RowLayout {
                        spacing: 12
                        MButton {
                            text: qsTr("Apply to Selected Shells")
                            variant: "filled"
                            onClicked: page.applySelected()
                        }
                        MButton {
                            text: qsTr("Apply to All")
                            variant: "tonal"
                            onClicked: page.applyAll()
                        }
                    }
                }
            }

            // Preview card
            MCard {
                Layout.fillWidth: true
                Layout.preferredHeight: 260
                ColumnLayout {
                    spacing: 10
                    RowLayout {
                        Layout.fillWidth: true
                        Text {
                            text: qsTr("Script Preview")
                            color: Theme.onSurface
                            font.pixelSize: Theme.fontSizeTitle
                            font.weight: Font.DemiBold
                            Layout.fillWidth: true
                        }
                        ComboBox {
                            model: ["bash", "zsh", "fish", "powershell"]
                            currentIndex: 0
                            onActivated: function(index) { page.previewShell = currentText }
                            displayText: page.previewShell
                        }
                        MButton {
                            text: qsTr("Copy")
                            variant: "tonal"
                            onClicked: {
                                scriptText.selectAll()
                                scriptText.copy()
                            }
                        }
                    }
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        radius: Theme.radiusSmall
                        color: Theme.surface
                        border.color: Theme.outlineVariant
                        border.width: 1
                        clip: true
                        Flickable {
                            anchors.fill: parent
                            anchors.margins: 10
                            contentWidth: scriptText.implicitWidth
                            contentHeight: scriptText.implicitHeight
                            TextEdit {
                                id: scriptText
                                text: envManager.scriptForShell(page.previewShell)
                                readOnly: true
                                selectByMouse: true
                                color: Theme.onSurface
                                font.family: Theme.monoFamily
                                font.pixelSize: Theme.fontSizeSmall
                                wrapMode: TextEdit.NoWrap
                            }
                        }
                    }
                }
            }
        }
    }
}
