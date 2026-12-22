import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import Kryu

// Primary Android SDK tools first, then the supporting toolchains for each
// development stack (Java/Kotlin, Flutter, React Native, …).
Item {
    id: page

    readonly property var groupOrder: ["Android SDK", "Java & Kotlin", "Flutter", "React Native", "Other frameworks"]
    readonly property var groupLabels: ({
        "Android SDK": qsTr("Android SDK — primary tools"),
        "Java & Kotlin": qsTr("Java & Kotlin (native Android)"),
        "Flutter": qsTr("Flutter"),
        "React Native": qsTr("React Native / JavaScript"),
        "Other frameworks": qsTr("Other frameworks")
    })

    function toolsIn(group) {
        return toolDetector.tools.filter(t => t.group === group)
    }
    function foundIn(group) {
        return toolsIn(group).filter(t => t.installed).length
    }

    // Missing primary tools come from the SDK itself, not a dev-env manager.
    readonly property var sdkPackageFor: ({
        "adb": "platform-tools", "fastboot": "platform-tools", "emulator": "emulator"
    })

    function installSdkTool(name) {
        if (name === "sdkmanager" || name === "avdmanager")
            sdkManager.installCmdlineTools()
        else if (page.sdkPackageFor[name])
            sdkManager.install(page.sdkPackageFor[name])
        else // aapt2 / apksigner live in build-tools: pick a version there
            AppState.currentPage = 1
    }

    Component.onCompleted: toolDetector.refresh()

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 14

        RowLayout {
            Layout.fillWidth: true
            spacing: 12
            Text {
                text: qsTr("Detected Toolchain")
                color: Theme.textOnSurface
                font.pixelSize: Theme.fontSizeTitle
                font.weight: Font.DemiBold
                Layout.fillWidth: true
            }
            Text {
                text: qsTr("Install with")
                color: Theme.textOnSurfaceVariant
                font.pixelSize: Theme.fontSizeBody
            }
            MSegmented {
                readonly property var ids: toolDetector.installers.map(i => i.id)
                options: toolDetector.installers.map(i => ({ label: i.label, unavailable: !i.available }))
                currentIndex: Math.max(0, ids.indexOf(toolDetector.installer))
                onActivated: index => {
                    const inst = toolDetector.installers[index]
                    if (inst.available)
                        appSettings.installer = inst.id
                    else if (inst.bootstrap !== "") {
                        bootstrapDialog.installer = inst
                        bootstrapDialog.open()
                    } else {
                        currentIndex = Math.max(0, ids.indexOf(toolDetector.installer))
                    }
                }
            }
            MButton {
                text: qsTr("Rescan")
                glyph: Theme.iconCodes.refresh
                variant: "tonal"
                busy: toolDetector.scanning
                onClicked: toolDetector.refresh()
            }
        }

        ScrollView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentWidth: availableWidth

            ColumnLayout {
                width: parent.width
                spacing: 16

                Repeater {
                    model: page.groupOrder
                    delegate: MCard {
                        id: card
                        required property string modelData
                        Layout.fillWidth: true
                        cardColor: modelData === "Android SDK" ? Theme.primaryContainer : Theme.surfaceContainer
                        readonly property color fg: modelData === "Android SDK" ? Theme.textOnPrimaryContainer : Theme.textOnSurface
                        readonly property color fgVariant: modelData === "Android SDK"
                            ? Theme.textOnPrimaryContainer : Theme.textOnSurfaceVariant

                        RowLayout {
                            Layout.fillWidth: true
                            Layout.bottomMargin: 4
                            Text {
                                text: page.groupLabels[card.modelData]
                                color: card.fg
                                font.pixelSize: 16
                                font.weight: Font.DemiBold
                                Layout.fillWidth: true
                            }
                            MChip {
                                text: qsTr("%1 / %2 found").arg(page.foundIn(card.modelData))
                                                         .arg(page.toolsIn(card.modelData).length)
                            }
                        }

                        Repeater {
                            model: page.toolsIn(card.modelData)
                            delegate: RowLayout {
                                required property var modelData
                                Layout.fillWidth: true
                                Layout.preferredHeight: 36
                                spacing: 14

                                Text {
                                    text: modelData.installed ? Theme.iconCodes.checkCircle : Theme.iconCodes.warningIcon
                                    color: modelData.installed ? Theme.success
                                         : (card.modelData === "Android SDK" ? Theme.warning : card.fgVariant)
                                    opacity: modelData.installed || card.modelData === "Android SDK" ? 1 : 0.6
                                    font.family: Theme.iconFontFamily
                                    font.pixelSize: 18
                                }
                                Text {
                                    text: modelData.name
                                    color: card.fg
                                    font.family: Theme.monoFamily
                                    font.pixelSize: Theme.fontSizeBody
                                    font.weight: Font.Medium
                                    Layout.preferredWidth: 110
                                }
                                Text {
                                    text: modelData.hint
                                    color: card.fgVariant
                                    font.pixelSize: Theme.fontSizeSmall
                                    elide: Text.ElideRight
                                    Layout.preferredWidth: 240
                                }
                                Text {
                                    text: modelData.path !== "" ? modelData.path : qsTr("not found")
                                    color: card.fgVariant
                                    opacity: modelData.installed ? 1 : 0.7
                                    font.family: Theme.monoFamily
                                    font.pixelSize: Theme.fontSizeSmall
                                    elide: Text.ElideMiddle
                                    Layout.fillWidth: true
                                }
                                MButton {
                                    readonly property bool sdk: modelData.primary
                                    visible: !modelData.installed && (sdk || modelData.installable)
                                    text: toolDetector.installing === modelData.name ? qsTr("Installing…")
                                        : sdk ? qsTr("Install via SDK") : qsTr("Install")
                                    glyph: Theme.iconCodes.download
                                    variant: "tonal"
                                    busy: toolDetector.installing === modelData.name
                                    enabled: sdk ? !sdkManager.busy : toolDetector.installing === ""
                                    onClicked: sdk ? page.installSdkTool(modelData.name)
                                                   : toolDetector.install(modelData.name)
                                    ToolTip.visible: hovered && !sdk
                                    ToolTip.delay: 500
                                    ToolTip.text: sdk ? "" : toolDetector.installCommand(modelData.name)
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    Dialog {
        id: bootstrapDialog
        property var installer: ({ label: "", bootstrap: "" })
        modal: true
        anchors.centerIn: Overlay.overlay
        width: 520
        title: qsTr("Install %1?").arg(installer.label)
        standardButtons: Dialog.Ok | Dialog.Cancel
        onAccepted: toolDetector.bootstrapInstaller(installer.id)

        contentItem: ColumnLayout {
            spacing: 10
            Text {
                text: qsTr("%1 is not installed. Kryu will run its official installer:").arg(bootstrapDialog.installer.label)
                color: Theme.textOnSurface
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }
            Text {
                text: bootstrapDialog.installer.bootstrap
                color: Theme.primary
                font.family: Theme.monoFamily
                font.pixelSize: Theme.fontSizeSmall
                wrapMode: Text.WrapAnywhere
                Layout.fillWidth: true
            }
            Text {
                text: qsTr("After installing mise, activate it in your shell (e.g. `mise activate fish`) so terminals see the tools too.")
                visible: bootstrapDialog.installer.id === "mise"
                color: Theme.textOnSurfaceVariant
                font.pixelSize: Theme.fontSizeSmall
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }
        }
    }
}
