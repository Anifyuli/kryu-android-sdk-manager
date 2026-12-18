import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import Kryu

Item {
    id: page

    property string searchText: ""
    property string selectedCategory: ""
    property var rows: []
    property var categories: []
    property var selected: ({})

    // Merge installed / available / updates into one row model per category,
    // Android Studio SDK Manager style: everything listed once with a status.
    function rebuild() {
        const byPath = ({})
        const add = (item, status) => {
            const key = item.path
            const existing = byPath[key]
            // "update" wins over "installed", which wins over "available".
            const rank = { "available": 0, "installed": 1, "update": 2 }
            if (!existing || rank[status] > rank[existing.status]) {
                byPath[key] = {
                    path: item.path,
                    version: item.version,
                    description: item.description,
                    status: status
                }
            }
        }
        for (const item of sdkManager.available) add(item, "available")
        for (const item of sdkManager.installed) add(item, "installed")
        for (const item of sdkManager.updates) add(item, "update")

        const catMap = ({})
        const catOrder = []
        const orderedCats = [
            qsTr("SDK Platforms"), qsTr("Build-Tools"), qsTr("System Images"),
            "Platform-Tools", qsTr("Command-line Tools"), "Emulator",
            qsTr("NDK"), qsTr("Sources"), qsTr("Extras"), qsTr("Other")
        ]
        for (const key in byPath) {
            const cat = categoryOf(byPath[key].path)
            if (!catMap[cat]) {
                catMap[cat] = []
                catOrder.push(cat)
            }
            catMap[cat].push(byPath[key])
        }
        catOrder.sort((a, b) => {
            const ia = orderedCats.indexOf(a), ib = orderedCats.indexOf(b)
            return (ia < 0 ? 99 : ia) - (ib < 0 ? 99 : ib)
        })

        categories = catOrder.map(c => ({ label: c, count: catMap[c].length }))

        if (selectedCategory === "" || !catMap[selectedCategory]) {
            selectedCategory = catOrder.length > 0 ? catOrder[0] : ""
        }

        const needle = searchText.toLowerCase()
        const out = []
        for (const item of (catMap[selectedCategory] || [])) {
            if (needle !== "") {
                const hay = (item.path + " " + item.description).toLowerCase()
                if (hay.indexOf(needle) < 0)
                    continue
            }
            out.push(item)
        }
        out.sort((a, b) => a.path < b.path ? -1 : (a.path > b.path ? 1 : 0))
        rows = out
    }

    function categoryOf(path) {
        const seg = path.split(";")[0]
        switch (seg) {
        case "platforms": return qsTr("SDK Platforms")
        case "build-tools": return qsTr("Build-Tools")
        case "system-images": return qsTr("System Images")
        case "platform-tools": return "Platform-Tools"
        case "cmdline-tools": return qsTr("Command-line Tools")
        case "emulator": return "Emulator"
        case "ndk": return "NDK"
        case "sources": return qsTr("Sources")
        case "extras": return qsTr("Extras")
        default: return qsTr("Other")
        }
    }

    function statusName(status) {
        if (status === "installed") return qsTr("Installed")
        if (status === "update") return qsTr("Update")
        return qsTr("Available")
    }

    function statusColor(status) {
        if (status === "installed") return Theme.secondaryContainer
        if (status === "update") return Theme.tertiaryContainer
        return Theme.surfaceContainerHigh
    }

    function statusTextColor(status) {
        if (status === "installed") return Theme.onSecondaryContainer
        if (status === "update") return Theme.onTertiaryContainer
        return Theme.onSurfaceVariant
    }

    function selectedPaths(forInstall) {
        const out = []
        for (const row of rows) {
            if (selected[row.path] !== true)
                continue
            const isInstalled = row.status === "installed"
            if (forInstall !== isInstalled)
                out.push(row.path)
        }
        return out
    }

    function installSelected() {
        const paths = selectedPaths(true)
        if (paths.length > 0)
            sdkManager.installMany(paths)
        selected = ({})
    }

    function removeSelected() {
        const paths = selectedPaths(false)
        if (paths.length > 0)
            sdkManager.uninstallMany(paths)
        selected = ({})
    }

    Component.onCompleted: rebuild()
    onSelectedCategoryChanged: rebuild()
    onSearchTextChanged: rebuild()

    Connections {
        target: sdkManager
        function onPackagesChanged() { page.rebuild() }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 12

        // Header
        RowLayout {
            Layout.fillWidth: true
            spacing: 12
            MTextField {
                Layout.fillWidth: true
                Layout.maximumWidth: 480
                placeholderText: qsTr("Search packages… (e.g. platform-tools, system-images)")
                text: page.searchText
                onTextEdited: page.searchText = text
                enabled: sdkManager.cmdlineToolsInstalled
            }
            Item { Layout.fillWidth: true }
            MButton {
                text: qsTr("Accept Licenses")
                variant: "tonal"
                enabled: !sdkManager.busy && sdkManager.cmdlineToolsInstalled
                onClicked: sdkManager.acceptLicenses()
            }
            MButton {
                text: qsTr("Update All")
                variant: "tonal"
                enabled: !sdkManager.busy && sdkManager.cmdlineToolsInstalled
                onClicked: sdkManager.update()
            }
            MButton {
                text: qsTr("Refresh")
                variant: "outlined"
                enabled: !sdkManager.busy
                onClicked: sdkManager.refresh()
            }
        }

        // Empty state: tools missing
        Text {
            visible: !sdkManager.cmdlineToolsInstalled
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.alignment: Qt.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            text: qsTr("Command-line tools are not installed.\nOpen the Dashboard to download them.")
            color: Theme.onSurfaceVariant
            horizontalAlignment: Text.AlignHCenter
        }

        RowLayout {
            visible: sdkManager.cmdlineToolsInstalled
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 12

            // ---------- Category sidebar ----------
            Rectangle {
                Layout.preferredWidth: 220
                Layout.fillHeight: true
                radius: Theme.radiusLarge
                color: Theme.surfaceContainer
                clip: true

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 8
                    spacing: 4

                    Text {
                        text: qsTr("Categories")
                        color: Theme.onSurfaceVariant
                        font.pixelSize: Theme.fontSizeSmall
                        font.weight: Font.DemiBold
                        Layout.leftMargin: 8
                        Layout.topMargin: 8
                    }

                    ListView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        spacing: 2
                        model: page.categories

                        delegate: Rectangle {
                            required property var modelData
                            required property int index
                            width: ListView.view.width
                            height: 40
                            radius: Theme.radiusMedium
                            color: modelData.label === page.selectedCategory
                                   ? Theme.primaryContainer : "transparent"

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 12
                                anchors.rightMargin: 12
                                spacing: 8
                                Text {
                                    text: modelData.label
                                    color: modelData.label === page.selectedCategory
                                           ? Theme.onPrimaryContainer : Theme.onSurface
                                    font.pixelSize: Theme.fontSizeBody
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }
                                MChip {
                                    text: modelData.count
                                    chipColor: modelData.label === page.selectedCategory
                                               ? Theme.primary : Theme.surfaceContainerHigh
                                    textColor: modelData.label === page.selectedCategory
                                              ? Theme.onPrimary : Theme.onSurfaceVariant
                                }
                            }

                            TapHandler {
                                onTapped: page.selectedCategory = modelData.label
                            }
                        }
                    }
                }
            }

            // ---------- Package list ----------
            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 8

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10
                    Text {
                        text: page.selectedCategory
                        color: Theme.onSurface
                        font.pixelSize: Theme.fontSizeTitle
                        font.weight: Font.DemiBold
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                    MChip { text: page.rows.length + " " + qsTr("packages") }
                }

                Text {
                    visible: page.rows.length === 0 && !sdkManager.busy
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.alignment: Qt.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    text: qsTr("No packages match the filter.")
                    color: Theme.onSurfaceVariant
                    horizontalAlignment: Text.AlignHCenter
                }

                ListView {
                    id: pkgList
                    visible: page.rows.length > 0
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: 6
                    model: page.rows

                    delegate: Rectangle {
                        required property var modelData
                        required property int index
                        width: ListView.view.width
                        height: 68
                        radius: Theme.radiusMedium
                        color: Theme.surfaceContainer

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 8
                            anchors.rightMargin: 14
                            spacing: 12

                            CheckBox {
                                checked: page.selected[modelData.path] === true
                                onToggled: {
                                    const copy = Object.assign({}, page.selected)
                                    if (checked) copy[modelData.path] = true
                                    else delete copy[modelData.path]
                                    page.selected = copy
                                }
                                enabled: !sdkManager.busy
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 3
                                Text {
                                    text: modelData.path
                                    color: Theme.primary
                                    font.family: Theme.monoFamily
                                    font.pixelSize: Theme.fontSizeBody
                                    elide: Text.ElideMiddle
                                    Layout.fillWidth: true
                                }
                                Text {
                                    text: modelData.description
                                    color: Theme.onSurfaceVariant
                                    font.pixelSize: Theme.fontSizeSmall
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }
                            }

                            MChip {
                                visible: modelData.version !== ""
                                text: modelData.version
                            }
                            MChip {
                                text: page.statusName(modelData.status)
                                chipColor: page.statusColor(modelData.status)
                                textColor: page.statusTextColor(modelData.status)
                            }
                        }
                    }
                }

                // ---------- Action bar ----------
                Rectangle {
                    Layout.fillWidth: true
                    height: 52
                    radius: Theme.radiusLarge
                    color: Theme.surfaceContainerHigh

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 16
                        anchors.rightMargin: 12
                        spacing: 12

                        Text {
                            text: {
                                const n = page.selectedPaths(true).length
                                const m = page.selectedPaths(false).length
                                const parts = []
                                if (n > 0) parts.push(qsTr("%1 to install").arg(n))
                                if (m > 0) parts.push(qsTr("%1 to remove").arg(m))
                                return parts.length > 0 ? parts.join(" · ") : qsTr("Nothing selected")
                            }
                            color: Theme.onSurfaceVariant
                            font.pixelSize: Theme.fontSizeSmall
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                        MButton {
                            text: qsTr("Install Selected")
                            variant: "filled"
                            enabled: !sdkManager.busy && page.selectedPaths(true).length > 0
                            onClicked: page.installSelected()
                        }
                        MButton {
                            text: qsTr("Remove Selected")
                            variant: "outlined"
                            enabled: !sdkManager.busy && page.selectedPaths(false).length > 0
                            onClicked: page.removeSelected()
                        }
                    }
                }
            }
        }
    }

    // Busy indicator
    Rectangle {
        anchors.bottom: parent.bottom
        width: parent.width
        height: sdkManager.busy ? 3 : 0
        color: Theme.primary
        Behavior on height { NumberAnimation { duration: 150 } }
    }
}
