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
        else if (page.sdkPackageFor[name]) {
            const pkg = page.sdkPackageFor[name]
            AppState.confirm({
                title: qsTr("Install %1?").arg(pkg),
                text: qsTr("%1 comes with this SDK package. It is downloaded into the SDK folder; installing accepts its license.").arg(name),
                details: [pkg],
                confirmText: qsTr("Install"),
                glyph: Theme.iconCodes.download,
                onAccepted: () => sdkManager.install(pkg)
            })
        } else // aapt2 / apksigner live in build-tools: pick a version there
            AppState.currentPage = 1
    }

    function installTool(name) {
        const declare = toolDetector.installer === "mise" && appSettings.miseDeclareOnly
        AppState.confirm({
            title: declare ? qsTr("Add %1 to the mise config?").arg(name) : qsTr("Install %1?").arg(name),
            text: declare ? qsTr("Kryu runs this command; mise install installs it later.")
                          : qsTr("Kryu runs this command. It may ask for your password in a separate window."),
            details: [toolDetector.installCommand(name)],
            confirmText: qsTr("Install"),
            glyph: Theme.iconCodes.download,
            onAccepted: () => toolDetector.install(name)
        })
    }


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
                enabled: !appSettings.nixManaged
                options: toolDetector.installers.map(i => ({ label: i.label, unavailable: !i.available }))
                currentIndex: Math.max(0, ids.indexOf(toolDetector.installer))
                onActivated: index => {
                    const inst = toolDetector.installers[index]
                    if (inst.available)
                        appSettings.installer = inst.id
                    else if (inst.bootstrap !== "") {
                        AppState.confirm({
                            title: qsTr("Install %1?").arg(inst.label),
                            text: qsTr("%1 is not installed. Kryu will run its official installer:").arg(inst.label)
                                  + (inst.id === "mise" ? " " + qsTr("After installing mise, activate it in your shell (e.g. `mise activate fish`) so terminals see the tools too.") : ""),
                            details: [inst.bootstrap],
                            confirmText: qsTr("Install"),
                            glyph: Theme.iconCodes.download,
                            onAccepted: () => toolDetector.bootstrapInstaller(inst.id)
                        })
                    } else {
                        currentIndex = Math.max(0, ids.indexOf(toolDetector.installer))
                    }
                }
            }
            MButton {
                text: qsTr("Rescan")
                glyph: Theme.iconCodes.refresh
                variant: "outlined"
                busy: toolDetector.scanning
                onClicked: toolDetector.refresh()
            }
        }

        // Declarative Nix build: the Nix configuration owns the tools.
        MCard {
            visible: appSettings.nixManaged
            Layout.fillWidth: true
            padding: 14
            Text {
                text: qsTr("Managed by your Nix configuration")
                color: Theme.textOnSurface
                font.pixelSize: Theme.fontSizeBody
                wrapMode: Text.Wrap; Layout.fillWidth: true
            }
            HoverHandler { id: nixManagedHover }
            ToolTip.visible: nixManagedHover.hovered
            ToolTip.delay: 500
            ToolTip.text: qsTr("Tools are installed declaratively: add a package to programs.kryu-android-sdk-manager.tools (or home.packages) and rebuild.")
        }

        // mise is declarative: its global config lists the tools.
        MCard {
            visible: toolDetector.installer === "mise"
            Layout.fillWidth: true
            padding: 14
            RowLayout {
                Layout.fillWidth: true
                spacing: 12
                MCheckbox {
                    checked: appSettings.miseDeclareOnly
                    onToggled: appSettings.miseDeclareOnly = !checked
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    Text {
                        text: qsTr("Only add to the mise config")
                        color: Theme.textOnSurface
                        font.pixelSize: Theme.fontSizeBody; font.weight: Font.Medium
                    }
                    Text {
                        text: toolDetector.miseMissing > 0
                              ? qsTr("%n tool(s) in your mise config are not installed yet.", "", toolDetector.miseMissing)
                              : qsTr("Install records each tool in %1 without installing it; mise install sets them all up, here or on another computer.").arg(toolDetector.miseConfigFile)
                        color: toolDetector.miseMissing > 0 ? Theme.warning : Theme.textOnSurfaceVariant
                        font.pixelSize: Theme.fontSizeSmall
                        wrapMode: Text.Wrap; Layout.fillWidth: true
                    }
                }
                MButton {
                    text: qsTr("Open config")
                    variant: "outlined"
                    onClicked: Qt.openUrlExternally(appSettings.toUrl(toolDetector.miseConfigFile))
                }
                MButton {
                    visible: toolDetector.miseMissing > 0
                    text: qsTr("Install all (mise install)")
                    glyph: Theme.iconCodes.download
                    variant: "filled"
                    enabled: toolDetector.installing === ""
                    busy: toolDetector.installing === "mise install"
                    onClicked: AppState.confirm({
                        title: qsTr("Install the tools in your mise config?"),
                        text: qsTr("Kryu runs mise install, which installs every tool the config lists."),
                        details: [toolDetector.miseConfigFile],
                        confirmText: qsTr("Install"),
                        glyph: Theme.iconCodes.download,
                        onAccepted: () => toolDetector.installDeclared()
                    })
                }
            }
        }

        ScrollView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentWidth: availableWidth
            rightPadding: ScrollBar.vertical.visible ? ScrollBar.vertical.width : 0 // Material bars overlay the content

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
                                MChip { // installed by mise but not on PATH (mise not activated)
                                    visible: modelData.viaMise === true
                                    text: qsTr("via mise")
                                    ToolTip.visible: viaMiseHover.hovered
                                    ToolTip.text: qsTr("Installed by mise but not on PATH: activate mise in your shell, or apply Environment › mise.")
                                    HoverHandler { id: viaMiseHover }
                                }
                                MChip {
                                    visible: modelData.declaredMissing === true
                                    text: qsTr("In mise config")
                                    tone: "update"
                                }
                                MButton {
                                    readonly property bool sdk: modelData.primary
                                    visible: !modelData.installed && !modelData.declaredMissing && (sdk || modelData.installable)
                                    text: toolDetector.installing === modelData.name ? qsTr("Installing…")
                                        : sdk ? qsTr("Install via SDK")
                                        : toolDetector.installer === "mise" && appSettings.miseDeclareOnly ? qsTr("Add to config")
                                        : qsTr("Install")
                                    glyph: Theme.iconCodes.download
                                    variant: "tonal"
                                    busy: toolDetector.installing === modelData.name
                                    // Others queue behind running work; the command-line tools download doesn't.
                                    enabled: !sdk ? toolDetector.installing !== modelData.name
                                           : modelData.name === "sdkmanager" || modelData.name === "avdmanager"
                                             ? !sdkManager.busy && sdkManager.downloadProgress < 0 : true
                                    onClicked: sdk ? page.installSdkTool(modelData.name)
                                                   : page.installTool(modelData.name)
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
}
