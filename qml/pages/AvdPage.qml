import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import Kryu

Item {
    id: page

    readonly property var frameOptions: [{ label: qsTr("No frame"), path: "", source: "" }]
                                        .concat(avdManager.skins)

    function frameIndex(path) {
        for (let i = 0; i < frameOptions.length; i++)
            if (frameOptions[i].path === path) return i
        return 0
    }

    property string editingAvd: ""
    property var editConfig: ({})

    function refresh() {
        sdkManager.refresh()
        avdManager.refresh()
    }

    readonly property var gpuModes: ["auto", "host", "swiftshader_indirect", "angle_indirect", "off"]

    function openEditor(name) {
        editingAvd = name
        editConfig = avdManager.avdConfig(name)
        editDialog.open()
    }

    Component.onCompleted: refresh()

    RowLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 16

        // ---------- Left: AVD list ----------
        Rectangle {
            Layout.fillWidth: true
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
                        color: Theme.textOnSurface
                        font.pixelSize: Theme.fontSizeTitle
                        font.weight: Font.DemiBold
                        Layout.fillWidth: true
                    }
                    MChip {
                        visible: avdManager.pendingCreate !== ""
                        text: qsTr("Downloading image for %1…").arg(avdManager.pendingCreate)
                        glyph: Theme.iconCodes.download
                    }
                    MButton {
                        text: qsTr("Refresh")
                        variant: "text"
                        enabled: !avdManager.busy && !sdkManager.busy
                        onClicked: page.refresh()
                    }
                    MButton {
                        text: qsTr("Create Virtual Device")
                        glyph: Theme.iconCodes.add
                        enabled: sdkManager.cmdlineToolsInstalled
                        onClicked: wizard.openFresh()
                    }
                }

                Text {
                    visible: avdManager.avds.length === 0
                    text: qsTr("No virtual device yet.\nClick “Create Virtual Device” to add one.")
                    color: Theme.textOnSurfaceVariant
                    horizontalAlignment: Text.AlignHCenter
                    Layout.fillWidth: true
                    topPadding: 24
                }

                GridView {
                    id: avdGrid
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    model: avdManager.avds
                    readonly property int cols: Math.max(1, Math.floor(width / 340))
                    cellWidth: Math.floor(width / cols)
                    cellHeight: 150

                    delegate: Item {
                        id: card
                        required property var modelData
                        required property int index
                        // The adb device for this AVD while it runs, else null.
                        readonly property var running: adbManager.devices.find(d => d.avdName === modelData.name) || null
                        width: avdGrid.cellWidth
                        height: avdGrid.cellHeight
                    Rectangle {
                        anchors.fill: parent
                        anchors.margins: 4
                        radius: Theme.radiusMedium
                        color: cardArea.containsMouse ? Theme.surfaceContainer : Theme.surface
                        border.color: cardArea.containsMouse ? Theme.outline : Theme.outlineVariant
                        border.width: 1
                        Behavior on color { ColorAnimation { duration: 120 } }

                        // Under the buttons: clicking anywhere else opens the details.
                        MouseArea {
                            id: cardArea
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: infoDialog.show(card.modelData)
                        }

                        ColumnLayout {
                            id: avdCol
                            anchors.fill: parent
                            anchors.margins: 12
                            spacing: 6

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 10
                                Rectangle {
                                    Layout.preferredWidth: 32
                                    Layout.preferredHeight: 32
                                    radius: 16
                                    color: Theme.secondaryContainer
                                    Text {
                                        anchors.centerIn: parent
                                        text: Theme.deviceGlyph(modelData.type)
                                        color: Theme.textOnSecondaryContainer
                                        font.family: Theme.iconFontFamily
                                        font.pixelSize: 18
                                    }
                                }
                                Text {
                                    text: modelData.displayName || modelData.name
                                    color: Theme.textOnSurface
                                    font.pixelSize: Theme.fontSizeBody
                                    font.weight: Font.Medium
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }
                                // Running: adb lists an emulator with this AVD name.
                                Rectangle {
                                    visible: card.running !== null
                                    Layout.preferredHeight: 22
                                    Layout.preferredWidth: runLabel.implicitWidth + 20
                                    radius: 11
                                    color: Theme.primaryContainer
                                    Row {
                                        anchors.centerIn: parent
                                        spacing: 5
                                        Rectangle {
                                            width: 7; height: 7; radius: 3.5
                                            anchors.verticalCenter: parent.verticalCenter
                                            color: Theme.textOnPrimaryContainer
                                        }
                                        Text {
                                            id: runLabel
                                            text: qsTr("Running")
                                            color: Theme.textOnPrimaryContainer
                                            font.pixelSize: Theme.fontSizeSmall
                                        }
                                    }
                                }
                            }
                            Text {
                                text: [modelData.target, modelData.abi, modelData.ramSize ? modelData.ramSize + (/^\d+$/.test(modelData.ramSize) ? " MB" : "") + " RAM" : ""].filter(s => s && s !== "").join("  ·  ")
                                color: Theme.textOnSurfaceVariant
                                font.pixelSize: Theme.fontSizeSmall
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }
                            RowLayout {
                                spacing: 8
                                MButton {
                                    text: qsTr("Edit")
                                    glyph: Theme.iconCodes.edit
                                    variant: "outlined"
                                    onClicked: page.openEditor(modelData.name)
                                }
                                MButton {
                                    text: card.running ? qsTr("Stop") : qsTr("Start")
                                    glyph: card.running ? Theme.iconCodes.stop : Theme.iconCodes.play
                                    variant: card.running ? "tonal" : "filled"
                                    onClicked: card.running ? adbManager.stopEmulator(card.running.serial)
                                                            : avdManager.launchAvd(modelData.name)
                                }
                                MButton {
                                    text: qsTr("Delete")
                                    glyph: Theme.iconCodes.delete
                                    variant: "outlined"
                                    enabled: card.running === null
                                    ToolTip.visible: hovered && !enabled
                                    ToolTip.text: qsTr("Stop the emulator before deleting it")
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
        }
    }

    AvdWizard {
        id: wizard
        onImportFrameRequested: skinZipDialog.open()
    }

    Dialog {
        id: editDialog
        modal: true
        anchors.centerIn: Overlay.overlay
        title: qsTr("Edit AVD") + (page.editingAvd !== "" ? " — " + page.editingAvd : "")
        width: 520
        standardButtons: Dialog.Save | Dialog.Cancel
        onAccepted: {
            avdManager.updateAvdConfig(page.editingAvd, {
                displayName: nameField.text.trim(),
                cores: coresField.text.trim(),
                ramSize: ramField.text.trim(),
                heapSize: heapField.text.trim(),
                dataPartition: dataField.text.trim(),
                gpuMode: gpuBox.currentText,
                keyboard: kbSwitch.checked ? "yes" : "no",
                coldBoot: coldSwitch.checked ? "yes" : "no",
                skin: page.frameOptions[editFrameBox.currentIndex].path
            })
        }

        contentItem: ColumnLayout {
            spacing: 12

            Text {
                visible: text !== ""
                text: [page.editConfig.device, page.editConfig.abi, page.editConfig.image]
                      .filter(s => s && s !== "").join("  ·  ")
                color: Theme.textOnSurfaceVariant
                font.pixelSize: Theme.fontSizeSmall
                elide: Text.ElideMiddle
                Layout.fillWidth: true
            }

            MTextField {
                id: nameField
                label: qsTr("Display name")
                // Prefill with the current name (display name, else AVD id).
                text: page.editConfig.displayName || page.editingAvd
                Layout.fillWidth: true
            }
            GridLayout {
                columns: 2
                columnSpacing: 12
                rowSpacing: 12
                Layout.fillWidth: true
                MTextField {
                    id: coresField
                    label: qsTr("CPU cores")
                    placeholderText: qsTr("e.g. 4")
                    text: page.editConfig.cores || ""
                    Layout.fillWidth: true
                }
                MTextField {
                    id: ramField
                    label: qsTr("RAM (MB)")
                    placeholderText: qsTr("e.g. 2048")
                    text: page.editConfig.ramSize || ""
                    Layout.fillWidth: true
                }
                MTextField {
                    id: heapField
                    label: qsTr("VM heap (MB)")
                    placeholderText: qsTr("e.g. 256")
                    text: page.editConfig.heapSize || ""
                    Layout.fillWidth: true
                }
                MTextField {
                    id: dataField
                    label: qsTr("Internal storage")
                    placeholderText: qsTr("e.g. 6G or 800M")
                    text: page.editConfig.dataPartition || ""
                    Layout.fillWidth: true
                }
            }

            ColumnLayout {
                spacing: 6
                Layout.fillWidth: true
                Text { text: qsTr("Graphics acceleration"); color: Theme.textOnSurfaceVariant; font.pixelSize: Theme.fontSizeSmall }
                ComboBox {
                    id: gpuBox
                    Layout.fillWidth: true
                    model: page.gpuModes
                    currentIndex: Math.max(0, page.gpuModes.indexOf(page.editConfig.gpuMode))
                }
            }
            ColumnLayout {
                spacing: 6
                Layout.fillWidth: true
                Text { text: qsTr("Device frame"); color: Theme.textOnSurfaceVariant; font.pixelSize: Theme.fontSizeSmall }
                ComboBox {
                    id: editFrameBox
                    Layout.fillWidth: true
                    model: page.frameOptions
                    textRole: "label"
                    currentIndex: page.frameIndex(page.editConfig.skin || "")
                    delegate: ItemDelegate {
                        required property var modelData
                        width: editFrameBox.width
                        text: modelData.source !== "" ? modelData.label + "  ·  " + modelData.source : modelData.label
                    }
                }
            }
            Switch {
                id: kbSwitch
                text: qsTr("Enable hardware keyboard")
                checked: page.editConfig.keyboard !== "no"
            }
            Switch {
                id: coldSwitch
                text: qsTr("Always cold boot (skip Quick Boot snapshot)")
                checked: page.editConfig.coldBoot === "yes"
            }
        }
    }

    // ---------------- AVD details ----------------
    Dialog {
        id: infoDialog
        property var avd: ({})
        property var cfg: ({})
        readonly property var running: avd.name ? adbManager.devices.find(d => d.avdName === avd.name) || null : null
        function show(a) { avd = a; cfg = avdManager.avdConfig(a.name); open() }
        function size(v, unit) {   // "2048" / "2G" / "6442450944" -> readable
            if (!v) return ""
            const m = /^(\d+)([KMG]?)$/.exec(v)
            if (!m) return v
            const mb = m[2] === "G" ? m[1] * 1024 : m[2] === "K" ? m[1] / 1024 : m[2] === "M" ? +m[1]
                     : unit === "MB" ? +m[1] : m[1] / 1048576
            return mb >= 1024 ? +(mb / 1024).toFixed(1) + " GB" : Math.round(mb) + " MB"
        }
        readonly property var sections: [
            [qsTr("Hardware"), [
                [qsTr("Device profile"), avd.device || qsTr("Custom")],
                [qsTr("Screen"), avd.lcdWidth ? avd.lcdWidth + " × " + avd.lcdHeight + (avd.density ? "  ·  " + avd.density + " dpi" : "") : ""],
                [qsTr("Orientation"), cfg.orientation === "landscape" ? qsTr("Landscape") : qsTr("Portrait")],
                [qsTr("Frame"), cfg.skin ? cfg.skin.split("/").pop() : qsTr("None")],
                [qsTr("Keyboard input"), cfg.keyboard === "no" ? qsTr("Off — the emulator's side buttons won't respond") : qsTr("On")],
                [qsTr("Cameras"), qsTr("Front: %1  ·  Back: %2").arg(cfg.cameraFront || "none").arg(cfg.cameraBack || "none")]]],
            [qsTr("System"), [
                [qsTr("Target"), avd.target],
                [qsTr("ABI"), avd.abi],
                [qsTr("Image"), avd.tag],
                [qsTr("Boot"), cfg.coldBoot === "yes" ? qsTr("Cold boot") : qsTr("Quick boot (snapshot)")]]],
            [qsTr("Performance"), [
                [qsTr("CPU cores"), cfg.cores],
                [qsTr("RAM"), size(avd.ramSize, "MB")],
                [qsTr("VM heap"), size(cfg.heapSize, "MB")],
                [qsTr("Graphics"), cfg.gpuMode]]],
            [qsTr("Storage & network"), [
                [qsTr("Internal storage"), size(cfg.dataPartition)],
                [qsTr("SD card"), cfg.sdCard === "no" ? qsTr("None") : qsTr("Yes")],
                [qsTr("Network"), (cfg.netSpeed || "full") + "  ·  " + qsTr("latency %1").arg(cfg.netLatency || "none")]]]
        ]

        modal: true
        anchors.centerIn: Overlay.overlay
        width: 560
        height: Math.min(implicitHeight, page.height - 40)
        padding: 20
        header: null
        background: Rectangle { color: Theme.surfaceContainerHigh; radius: Theme.radiusLarge }

        contentItem: ColumnLayout {
            spacing: 14
            RowLayout {
                spacing: 14
                Rectangle {
                    Layout.preferredWidth: 52; Layout.preferredHeight: 52; radius: 16
                    color: Theme.secondaryContainer
                    Text {
                        anchors.centerIn: parent
                        text: Theme.deviceGlyph(infoDialog.avd.type)
                        color: Theme.textOnSecondaryContainer
                        font.family: Theme.iconFontFamily; font.pixelSize: 28
                    }
                }
                ColumnLayout {
                    spacing: 2
                    Layout.fillWidth: true
                    Text {
                        text: infoDialog.avd.displayName || infoDialog.avd.name || ""
                        color: Theme.textOnSurface; font.pixelSize: 20; font.weight: Font.Medium
                        elide: Text.ElideRight; Layout.fillWidth: true
                    }
                    Text {
                        text: infoDialog.running
                              ? qsTr("Running as %1").arg(infoDialog.running.serial)
                                + (infoDialog.running.battery !== undefined ? "  ·  " + qsTr("battery %1%").arg(infoDialog.running.battery) : "")
                              : qsTr("Stopped")
                        color: infoDialog.running ? Theme.primary : Theme.textOnSurfaceVariant
                        font.pixelSize: Theme.fontSizeSmall
                    }
                }
                MButton {
                    glyph: Theme.iconCodes.close
                    variant: "text"
                    onClicked: infoDialog.close()
                }
            }

            ScrollView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredHeight: specCol.implicitHeight
                contentWidth: availableWidth
                clip: true
                ColumnLayout {
                    id: specCol
                    width: parent.width
                    spacing: 12
                    Repeater {
                        model: infoDialog.sections
                        delegate: Rectangle {
                            required property var modelData
                            Layout.fillWidth: true
                            implicitHeight: secCol.implicitHeight + 24
                            radius: Theme.radiusMedium
                            color: Theme.surface
                            ColumnLayout {
                                id: secCol
                                anchors { left: parent.left; right: parent.right; top: parent.top; margins: 12 }
                                spacing: 6
                                Text {
                                    text: modelData[0]
                                    color: Theme.primary
                                    font.pixelSize: Theme.fontSizeSmall; font.weight: Font.Medium
                                }
                                Repeater {
                                    model: modelData[1].filter(r => r[1])
                                    delegate: RowLayout {
                                        required property var modelData
                                        Layout.fillWidth: true
                                        spacing: 12
                                        Text {
                                            text: modelData[0]
                                            color: Theme.textOnSurfaceVariant
                                            font.pixelSize: Theme.fontSizeBody
                                            Layout.preferredWidth: 150
                                        }
                                        Text {
                                            text: modelData[1]
                                            color: Theme.textOnSurface
                                            font.pixelSize: Theme.fontSizeBody
                                            wrapMode: Text.Wrap
                                            Layout.fillWidth: true
                                        }
                                    }
                                }
                            }
                        }
                    }
                    Text {
                        text: infoDialog.avd.path || ""
                        color: Theme.textOnSurfaceVariant
                        font.pixelSize: Theme.fontSizeSmall
                        elide: Text.ElideMiddle
                        Layout.fillWidth: true
                    }
                }
            }

            RowLayout {
                spacing: 8
                MButton {
                    text: qsTr("Open folder")
                    glyph: Theme.iconCodes.folder
                    variant: "outlined"
                    onClicked: Qt.openUrlExternally("file://" + infoDialog.avd.path)
                }
                Item { Layout.fillWidth: true }
                MButton {
                    text: qsTr("Edit")
                    glyph: Theme.iconCodes.edit
                    variant: "outlined"
                    onClicked: { infoDialog.close(); page.openEditor(infoDialog.avd.name) }
                }
                MButton {
                    text: infoDialog.running ? qsTr("Stop") : qsTr("Start")
                    glyph: infoDialog.running ? Theme.iconCodes.stop : Theme.iconCodes.play
                    variant: infoDialog.running ? "tonal" : "filled"
                    onClicked: infoDialog.running ? adbManager.stopEmulator(infoDialog.running.serial)
                                                  : avdManager.launchAvd(infoDialog.avd.name)
                }
            }
        }
    }

    Dialog {
        id: deleteDialog
        property string name: ""
        modal: true
        title: qsTr("Delete AVD")
        anchors.centerIn: Overlay.overlay
        width: 460
        standardButtons: Dialog.Yes | Dialog.No
        onAccepted: avdManager.deleteAvd(name)

        contentItem: Text {
            text: qsTr("Delete emulator '%1'? This cannot be undone.").arg(deleteDialog.name)
            color: Theme.textOnSurface
            font.pixelSize: Theme.fontSizeBody
            wrapMode: Text.WordWrap
            width: 380
        }
    }

    MFileDialog {
        id: skinZipDialog
        title: qsTr("Import device frame (.zip)")
        nameFilters: [qsTr("Zip archives (*.zip)")]
        onAccepted: avdManager.importSkin(selectedFile)
    }
    MFolderDialog {
        id: skinFolderDialog
        title: qsTr("Import device frame folder")
        onAccepted: avdManager.importSkin(selectedFolder)
    }
}
