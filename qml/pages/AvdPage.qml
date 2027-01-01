import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import Kryu

Item {
    id: page

    function refresh() {
        sdkManager.refresh()
        avdManager.refresh()
    }

    // Same form as "Create Virtual Device", like Android Studio's Edit.
    function openEditor(name) { page.wizard().openEdit(name) }

    // Opening the page re-reads only what is cheap: the SDK list is kept
    // fresh by sdkManager itself after every action, and the device
    // definitions hardly change (the Refresh button reads both again).
    Component.onCompleted: {
        if (sdkManager.installed.length === 0)
            sdkManager.refresh()
        avdManager.refresh(false)
    }

    // The arrow next to Start: other ways to start, like Android Studio's.
    // Headless runs it in the background (watch it on the Devices page).
    component StartMenuButton: MButton {
        id: startMore
        property string avd
        glyph: Theme.iconCodes.expandMore
        variant: "filled"
        implicitWidth: implicitHeight
        horizontalPadding: 0
        ToolTip.visible: hovered && !startMenu.visible
        ToolTip.text: qsTr("More ways to start")
        onClicked: startMenu.popup(startMore, 0, startMore.height)
        Menu {
            id: startMenu
            // As wide as its longest entry (Menu's default cuts it off).
            width: {
                let w = 0
                for (let i = 0; i < count; ++i)
                    w = Math.max(w, itemAt(i).implicitWidth)
                return w + leftPadding + rightPadding
            }
            MenuItem { text: qsTr("Start without a window (headless)"); onTriggered: avdManager.launchAvd(startMore.avd, true) }
            MenuItem { text: qsTr("Cold boot"); onTriggered: avdManager.launchAvd(startMore.avd, false, true) }
            MenuItem { text: qsTr("Cold boot without a window"); onTriggered: avdManager.launchAvd(startMore.avd, true, true) }
        }
    }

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
                        glyph: Theme.iconCodes.refresh
                        variant: "outlined"
                        busy: avdManager.busy || sdkManager.busy
                        onClicked: page.refresh()
                    }
                    MButton {
                        text: qsTr("Create Virtual Device")
                        glyph: Theme.iconCodes.add
                        enabled: sdkManager.cmdlineToolsInstalled
                        onClicked: page.wizard().openFresh()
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
                        // Launched and not booted yet: a ring turns around its icon.
                        readonly property bool starting: avdManager.starting.includes(modelData.name)
                        readonly property bool stopping: running !== null && adbManager.stopping.includes(running.serial)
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
                                    RingSpinner {
                                        anchors.centerIn: parent
                                        width: 42; height: 42
                                        running: card.starting || card.stopping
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
                                            text: card.stopping ? qsTr("Stopping…") : qsTr("Running")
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
                                    enabled: card.running === null && !card.starting
                                    ToolTip.visible: hovered && !enabled
                                    ToolTip.text: qsTr("Stop the emulator before editing it")
                                    onClicked: page.openEditor(modelData.name)
                                }
                                Row { // Start + its arrow, as one split button
                                    spacing: 2
                                    MButton {
                                        text: card.running ? qsTr("Stop") : qsTr("Start")
                                        glyph: card.running ? Theme.iconCodes.stop : Theme.iconCodes.play
                                        variant: card.running ? "tonal" : "filled"
                                        enabled: card.running !== null ? !card.stopping : !card.starting
                                        onClicked: card.running ? adbManager.stopEmulator(card.running.serial)
                                                                : avdManager.launchAvd(modelData.name)
                                    }
                                    StartMenuButton { visible: card.running === null; enabled: !card.starting; avd: modelData.name }
                                }
                                MButton {
                                    text: qsTr("Delete")
                                    glyph: Theme.iconCodes.delete
                                    variant: "outlined"
                                    danger: true
                                    enabled: card.running === null && !card.starting
                                    ToolTip.visible: hovered && !enabled
                                    ToolTip.text: qsTr("Stop the emulator before deleting it")
                                    onClicked: {
                                        const name = modelData.name
                                        AppState.confirm({
                                            title: qsTr("Delete emulator '%1'?").arg(name),
                                            text: qsTr("Its disk, snapshots and settings are deleted. This cannot be undone."),
                                            confirmText: qsTr("Delete"),
                                            danger: true,
                                            onAccepted: () => avdManager.deleteAvd(name)
                                        })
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

    // The create/edit form is big: built on first use.
    function wizard() { wizardLoader.active = true; return wizardLoader.item }
    Loader {
        id: wizardLoader
        active: false
        sourceComponent: Component {
            AvdWizard { onImportFrameRequested: skinZipDialog.open() }
        }
    }

    // ---------------- AVD details ----------------
    Dialog {
        id: infoDialog
        property var avd: ({})
        property var cfg: ({})
        readonly property var running: avd.name ? adbManager.devices.find(d => d.avdName === avd.name) || null : null
        readonly property bool starting: !!avd.name && avdManager.starting.includes(avd.name)
        readonly property bool stopping: running !== null && adbManager.stopping.includes(running.serial)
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
                [qsTr("Boot"), cfg.boot === "cold" ? qsTr("Cold boot")
                               : cfg.boot === "snapshot" ? qsTr("From snapshot %1").arg(cfg.snapshot)
                               : qsTr("Quick boot (snapshot)")]]],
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
                    RingSpinner {
                        anchors.centerIn: parent
                        width: 66; height: 66; stroke: 4
                        running: infoDialog.starting || infoDialog.stopping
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
                        color: infoDialog.running ? Theme.primaryText : Theme.textOnSurfaceVariant
                        font.pixelSize: Theme.fontSizeSmall
                    }
                }
                MButton {
                    glyph: Theme.iconCodes.close
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Close")
                    variant: "text"
                    onClicked: infoDialog.close()
                }
            }

            ScrollView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredHeight: specCol.implicitHeight
                contentWidth: availableWidth
                rightPadding: ScrollBar.vertical.visible ? ScrollBar.vertical.width : 0 // Material bars overlay the content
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
                                    color: Theme.primaryText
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
                    enabled: infoDialog.running === null && !infoDialog.starting
                    onClicked: { infoDialog.close(); page.openEditor(infoDialog.avd.name) }
                }
                Row {
                    spacing: 2
                    MButton {
                        text: infoDialog.running ? qsTr("Stop") : qsTr("Start")
                        glyph: infoDialog.running ? Theme.iconCodes.stop : Theme.iconCodes.play
                        variant: infoDialog.running ? "tonal" : "filled"
                        enabled: infoDialog.running !== null ? !infoDialog.stopping : !infoDialog.starting
                        onClicked: infoDialog.running ? adbManager.stopEmulator(infoDialog.running.serial)
                                                      : avdManager.launchAvd(infoDialog.avd.name)
                    }
                    StartMenuButton {
                        visible: infoDialog.running === null
                        enabled: !infoDialog.starting
                        avd: infoDialog.avd.name || ""
                    }
                }
            }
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
