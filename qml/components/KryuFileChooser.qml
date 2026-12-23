import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import QtCore
import Qt.labs.folderlistmodel
import Kryu

// Kryu's own file/folder chooser, drawn with the app's icons and colors.
Dialog {
    id: chooser

    property bool selectFolder: false
    property var nameFilters: []
    signal chosen(url url)

    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(900, Overlay.overlay ? Overlay.overlay.width - 48 : 900)
    height: Math.min(620, Overlay.overlay ? Overlay.overlay.height - 48 : 620)
    padding: 0
    header: Item { implicitHeight: 0 }
    background: Rectangle { color: Theme.surface; radius: Theme.radiusLarge }

    property int filterIndex: 0
    property bool showHidden: false
    property string selectedPath: ""

    // "Android packages (*.apk)" -> ["*.apk"]
    function patterns(filter) {
        const m = /\(([^)]*)\)/.exec(filter || "")
        return m ? m[1].trim().split(/\s+/) : ["*"]
    }
    function localPath(u) { return appSettings.toLocalPath(u) }

    function openAt(folder) {
        const start = folder && folder.toString() !== "" ? folder
                    : StandardPaths.standardLocations(StandardPaths.HomeLocation)[0]
        folders.folder = start
        selectedPath = selectFolder ? localPath(start) : ""
        filterIndex = 0
        open()
    }
    function navigate(u) {
        folders.folder = u
        if (selectFolder) selectedPath = localPath(u)
        else selectedPath = ""
    }
    function accept_() {
        const path = selectedPath.trim()
        if (path === "") return
        chosen(appSettings.toUrl(path))
        close()
    }

    readonly property string folderPath: localPath(folders.folder)
    // Breadcrumb segments: [{ label, url }]
    readonly property var crumbs: {
        const p = folderPath
        if (p === "") return []
        const win = /^[A-Za-z]:/.test(p)
        const parts = p.split("/").filter(x => x !== "")
        const out = win ? [] : [{ label: "/", path: "/" }]
        let acc = win ? "" : ""
        for (const part of parts) {
            acc = acc === "" && win ? part : acc + "/" + part
            out.push({ label: part, path: win && acc.length === 2 ? acc + "/" : acc })
        }
        return out
    }

    readonly property var places: {
        const loc = (t, label, glyph) => {
            const l = StandardPaths.standardLocations(t)
            return l.length ? { label: label, url: l[0], glyph: glyph } : null
        }
        const list = [
            loc(StandardPaths.HomeLocation, qsTr("Home"), Theme.iconCodes.home),
            loc(StandardPaths.DesktopLocation, qsTr("Desktop"), Theme.iconCodes.desktop),
            loc(StandardPaths.DocumentsLocation, qsTr("Documents"), Theme.iconCodes.file),
            loc(StandardPaths.DownloadLocation, qsTr("Downloads"), Theme.iconCodes.download),
            loc(StandardPaths.PicturesLocation, qsTr("Pictures"), Theme.iconCodes.image),
            { label: qsTr("Android SDK"), url: appSettings.toUrl(appSettings.sdkPath), glyph: Theme.iconCodes.android }
        ]
        if (Qt.platform.os !== "windows")
            list.push({ label: qsTr("File system"), url: "file:///", glyph: Theme.iconCodes.storage })
        return list.filter(x => x)
    }

    function sizeText(bytes) {
        if (bytes < 1024) return bytes + " B"
        const u = ["KB", "MB", "GB", "TB"]
        let v = bytes / 1024, i = 0
        while (v >= 1024 && i < u.length - 1) { v /= 1024; i++ }
        return v.toFixed(v < 10 ? 1 : 0) + " " + u[i]
    }
    function fileGlyph(name, isDir) {
        if (isDir) return Theme.iconCodes.folder
        const ext = name.split(".").pop().toLowerCase()
        if (ext === "apk" || ext === "aab") return Theme.iconCodes.android
        if (["png", "jpg", "jpeg", "webp", "gif", "svg"].indexOf(ext) >= 0) return Theme.iconCodes.image
        if (["zip", "tar", "gz", "xz", "7z"].indexOf(ext) >= 0) return Theme.iconCodes.archive
        if (["img", "iso", "qcow2"].indexOf(ext) >= 0) return Theme.iconCodes.storage
        return Theme.iconCodes.file
    }

    FolderListModel {
        id: folders
        showDirsFirst: true
        showDotAndDotDot: false
        showHidden: chooser.showHidden
        showFiles: !chooser.selectFolder
        nameFilters: chooser.selectFolder ? [] : chooser.patterns(chooser.nameFilters[chooser.filterIndex])
        caseSensitive: false
    }

    contentItem: ColumnLayout {
        spacing: 0

        // ---- Title + path bar ----
        ColumnLayout {
            Layout.fillWidth: true
            Layout.margins: 16
            spacing: 10
            Text {
                text: chooser.title
                color: Theme.textOnSurface
                font.pixelSize: Theme.fontSizeTitle
                font.weight: Font.DemiBold
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 6
                MButton {
                    glyph: Theme.iconCodes.arrowUpward
                    variant: "tonal"
                    horizontalPadding: 10
                    enabled: folders.parentFolder.toString() !== ""
                    onClicked: chooser.navigate(folders.parentFolder)
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Parent folder")
                }
                // Breadcrumb, scrolled to the end.
                ListView {
                    id: crumbView
                    Layout.fillWidth: true
                    Layout.preferredHeight: Theme.controlHeight
                    orientation: ListView.Horizontal
                    clip: true
                    spacing: 2
                    model: chooser.crumbs
                    onCountChanged: positionViewAtEnd()
                    delegate: RowLayout {
                        required property var modelData
                        required property int index
                        height: crumbView.height
                        spacing: 2
                        Text {
                            visible: index > 1 || (index === 1 && chooser.crumbs[0].label !== "/")
                            text: Theme.iconCodes.chevronRight
                            font.family: Theme.iconFontFamily
                            font.pixelSize: 16
                            color: Theme.textOnSurfaceVariant
                        }
                        MButton {
                            text: modelData.label
                            variant: index === chooser.crumbs.length - 1 ? "tonal" : "text"
                            horizontalPadding: 10
                            onClicked: chooser.navigate(appSettings.toUrl(modelData.path))
                        }
                    }
                }
                MButton {
                    glyph: Theme.iconCodes.visibility
                    variant: chooser.showHidden ? "tonal" : "text"
                    horizontalPadding: 10
                    onClicked: chooser.showHidden = !chooser.showHidden
                    ToolTip.visible: hovered
                    ToolTip.text: chooser.showHidden ? qsTr("Hide hidden files") : qsTr("Show hidden files")
                }
            }
        }

        Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.outlineVariant }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            // ---- Places ----
            ColumnLayout {
                Layout.preferredWidth: 170
                Layout.maximumWidth: 170
                Layout.fillWidth: false
                Layout.fillHeight: true
                Layout.margins: 10
                spacing: 2
                Repeater {
                    model: chooser.places
                    delegate: MListItem {
                        required property var modelData
                        Layout.fillWidth: true
                        minimumHeight: 38
                        showDivider: false
                        glyph: modelData.glyph
                        title: modelData.label
                        selected: chooser.folderPath === chooser.localPath(modelData.url)
                        onClicked: chooser.navigate(modelData.url)
                    }
                }
                Item { Layout.fillHeight: true }
            }
            Rectangle { Layout.fillHeight: true; Layout.preferredWidth: 1; color: Theme.outlineVariant }

            // ---- Files ----
            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.margins: 10
                spacing: 4
                RowLayout {
                    Layout.fillWidth: true
                    Layout.leftMargin: 44
                    Layout.rightMargin: 12
                    Text { text: qsTr("Name"); color: Theme.textOnSurfaceVariant; font.pixelSize: Theme.fontSizeSmall; Layout.fillWidth: true }
                    Text { text: qsTr("Size"); color: Theme.textOnSurfaceVariant; font.pixelSize: Theme.fontSizeSmall; Layout.preferredWidth: 80 }
                    Text { text: qsTr("Modified"); color: Theme.textOnSurfaceVariant; font.pixelSize: Theme.fontSizeSmall; Layout.preferredWidth: 130 }
                }
                ListView {
                    id: fileView
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    model: folders
                    ScrollBar.vertical: ScrollBar {}
                    delegate: Rectangle {
                        required property string fileName
                        required property url fileUrl
                        required property bool fileIsDir
                        required property int fileSize
                        required property date fileModified
                        readonly property bool sel: chooser.selectedPath === chooser.localPath(fileUrl)
                        width: ListView.view.width
                        height: 36
                        radius: Theme.radiusSmall
                        color: sel ? Theme.primaryContainer : rowHover.hovered ? Theme.surfaceContainerHigh : "transparent"
                        HoverHandler { id: rowHover }
                        TapHandler {
                            // Files are picked in file mode, folders in folder mode.
                            onTapped: if (fileIsDir === chooser.selectFolder) chooser.selectedPath = chooser.localPath(fileUrl)
                            onDoubleTapped: {
                                if (fileIsDir) chooser.navigate(fileUrl)
                                else { chooser.selectedPath = chooser.localPath(fileUrl); chooser.accept_() }
                            }
                        }
                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 12
                            spacing: 12
                            readonly property color fg: parent.sel ? Theme.textOnPrimaryContainer : Theme.textOnSurface
                            Text {
                                text: chooser.fileGlyph(fileName, fileIsDir)
                                font.family: Theme.iconFontFamily
                                font.pixelSize: 20
                                // Same icon colors as the sidebar (MListItem).
                                color: parent.parent.sel ? Theme.textOnPrimaryContainer : Theme.textOnSurfaceVariant
                                Layout.preferredWidth: 22
                            }
                            Text { text: fileName; color: parent.fg; font.pixelSize: Theme.fontSizeBody; elide: Text.ElideMiddle; Layout.fillWidth: true }
                            Text {
                                text: fileIsDir ? "" : chooser.sizeText(fileSize)
                                color: Theme.textOnSurfaceVariant; font.pixelSize: Theme.fontSizeSmall
                                Layout.preferredWidth: 80
                            }
                            Text {
                                text: Qt.formatDateTime(fileModified, "yyyy-MM-dd HH:mm")
                                color: Theme.textOnSurfaceVariant; font.pixelSize: Theme.fontSizeSmall
                                Layout.preferredWidth: 130
                            }
                        }
                    }
                    Text {
                        anchors.centerIn: parent
                        visible: fileView.count === 0
                        text: chooser.selectFolder ? qsTr("No subfolders") : qsTr("No matching files")
                        color: Theme.textOnSurfaceVariant
                    }
                }
            }
        }

        Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.outlineVariant }

        // ---- Footer ----
        RowLayout {
            Layout.fillWidth: true
            Layout.margins: 14
            spacing: 10
            MTextField {
                Layout.fillWidth: true
                text: chooser.selectedPath
                placeholderText: chooser.selectFolder ? qsTr("Folder") : qsTr("File")
                onTextEdited: chooser.selectedPath = text
                onAccepted: chooser.accept_()
            }
            MComboBox {
                visible: !chooser.selectFolder && chooser.nameFilters.length > 0
                Layout.preferredWidth: 220
                model: chooser.nameFilters
                currentIndex: chooser.filterIndex
                onActivated: index => chooser.filterIndex = index
            }
            MButton { text: qsTr("Cancel"); variant: "text"; onClicked: chooser.close() }
            MButton {
                text: chooser.selectFolder ? qsTr("Select Folder") : qsTr("Open")
                enabled: chooser.selectedPath.trim() !== ""
                onClicked: chooser.accept_()
            }
        }
    }
}
