import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import Kryu

Item {
    id: page

    // Shell profiles are the user's files: say which ones change.
    function confirmApply(shells, apply) {
        AppState.confirm({
            title: qsTr("Update %1 shell profile(s)?").arg(shells.length),
            text: qsTr("Kryu writes ANDROID_HOME, PATH and the other variables between its own marker lines, replacing an earlier Kryu block. The rest of each file stays as it is. Open a new terminal afterwards."),
            details: shells.map(s => s.label + ":  " + s.profile),
            confirmText: qsTr("Apply"),
            glyph: Theme.iconCodes.terminal,
            onAccepted: apply
        })
    }

    property var selectedShells: ({})
    property string previewShell: "bash"

    // Default selection: shells that exist here, login shell first.
    function resetSelection() {
        const sel = ({})
        for (const shell of envManager.shells)
            sel[shell.id] = shell.installed
        selectedShells = sel
        for (const shell of envManager.shells)
            if (shell.current) previewShell = shell.id
    }

    Component.onCompleted: resetSelection()

    function statusChip(status) {
        if (status === "ok") return { text: qsTr("Active"), tone: "success" }
        if (status === "differs") return { text: qsTr("Different value"), tone: "warning" }
        return { text: qsTr("Not set in session"), tone: "neutral" }
    }

    Flickable {
        anchors.fill: parent
        contentHeight: contentCol.implicitHeight + 40
        clip: true
        ScrollBar.vertical: ScrollBar {}

        ColumnLayout {
            id: contentCol
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: 20
            spacing: 16

            // Variables card
            MCard {
                Layout.fillWidth: true
                RowLayout {
                    Layout.fillWidth: true
                    Text {
                        text: qsTr("Environment Variables")
                        color: Theme.textOnSurface
                        font.pixelSize: Theme.fontSizeTitle
                        font.weight: Font.DemiBold
                        Layout.fillWidth: true
                    }
                    MButton {
                        text: qsTr("Re-detect")
                        glyph: Theme.iconCodes.refresh
                        variant: "text"
                        onClicked: envManager.refresh()
                    }
                }
                Text {
                    text: qsTr("Values come from Settings. “Session” is what the environment Kryu was started from exports.")
                    color: Theme.textOnSurfaceVariant
                    font.pixelSize: Theme.fontSizeSmall
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                    Layout.bottomMargin: 6
                }
                Repeater {
                    model: envManager.variables
                    delegate: RowLayout {
                        required property var modelData
                        readonly property var chip: page.statusChip(modelData.status)
                        Layout.fillWidth: true
                        Layout.preferredHeight: 44
                        spacing: 16
                        Text {
                            text: modelData.name
                            color: Theme.primaryText
                            font.family: Theme.monoFamily
                            font.pixelSize: Theme.fontSizeBody
                            Layout.preferredWidth: 180
                        }
                        ColumnLayout {
                            spacing: 2
                            Layout.fillWidth: true
                            Text {
                                text: modelData.value
                                color: Theme.textOnSurface
                                font.family: Theme.monoFamily
                                font.pixelSize: Theme.fontSizeBody
                                elide: Text.ElideMiddle
                                Layout.fillWidth: true
                            }
                            Text {
                                visible: modelData.status === "differs"
                                text: qsTr("session: %1").arg(modelData.current)
                                color: Theme.warning
                                font.family: Theme.monoFamily
                                font.pixelSize: Theme.fontSizeSmall
                                elide: Text.ElideMiddle
                                Layout.fillWidth: true
                            }
                        }
                        MChip { text: chip.text; tone: chip.tone }
                    }
                }
                Repeater {
                    model: envManager.pathEntries
                    delegate: RowLayout {
                        required property var modelData
                        Layout.fillWidth: true
                        Layout.preferredHeight: 36
                        spacing: 16
                        Text {
                            text: "PATH"
                            color: Theme.primaryText
                            font.family: Theme.monoFamily
                            font.pixelSize: Theme.fontSizeBody
                            Layout.preferredWidth: 180
                        }
                        Text {
                            text: modelData.dir
                            color: Theme.textOnSurface
                            font.family: Theme.monoFamily
                            font.pixelSize: Theme.fontSizeBody
                            elide: Text.ElideMiddle
                            Layout.fillWidth: true
                        }
                        MChip {
                            readonly property var chip: page.statusChip(modelData.inPath ? "ok" : "unset")
                            text: modelData.inPath ? qsTr("In PATH") : qsTr("Not in PATH")
                            tone: chip.tone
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

            // Conflicting definitions
            MCard {
                visible: envManager.externalDefinitions.length > 0
                Layout.fillWidth: true
                cardColor: Theme.warningContainer
                Text {
                    text: qsTr("Also defined outside Kryu")
                    color: Theme.textOnTertiaryContainer
                    font.pixelSize: 16
                    font.weight: Font.DemiBold
                }
                Text {
                    text: qsTr("These lines may override or duplicate the managed block. Remove them if they point to a different SDK or JDK.")
                    color: Theme.textOnTertiaryContainer
                    font.pixelSize: Theme.fontSizeSmall
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }
                Repeater {
                    model: envManager.externalDefinitions
                    delegate: Text {
                        required property var modelData
                        text: modelData.file + ":" + modelData.line + "   " + modelData.text
                        color: Theme.textOnTertiaryContainer
                        font.family: Theme.monoFamily
                        font.pixelSize: Theme.fontSizeSmall
                        elide: Text.ElideMiddle
                        Layout.fillWidth: true
                    }
                }
            }

            // Shell targets card
            MCard {
                Layout.fillWidth: true
                Text {
                    text: qsTr("Apply to Shell")
                    color: Theme.textOnSurface
                    font.pixelSize: Theme.fontSizeTitle
                    font.weight: Font.DemiBold
                }
                Text {
                    visible: appSettings.nixManaged
                    text: qsTr("Managed by your Nix configuration")
                    color: Theme.textOnSurfaceVariant
                    font.pixelSize: Theme.fontSizeSmall
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                    Layout.bottomMargin: 6
                    HoverHandler { id: nixManagedHover }
                    ToolTip.visible: nixManagedHover.hovered
                    ToolTip.delay: 500
                    ToolTip.text: qsTr("The variables come from programs.kryu-android-sdk-manager (environment.variables / home.sessionVariables), so Kryu does not edit shell profiles. Change the configuration and rebuild instead.")
                }
                Text {
                    text: qsTr("An environment block is written between the '# >>> kryu-android-sdk-manager >>>' markers so it can be safely updated again.")
                    color: Theme.textOnSurfaceVariant
                    font.pixelSize: Theme.fontSizeSmall
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                    Layout.bottomMargin: 6
                }
                Repeater {
                    model: envManager.shells
                    delegate: RowLayout {
                        required property var modelData
                        Layout.fillWidth: true
                        Layout.preferredHeight: 44
                        spacing: 14
                        opacity: modelData.installed ? 1 : 0.55
                        MCheckbox {
                            checked: page.selectedShells[modelData.id] === true
                            onToggled: {
                                const copy = Object.assign({}, page.selectedShells)
                                copy[modelData.id] = checked
                                page.selectedShells = copy
                            }
                        }
                        Text {
                            text: modelData.label
                            color: Theme.textOnSurface
                            font.pixelSize: Theme.fontSizeBody
                            font.weight: Font.Medium
                            Layout.preferredWidth: 100
                        }
                        Text {
                            text: modelData.profile
                            color: Theme.textOnSurfaceVariant
                            font.family: Theme.monoFamily
                            font.pixelSize: Theme.fontSizeSmall
                            elide: Text.ElideMiddle
                            Layout.fillWidth: true
                        }
                        MChip { visible: modelData.current; text: qsTr("Login shell") }
                        MChip {
                            visible: !modelData.installed
                            text: qsTr("Not installed")
                            tone: "neutral"
                        }
                        MChip {
                            visible: modelData.configured
                            text: qsTr("Configured")
                            tone: "success"
                        }
                    }
                }
                RowLayout {
                    visible: !appSettings.nixManaged
                    spacing: 12
                    Layout.topMargin: 6
                    MButton {
                        text: qsTr("Apply to Selected Shells")
                        variant: "filled"
                        enabled: Object.values(page.selectedShells).some(v => v)
                        onClicked: {
                            const shells = envManager.shells.filter(s => page.selectedShells[s.id] === true)
                            page.confirmApply(shells, () => {
                                for (const shell of shells)
                                    envManager.applyToShell(shell.id)
                            })
                        }
                    }
                    MButton {
                        text: qsTr("Apply to All Installed")
                        variant: "tonal"
                        onClicked: page.confirmApply(envManager.shells.filter(s => s.installed),
                                                     () => envManager.applyAll())
                    }
                }
            }

            // Preview card
            MCard {
                Layout.fillWidth: true
                Layout.preferredHeight: 280
                RowLayout {
                    Layout.fillWidth: true
                    Text {
                        text: qsTr("Script Preview")
                        color: Theme.textOnSurface
                        font.pixelSize: Theme.fontSizeTitle
                        font.weight: Font.DemiBold
                        Layout.fillWidth: true
                    }
                    MSegmented {
                        options: ["bash", "zsh", "fish", "powershell", "mise"]
                        currentIndex: Math.max(0, options.indexOf(page.previewShell))
                        onActivated: index => page.previewShell = options[index]
                    }
                    MButton {
                        text: qsTr("Copy")
                        variant: "tonal"
                        onClicked: {
                            scriptText.selectAll()
                            scriptText.copy()
                            scriptText.deselect()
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
                        id: scriptView
                        anchors.fill: parent
                        anchors.margins: 12
                        clip: true
                        contentWidth: width
                        contentHeight: scriptText.implicitHeight
                        boundsBehavior: Flickable.StopAtBounds
                        ScrollBar.vertical: ScrollBar { policy: scriptView.contentHeight > scriptView.height ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff }

                        // Where each line starts in the text: a wrapped line
                        // keeps one number, at its first row.
                        readonly property var lineStarts: {
                            const t = scriptText.text
                            const starts = [0]
                            for (let i = 0; i < t.length; ++i)
                                if (t[i] === "\n" && i + 1 < t.length) starts.push(i + 1)
                            return starts
                        }
                        readonly property int gutter: String(lineStarts.length).length * numberMetrics.advanceWidth + 14
                        TextMetrics { id: numberMetrics; font: scriptText.font; text: "0" }

                        Repeater {
                            model: scriptView.lineStarts.length
                            Text {
                                required property int index
                                width: scriptView.gutter - 10
                                // Depends on the layout, so it follows rewrapping.
                                y: (scriptText.width, scriptText.contentHeight,
                                    scriptText.positionToRectangle(scriptView.lineStarts[index]).y)
                                text: index + 1
                                horizontalAlignment: Text.AlignRight
                                color: Theme.textOnSurfaceVariant
                                opacity: 0.6
                                font: scriptText.font
                            }
                        }
                        TextEdit {
                            id: scriptText
                            x: scriptView.gutter
                            width: scriptView.width - scriptView.gutter - 8
                            text: envManager.variables && envManager.scriptForShell(page.previewShell)
                            readOnly: true
                            selectByMouse: true
                            color: Theme.textOnSurface
                            selectionColor: Theme.primary
                            selectedTextColor: Theme.textOnPrimary
                            font.family: Theme.monoFamily
                            font.pixelSize: Theme.fontSizeSmall
                            wrapMode: TextEdit.WrapAtWordBoundaryOrAnywhere
                        }
                    }
                }
            }
        }
    }
}
