import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import Kryu

Item {
    id: page

    readonly property var sys: systemInfo.info

    function refreshAll() {
        sdkManager.refresh()
        avdManager.refresh()
        toolDetector.refresh()
        systemInfo.refresh()
    }

    function bytes(n) {
        if (!n || n <= 0) return "—"
        const units = ["B", "KB", "MB", "GB", "TB"]
        let i = 0
        while (n >= 1024 && i < units.length - 1) { n /= 1024; i++ }
        return (i >= 3 ? n.toFixed(1) : Math.round(n)) + " " + units[i]
    }

    function toolCount(filter) {
        const list = toolDetector.tools.filter(filter)
        return { found: list.filter(t => t.installed).length, total: list.length }
    }

    Component.onCompleted: refreshAll()


    // Icon in a tinted circle.
    component Badge: Rectangle {
        id: badge
        property string glyph
        property color tint: Theme.primary
        property int size: 44
        implicitWidth: size
        implicitHeight: size
        radius: size / 2
        color: Theme.mix(Theme.surfaceContainer, tint, Theme.darkMode ? 0.28 : 0.16)
        Text {
            anchors.centerIn: parent
            text: badge.glyph
            color: badge.tint
            font.family: Theme.iconFontFamily
            font.pixelSize: badge.size * 0.5
        }
    }

    // One machine spec: icon, label, value.
    component Spec: RowLayout {
        id: spec
        property string glyph
        property string label
        property string value
        property string detail: ""
        spacing: 12
        Layout.fillWidth: true
        Layout.preferredWidth: 1 // equal columns: share space by stretch only
        Text {
            text: spec.glyph
            color: Theme.textOnPrimaryContainer
            opacity: 0.8
            font.family: Theme.iconFontFamily
            font.pixelSize: 22
            Layout.alignment: Qt.AlignTop
            Layout.topMargin: 2
        }
        ColumnLayout {
            spacing: 1
            Layout.fillWidth: true
            Text {
                text: spec.label
                color: Theme.textOnPrimaryContainer
                opacity: 0.75
                font.pixelSize: Theme.fontSizeSmall
            }
            Text {
                text: spec.value !== "" ? spec.value : "—"
                color: Theme.textOnPrimaryContainer
                font.pixelSize: Theme.fontSizeBody
                font.weight: Font.DemiBold
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
            Text {
                visible: text !== ""
                text: spec.detail
                color: Theme.textOnPrimaryContainer
                opacity: 0.75
                font.pixelSize: Theme.fontSizeSmall
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
        }
    }

    // Status tile for SDK / emulators / Java / toolchain.
    component Tile: MCard {
        id: tile
        property string glyph
        property color tint: Theme.primary
        property string title
        property string value
        property string detail
        property bool ok: true
        default property alias actions: actionRow.data
        Layout.fillWidth: true
        Layout.preferredWidth: 1 // equal widths
        padding: 16

        // Compact 2x2 tile: badge + title/value, actions on the right,
        // one detail line underneath.
        RowLayout {
            spacing: 12
            Layout.fillWidth: true
            Badge { glyph: tile.glyph; tint: tile.tint; size: 40 }
            ColumnLayout {
                spacing: 0
                Layout.fillWidth: true
                Text {
                    text: tile.title
                    color: Theme.textOnSurfaceVariant
                    font.pixelSize: Theme.fontSizeSmall
                    Layout.fillWidth: true
                }
                Text {
                    text: tile.value
                    color: tile.ok ? Theme.textOnSurface : Theme.warning
                    font.pixelSize: 18
                    font.weight: Font.DemiBold
                    wrapMode: Text.Wrap
                    Layout.fillWidth: true
                }
            }
            RowLayout {
                id: actionRow
                spacing: 4
            }
        }
        Text {
            text: tile.detail
            color: Theme.textOnSurfaceVariant
            font.pixelSize: Theme.fontSizeSmall
            wrapMode: Text.Wrap
            Layout.fillWidth: true
            Layout.leftMargin: 52 // align under the title
        }
    }

    AccelHelp { id: accelHelp }

    Flickable {
        anchors.fill: parent
        contentHeight: col.implicitHeight + 40
        clip: true
        ScrollBar.vertical: ScrollBar {}

        ColumnLayout {
            id: col
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: 20
            spacing: 14

            // ---------- Header ----------
            RowLayout {
                Layout.fillWidth: true
                ColumnLayout {
                    spacing: 2
                    Layout.fillWidth: true
                    Text {
                        Layout.fillWidth: true
                        text: qsTr("Dashboard")
                        color: Theme.textOnSurface
                        font.pixelSize: 24
                        font.weight: Font.DemiBold
                    }
                    Text {
                        text: qsTr("Your Android development environment at a glance")
                        color: Theme.textOnSurfaceVariant
                        font.pixelSize: Theme.fontSizeBody
                    }
                }
                MButton {
                    text: qsTr("Starter Pack")
                    glyph: Theme.iconCodes.school
                    variant: "outlined"
                    onClicked: AppState.openStarterPack()
                }
                MButton {
                    text: qsTr("Refresh All")
                    glyph: Theme.iconCodes.refresh
                    variant: "outlined"
                    busy: sdkManager.busy || toolDetector.scanning
                    onClicked: page.refreshAll()
                }
            }

            // ---------- Development machine ----------
            MCard {
                Layout.fillWidth: true
                cardColor: Theme.primaryContainer
                padding: 20

                RowLayout {
                    spacing: 16
                    Layout.fillWidth: true
                    Layout.bottomMargin: 8
                    Rectangle {
                        Layout.preferredWidth: 52
                        Layout.preferredHeight: 52
                        radius: 16
                        color: Theme.primary
                        Text {
                            anchors.centerIn: parent
                            text: Theme.iconCodes.computer
                            color: Theme.textOnPrimary
                            font.family: Theme.iconFontFamily
                            font.pixelSize: 30
                        }
                    }
                    ColumnLayout {
                        spacing: 2
                        Layout.fillWidth: true
                        Text {
                            text: qsTr("Development machine")
                            color: Theme.textOnPrimaryContainer
                            opacity: 0.75
                            font.pixelSize: Theme.fontSizeSmall
                        }
                        Text {
                            text: page.sys.os || ""
                            color: Theme.textOnPrimaryContainer
                            font.pixelSize: 22
                            font.weight: Font.DemiBold
                            wrapMode: Text.Wrap
                            Layout.fillWidth: true
                        }
                        Text {
                            text: [page.sys.hostname, page.sys.arch, page.sys.kernel].filter(x => x).join("  ·  ")
                            color: Theme.textOnPrimaryContainer
                            opacity: 0.8
                            font.pixelSize: Theme.fontSizeSmall
                            wrapMode: Text.Wrap
                            Layout.fillWidth: true
                        }
                    }
                    MButton {
                        text: qsTr("Setup help")
                        glyph: Theme.iconCodes.help
                        variant: "outlined"
                        onClicked: accelHelp.open()
                    }
                    MChip {
                        readonly property bool ok: page.sys.accel ? page.sys.accel.ok : false
                        text: page.sys.accel ? page.sys.accel.label : ""
                        tone: ok ? "success" : "warning"
                        ToolTip.visible: accelHover.hovered && page.sys.accel && page.sys.accel.hint !== ""
                        ToolTip.text: page.sys.accel ? page.sys.accel.hint : ""
                        HoverHandler { id: accelHover }
                    }
                }

                GridLayout {
                    Layout.fillWidth: true
                    columns: width > 900 ? 4 : 2
                    columnSpacing: 20
                    rowSpacing: 12

                    Spec {
                        glyph: Theme.iconCodes.developerBoard
                        label: qsTr("Processor")
                        value: page.sys.cpu || ""
                        detail: page.sys.threads ? qsTr("%1 threads").arg(page.sys.threads) : ""
                    }
                    Spec {
                        glyph: Theme.iconCodes.memory
                        label: qsTr("Memory")
                        value: page.bytes(page.sys.ramTotal)
                        detail: page.sys.ramAvailable > 0 ? qsTr("%1 available").arg(page.bytes(page.sys.ramAvailable)) : ""
                    }
                    Spec {
                        glyph: Theme.iconCodes.gpu
                        label: qsTr("Graphics")
                        // The GPU Kryu renders on (dGPU when launched on it);
                        // with several GPUs, all of them underneath.
                        readonly property var all: page.sys.gpus || []
                        value: page.sys.renderGpu || all.join(", ")
                        detail: page.sys.renderGpu && all.length > 1 ? qsTr("GPUs: %1").arg(all.join(", ")) : ""
                    }
                    Spec {
                        glyph: Theme.iconCodes.storage
                        label: qsTr("SDK storage")
                        value: qsTr("%1 free").arg(page.bytes(page.sys.diskFree))
                        detail: qsTr("of %1 on %2").arg(page.bytes(page.sys.diskTotal)).arg(page.sys.diskName || "")
                    }
                    Spec {
                        glyph: Theme.iconCodes.desktop
                        label: qsTr("Desktop")
                        value: page.sys.desktop || ""
                    }
                    Spec {
                        glyph: Theme.iconCodes.aspectRatio
                        label: qsTr("Display")
                        value: page.sys.display || ""
                    }
                    Spec {
                        glyph: Theme.iconCodes.speed
                        label: qsTr("Emulator acceleration")
                        value: page.sys.accel ? page.sys.accel.label : ""
                        detail: page.sys.accel ? page.sys.accel.hint : ""
                    }
                    Spec {
                        glyph: Theme.iconCodes.layers
                        label: qsTr("Runtime")
                        value: "Qt " + (page.sys.qt || "")
                        detail: "Kryu v" + Qt.application.version
                    }
                }

                // Disk usage of the volume holding the SDK, labelled.
                ColumnLayout {
                    visible: page.sys.diskTotal > 0
                    readonly property real used: page.sys.diskTotal - page.sys.diskFree
                    readonly property real ratio: Math.min(1, used / Math.max(1, page.sys.diskTotal))
                    spacing: 6
                    Layout.fillWidth: true
                    Layout.topMargin: 6
                    RowLayout {
                        Layout.fillWidth: true
                        Text {
                            text: qsTr("Disk usage · %1").arg(page.sys.diskName || "")
                            color: Theme.textOnPrimaryContainer
                            opacity: 0.75
                            font.pixelSize: Theme.fontSizeSmall
                            Layout.fillWidth: true
                        }
                        Text {
                            text: qsTr("%1 used of %2 (%3%)").arg(page.bytes(parent.parent.used))
                                  .arg(page.bytes(page.sys.diskTotal)).arg(Math.round(parent.parent.ratio * 100))
                            color: Theme.textOnPrimaryContainer
                            font.pixelSize: Theme.fontSizeSmall
                            font.weight: Font.Medium
                        }
                    }
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 6
                        radius: 3
                        color: Theme.mix(Theme.primaryContainer, Theme.textOnPrimaryContainer, 0.15)
                        Rectangle {
                            width: parent.width * parent.parent.ratio
                            height: parent.height
                            radius: 3
                            // Warn when the SDK volume has < 20 GB left.
                            color: page.sys.diskFree < 20 * 1024 * 1024 * 1024 ? Theme.warning : Theme.primary
                        }
                    }
                }
            }

            // ---------- Status tiles ----------
            GridLayout {
                Layout.fillWidth: true
                columns: 2
                columnSpacing: 14
                rowSpacing: 14

                Tile {
                    glyph: Theme.iconCodes.inventory
                    tint: sdkManager.cmdlineToolsInstalled ? Theme.primary : Theme.warning
                    title: qsTr("Android SDK")
                    ok: sdkManager.cmdlineToolsInstalled
                    value: !sdkManager.cmdlineToolsInstalled ? qsTr("Tools missing")
                         : qsTr("%1 installed").arg(sdkManager.installed.length)
                    detail: sdkManager.updates.length > 0
                            ? qsTr("%1 update(s) available · %2").arg(sdkManager.updates.length).arg(sdkManager.sdkPath)
                            : sdkManager.sdkPath
                    MButton {
                        visible: sdkManager.cmdlineToolsInstalled
                        text: qsTr("Packages")
                        variant: "tonal"
                        onClicked: AppState.currentPage = 1
                    }
                    MButton {
                        visible: !sdkManager.cmdlineToolsInstalled
                        text: qsTr("Install Tools")
                        variant: "filled"
                        enabled: !sdkManager.busy && sdkManager.downloadProgress < 0
                        onClicked: sdkManager.installCmdlineTools()
                    }
                    MButton {
                        text: qsTr("Location")
                        variant: "text"
                        horizontalPadding: 10
                        onClicked: sdkPickDialog.open()
                    }
                }

                Tile {
                    glyph: Theme.iconCodes.android
                    tint: Theme.success
                    title: qsTr("Emulators")
                    value: qsTr("%n AVD(s)", "", avdManager.avds.length)
                    detail: avdManager.avds.length === 0
                            ? qsTr("No emulator yet — create one with a device frame.")
                            : avdManager.avds.map(a => a.displayName || a.name).join(", ")
                    MButton {
                        text: avdManager.avds.length === 0 ? qsTr("Create") : qsTr("Manage")
                        variant: "tonal"
                        onClicked: AppState.currentPage = 2
                    }
                }

                Tile {
                    glyph: Theme.iconCodes.coffee
                    tint: Theme.warning
                    title: qsTr("Java (JAVA_HOME)")
                    ok: appSettings.javaHome !== ""
                    value: appSettings.javaHome !== "" ? appSettings.javaHome.split("/").filter(x => x).pop()
                                                       : qsTr("Not configured")
                    detail: appSettings.javaHome !== "" ? appSettings.javaHome
                                                        : qsTr("Gradle needs JDK 17 or newer.")
                    MButton {
                        text: qsTr("Detect")
                        variant: "outlined"
                        onClicked: {
                            const home = envManager.detectJavaHome()
                            if (home !== "") appSettings.javaHome = home
                        }
                    }
                    MButton {
                        text: qsTr("Choose")
                        variant: "text"
                        onClicked: AppState.currentPage = 7
                    }
                }

                Tile {
                    readonly property var sdk: page.toolCount(t => t.primary)
                    readonly property var extra: page.toolCount(t => !t.primary)
                    glyph: Theme.iconCodes.build
                    tint: Theme.primary
                    title: qsTr("Toolchain")
                    ok: sdk.found === sdk.total
                    value: qsTr("%1 / %2 SDK tools").arg(sdk.found).arg(sdk.total)
                    detail: qsTr("%1 of %2 supporting tools found")
                            .arg(extra.found).arg(extra.total)
                    MButton {
                        text: qsTr("Details")
                        variant: "tonal"
                        onClicked: AppState.currentPage = 5
                    }
                }
            }

            // Download progress (command-line tools)
            MCard {
                visible: sdkManager.downloadProgress >= 0
                Layout.fillWidth: true
                Text {
                    text: qsTr("Downloading command-line tools… %1%").arg(sdkManager.downloadProgress)
                    color: Theme.textOnSurface
                    font.pixelSize: Theme.fontSizeBody
                }
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 6
                    radius: 3
                    color: Theme.surfaceVariant
                    Rectangle {
                        width: parent.width * Math.max(0, sdkManager.downloadProgress) / 100
                        height: parent.height
                        radius: 3
                        color: Theme.primary
                    }
                }
            }
        }
    }

    MFolderDialog {
        id: sdkPickDialog
        title: qsTr("Select Android SDK Path")
        currentFolder: appSettings.toUrl(appSettings.sdkPath)
        onAccepted: {
            const folder = appSettings.toLocalPath(selectedFolder)
            if (folder !== "") appSettings.sdkPath = folder
        }
    }
}
