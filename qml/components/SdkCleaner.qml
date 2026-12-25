import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Kryu

// SDK cleaner: system images no emulator uses, and Build-Tools, NDK and CMake
// versions older than the newest stable one, with the space each takes.
Dialog {
    id: dlg

    property var items: [] // {path, kind, newer}
    property var picked: ({}) // path -> true
    readonly property var sizes: sdkManager.diskSizes
    readonly property var pickedPaths: items.map(i => i.path).filter(p => picked[p] === true)
    readonly property real pickedBytes: pickedPaths.reduce((n, p) => n + (sizes[p] || 0), 0)
    readonly property real allBytes: items.reduce((n, i) => n + (sizes[i.path] || 0), 0)

    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(640, (Overlay.overlay ? Overlay.overlay.width : 680) - 40)
    height: Math.min(560, (Overlay.overlay ? Overlay.overlay.height : 600) - 40)
    title: qsTr("Clean up the SDK")

    function scan() {
        avdManager.refresh(false) // reads the AVD folder now, so every emulator's image counts
        items = sdkManager.cleanupCandidates(avdManager.avds.map(a => a.sysdir || ""))
        // Nothing is ticked up front: each removal is the user's pick.
        picked = ({})
    }
    onOpened: {
        sdkManager.loadSizes()
        scan()
    }
    Connections {
        target: sdkManager
        function onPackagesChanged() { if (dlg.opened) dlg.scan() }
    }

    function bytes(n) {
        if (!(n > 0)) return ""
        const units = ["B", "KB", "MB", "GB"]
        let i = 0
        while (n >= 1024 && i < units.length - 1) { n /= 1024; i++ }
        return (i >= 2 ? n.toFixed(n < 10 ? 1 : 0) : Math.round(n)) + " " + units[i]
    }
    function toggle(path) {
        const p = Object.assign({}, picked)
        if (p[path]) delete p[path]; else p[path] = true
        picked = p
    }

    contentItem: ColumnLayout {
        spacing: 10
        Text {
            text: qsTr("System images no emulator uses, and Build-Tools, NDK and CMake versions older than the newest one installed. Projects that pin an older version download it again when they build. Emulators in another AVD folder are not seen here: their images show up as unused.")
            color: Theme.textOnSurfaceVariant
            font.pixelSize: Theme.fontSizeSmall
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }
        RowLayout {
            visible: dlg.items.length > 0
            spacing: 8
            MCheckbox {
                checked: dlg.items.length > 0 && dlg.pickedPaths.length === dlg.items.length
                partial: dlg.pickedPaths.length > 0 && !checked
                onToggled: {
                    const all = dlg.pickedPaths.length === dlg.items.length
                    const p = {}
                    if (!all) for (const i of dlg.items) p[i.path] = true
                    dlg.picked = p
                }
            }
            Text {
                text: qsTr("Select all (%1)").arg(dlg.bytes(dlg.allBytes) || "…")
                color: Theme.textOnSurface
                font.pixelSize: Theme.fontSizeBody
            }
        }
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: Theme.radiusSmall
            color: Theme.surfaceContainer
            border.color: Theme.outlineVariant
            ListView {
                anchors.fill: parent
                anchors.margins: 4
                clip: true
                model: dlg.items
                ScrollBar.vertical: ScrollBar {}
                delegate: MListItem {
                    required property var modelData
                    width: ListView.view.width
                    title: modelData.path
                    subtitle: modelData.kind === "image" ? qsTr("No emulator uses it")
                                                         : qsTr("Newer version installed: %1").arg(modelData.newer)
                    showDivider: false
                    onClicked: dlg.toggle(modelData.path)
                    RowLayout {
                        spacing: 10
                        Text {
                            text: dlg.bytes(dlg.sizes[modelData.path]) || "…"
                            color: Theme.textOnSurfaceVariant
                            font.pixelSize: Theme.fontSizeSmall
                        }
                        MCheckbox {
                            checked: dlg.picked[modelData.path] === true
                            onToggled: dlg.toggle(modelData.path)
                        }
                    }
                }
                Text {
                    anchors.centerIn: parent
                    width: parent.width - 40
                    visible: dlg.items.length === 0
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    text: qsTr("Nothing to clean up: every system image is used by an emulator, and only the newest Build-Tools, NDK and CMake are installed.")
                    color: Theme.textOnSurfaceVariant
                    font.pixelSize: Theme.fontSizeBody
                }
            }
        }
    }

    footer: Item {
        implicitHeight: buttons.implicitHeight + 32
        RowLayout {
            id: buttons
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            anchors.rightMargin: 16
            spacing: 8
            MButton {
                text: qsTr("Close")
                variant: "text"
                onClicked: dlg.close()
            }
            MButton {
                text: dlg.pickedPaths.length === 0 ? qsTr("Remove")
                    : dlg.pickedBytes > 0 ? qsTr("Remove %n package(s), %1", "", dlg.pickedPaths.length).arg(dlg.bytes(dlg.pickedBytes))
                    : qsTr("Remove %n package(s)", "", dlg.pickedPaths.length)
                glyph: Theme.iconCodes.delete
                variant: "filled"
                danger: true
                enabled: dlg.pickedPaths.length > 0
                onClicked: {
                    sdkManager.uninstallMany(dlg.pickedPaths)
                    dlg.close()
                }
            }
        }
    }
}
