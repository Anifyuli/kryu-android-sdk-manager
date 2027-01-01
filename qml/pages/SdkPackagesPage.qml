import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import Kryu

// Android Studio SDK Manager style: two tabs (SDK Platforms / SDK Tools),
// each a tree of expandable groups (API level, tool family) whose children
// are the concrete packages.
Item {
    id: page

    property string searchText: ""
    property int tab: 0 // 0 = SDK Platforms, 1 = SDK Tools, 2 = Update Sites
    property var packages: ({}) // path -> { path, version, description, status }
    property var groups: [] // groups of the current tab
    property var rows: [] // flattened tree rows for the ListView
    property var expanded: ({})
    property var selected: ({})

    readonly property var androidVersions: Theme.androidVersions
    readonly property var toolLabels: ({
        "build-tools": qsTr("Android SDK Build-Tools"),
        "ndk": qsTr("NDK (Side by side)"),
        "ndk-bundle": qsTr("NDK (legacy)"),
        "cmake": "CMake",
        "cmdline-tools": qsTr("Android SDK Command-line Tools"),
        "platform-tools": qsTr("Android SDK Platform-Tools"),
        "emulator": qsTr("Android Emulator"),
        "extras": qsTr("Extras"),
        "skiaparser": qsTr("Layout Inspector image server")
    })
    readonly property var toolOrder: ["build-tools", "ndk", "cmake", "cmdline-tools",
        "platform-tools", "emulator", "extras"]

    function segments(path) { return path.split(/[;/]/) }

    // API level of a platform-tab package, or "" for tool packages.
    function apiOf(path) {
        const segs = segments(path)
        if (["platforms", "sources", "system-images"].indexOf(segs[0]) >= 0) {
            for (const s of segs)
                if (s.startsWith("android-")) return s.slice(8)
        }
        if (segs[0] === "add-ons") {
            const m = path.match(/-(\d+)$/)
            if (m) return m[1]
        }
        return ""
    }

    function apiLabel(api) {
        const base = api.split(/[.-]/)[0]
        const name = androidVersions[base]
        if (name) return qsTr("Android %1 (API %2)").arg(name).arg(api)
        if (/^\d/.test(api)) return qsTr("Android API %1").arg(api)
        return qsTr("Android %1 (Preview)").arg(api)
    }

    function apiSortKey(api) {
        const n = parseFloat(api)
        return isNaN(n) ? 10000 : n // previews (codenames) on top
    }

    // Natural compare so 34.0.10 > 34.0.9.
    function naturalCompare(a, b) {
        return a.localeCompare(b, undefined, { numeric: true })
    }

    function childRank(path) {
        const seg = segments(path)[0]
        return { "platforms": 0, "sources": 1, "add-ons": 2, "system-images": 3 }[seg] ?? 4
    }

    function rebuild() {
        const merged = ({})
        const rank = { "available": 0, "installed": 1, "update": 2 }
        const add = (item, status) => {
            const existing = merged[item.path]
            if (!existing || rank[status] > rank[existing.status]) {
                merged[item.path] = {
                    path: item.path,
                    version: item.version || (existing ? existing.version : ""),
                    description: item.description || (existing ? existing.description : ""),
                    status: status
                }
            }
        }
        for (const item of sdkManager.available) add(item, "available")
        for (const item of sdkManager.installed) add(item, "installed")
        for (const item of sdkManager.updates) add(item, "update")
        packages = merged

        // Group both tabs: the current one is shown, a search covers both.
        allGroups = [groupTab(merged, 0), groupTab(merged, 1)]
        groups = allGroups[tab] || [] // Update Sites (tab 2) has no package groups
        flatten()
    }

    property var allGroups: [[], []]
    function groupTab(merged, t) {
        const byKey = ({})
        for (const path in merged) {
            const api = apiOf(path)
            if ((t === 0) !== (api !== ""))
                continue
            const key = t === 0 ? "api:" + api : segments(path)[0]
            if (!byKey[key]) {
                byKey[key] = {
                    key: key, tab: t,
                    label: t === 0 ? apiLabel(api) : (toolLabels[key] || key),
                    sortKey: t === 0 ? -apiSortKey(api)
                                     : (toolOrder.indexOf(key) < 0 ? 99 : toolOrder.indexOf(key)),
                    children: []
                }
            }
            byKey[key].children.push(merged[path])
        }
        const list = Object.values(byKey)
        for (const g of list) {
            if (t === 0)
                g.children.sort((a, b) => childRank(a.path) - childRank(b.path) || naturalCompare(a.path, b.path))
            else
                g.children.sort((a, b) => naturalCompare(b.path, a.path)) // newest first
        }
        list.sort((a, b) => a.sortKey - b.sortKey || a.label.localeCompare(b.label))
        return list
    }

    // Update channel filter (Android CLI lists every channel). Installed
    // packages always stay visible.
    function inChannel(pkg) {
        if (pkg.status !== "available") return true
        const ch = appSettings.channel
        if (ch >= 2) return true
        const text = (pkg.path + " " + pkg.version).toLowerCase()
        const api = apiOf(pkg.path)
        const canary = /canary|alpha|\bdev\b|preview/.test(text) || (api !== "" && !/^\d/.test(api))
        const beta = /beta|-rc|\brc\d*\b/.test(text)
        return ch === 1 ? !canary : !(canary || beta)
    }

    // Search: every word must appear in the package's path, name, version or
    // group ("38", "build 36", "play arm64", "api 35"); separators ; / - _
    // count as spaces. With no such match, words may be spelled with gaps
    // ("bldtls" finds build-tools): a subsequence match.
    function normalize(s) { return (s || "").toLowerCase().replace(/[;\/_\-:,()]+/g, " ") }
    function subsequence(word, hay) {
        let i = 0
        for (let j = 0; j < hay.length && i < word.length; ++j)
            if (hay[j] === word[i]) ++i
        return i === word.length
    }
    function matches(pkg, group, words, fuzzy) {
        if (!inChannel(pkg)) return false
        if (words.length === 0) return true
        const hay = normalize(pkg.path + " " + pkg.description + " " + pkg.version + " " + group.label)
        return words.every(w => fuzzy ? subsequence(w, hay.replace(/ /g, "")) : hay.indexOf(w) >= 0)
    }

    function flatten() {
        const words = normalize(searchText).split(" ").filter(w => w !== "")
        const searching = words.length > 0
        const source = searching ? allGroups[0].concat(allGroups[1]) : groups
        let out = collect(source, words, false, searching)
        if (searching && out.length === 0)
            out = collect(source, words, true, searching)
        rows = out
    }

    function collect(source, words, fuzzy, searching) {
        const out = []
        for (const g of source) {
            const kids = g.children.filter(c => matches(c, g, words, fuzzy))
            if (kids.length === 0)
                continue
            // Single-package tool families render as a plain top-level leaf.
            if (g.tab === 1 && g.children.length === 1) {
                out.push(Object.assign({ kind: "pkg", depth: 0, title: g.label }, kids[0]))
                continue
            }
            const installed = g.children.filter(c => c.status !== "available").length
            const updates = g.children.filter(c => c.status === "update").length
            const isOpen = searching || expanded[g.key] === true
            out.push({ kind: "group", key: g.key, title: g.label, depth: 0, open: isOpen,
                       paths: kids.map(c => c.path), total: g.children.length,
                       installed: installed, updates: updates })
            if (isOpen)
                for (const c of kids)
                    out.push(Object.assign({ kind: "pkg", depth: 1, title: c.description || c.path }, c))
        }
        return out
    }

    // Sizes: disk use when installed, download size otherwise.
    // Each read of a C++ map property copies it whole into a new JS object:
    // read the size maps once per change, not once per row.
    readonly property var downloadSizes: sdkManager.downloadSizes
    readonly property var diskSizes: sdkManager.diskSizes
    function sizeKey(path) { return path.replace(/\//g, ";") }
    function bytes(n) {
        if (!(n > 0)) return ""
        const units = ["B", "KB", "MB", "GB"]
        let i = 0
        while (n >= 1024 && i < units.length - 1) { n /= 1024; i++ }
        return (i >= 2 ? n.toFixed(n < 10 ? 1 : 0) : Math.round(n)) + " " + units[i]
    }
    function sizeOf(pkg) {
        const k = sizeKey(pkg.path)
        return pkg.status === "installed" ? (page.diskSizes[k] || 0) : (page.downloadSizes[k] || 0)
    }
    // paths can be undefined for a moment: when the rows change, a row's
    // bindings may run with the new modelData before isGroup follows.
    function groupSize(paths) { // installed parts on disk
        let n = 0
        for (const p of paths || []) n += page.diskSizes[sizeKey(p)] || 0
        return n
    }

    function toggleExpanded(key) {
        const copy = Object.assign({}, expanded)
        copy[key] = !copy[key]
        expanded = copy
        flatten()
    }

    function setSelected(paths, on) {
        const copy = Object.assign({}, selected)
        for (const p of paths) {
            if (on) copy[p] = true
            else delete copy[p]
        }
        selected = copy
    }

    function selectedCount(paths) {
        let n = 0
        for (const p of paths || []) if (selected[p] === true) n++
        return n
    }

    // Selected packages to install (not installed / has update) or remove.
    // Every selected path among these would be removed (installed, no update).
    function allRemoving(paths) {
        const sel = (paths || []).filter(p => selected[p] === true)
        return sel.length > 0 && sel.every(p => packages[p] && packages[p].status === "installed")
    }
    function selectedPaths(forInstall) {
        const out = []
        for (const path in selected) {
            const pkg = packages[path]
            if (!pkg) continue
            if (forInstall !== (pkg.status === "installed"))
                out.push(path)
        }
        return out
    }

    readonly property int selectedUpdates: {
        let n = 0
        for (const path in selected)
            if (packages[path] && packages[path].status === "update") n++
        return n
    }

    function statusName(status) {
        if (status === "installed") return qsTr("Installed")
        if (status === "update") return qsTr("Update available")
        return qsTr("Not installed")
    }

    Component.onCompleted: { rebuild(); sdkManager.loadSizes() }
    onTabChanged: rebuild()

    Connections {
        target: appSettings
        function onChannelChanged() { page.flatten() }
    }

    // ---- Update sites helpers ----
    function saveSites(list) { sdkManager.setUserSites(list) }
    function sitesCopy() { return sdkManager.userSites.map(x => Object.assign({}, x)) }
    onSearchTextChanged: flatten()

    Connections {
        target: sdkManager
        function onPackagesChanged() {
            // Drop selections that no longer exist / changed state.
            page.selected = ({})
            page.rebuild()
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 14

        // Header
        RowLayout {
            Layout.fillWidth: true
            spacing: 12
            MSegmented {
                options: [qsTr("SDK Platforms"), qsTr("SDK Tools"), qsTr("Update Sites")]
                currentIndex: page.tab
                onActivated: index => page.tab = index
            }
            MTextField {
                Layout.fillWidth: true
                Layout.maximumWidth: 420
                placeholderText: qsTr("Search packages…")
                visible: page.tab !== 2
                text: page.searchText
                onTextEdited: page.searchText = text
                enabled: sdkManager.cmdlineToolsInstalled
            }
            MButton {
                text: sdkManager.licensesAccepted ? qsTr("Licenses Accepted") : qsTr("Accept Licenses")
                glyph: sdkManager.licensesAccepted ? Theme.iconCodes.check : ""
                variant: "tonal"
                enabled: !sdkManager.licensesAccepted && sdkManager.cmdlineToolsInstalled
                onClicked: sdkManager.acceptLicenses()
            }
            MButton {
                text: qsTr("Update All")
                variant: "tonal"
                enabled: sdkManager.cmdlineToolsInstalled && sdkManager.updates.length > 0
                onClicked: AppState.confirm({
                    title: qsTr("Update %1 package(s)?").arg(sdkManager.updates.length),
                    text: qsTr("Kryu downloads the newest revision of each and accepts their licenses. Running emulators may need a restart afterwards."),
                    details: sdkManager.updates.map(p => p.path + "  →  " + (p.version || "")),
                    confirmText: qsTr("Update All"),
                    glyph: Theme.iconCodes.download,
                    onAccepted: () => sdkManager.update()
                })
            }
            MButton {
                text: qsTr("Refresh")
                glyph: Theme.iconCodes.refresh
                variant: "outlined"
                busy: sdkManager.busy
                enabled: sdkManager.cmdlineToolsInstalled
                onClicked: sdkManager.refresh()
            }
        }

        // Empty / loading states
        Text {
            visible: page.tab !== 2 && (!sdkManager.cmdlineToolsInstalled || page.rows.length === 0)
            Layout.fillWidth: true
            Layout.fillHeight: true
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            wrapMode: Text.WordWrap
            color: Theme.textOnSurfaceVariant
            text: {
                if (!sdkManager.cmdlineToolsInstalled)
                    return qsTr("Command-line tools are not installed.\nOpen the Dashboard to download them.")
                if (sdkManager.busy && Object.keys(page.packages).length === 0)
                    return qsTr("Loading package list from the SDK repository…")
                if (sdkManager.listError !== "")
                    return sdkManager.listError
                if (page.searchText !== "")
                    return qsTr("No packages match “%1”.").arg(page.searchText)
                return qsTr("No packages found. Press Refresh to query the repository.")
            }
        }

        // Tree
        Rectangle {
            visible: page.tab !== 2 && sdkManager.cmdlineToolsInstalled && page.rows.length > 0
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: Theme.radiusLarge
            color: Theme.surfaceContainer
            clip: true

            ColumnLayout {
                anchors.fill: parent
                spacing: 0

                // Column header
                RowLayout {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 40
                    Layout.leftMargin: 52
                    Layout.rightMargin: 20
                    spacing: 12
                    Text { text: qsTr("Name"); color: Theme.textOnSurfaceVariant; font.pixelSize: Theme.fontSizeSmall; font.weight: Font.DemiBold; Layout.fillWidth: true }
                    Text { text: qsTr("Version"); color: Theme.textOnSurfaceVariant; font.pixelSize: Theme.fontSizeSmall; font.weight: Font.DemiBold; Layout.preferredWidth: 110 }
                    Text { text: qsTr("Size"); color: Theme.textOnSurfaceVariant; font.pixelSize: Theme.fontSizeSmall; font.weight: Font.DemiBold; Layout.preferredWidth: 90 }
                    Text { text: qsTr("Status"); color: Theme.textOnSurfaceVariant; font.pixelSize: Theme.fontSizeSmall; font.weight: Font.DemiBold; Layout.preferredWidth: 130 }
                }
                MDivider { Layout.fillWidth: true }

                ListView {
                    id: tree
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    model: page.rows
                    ScrollBar.vertical: ScrollBar {}

                    delegate: Rectangle {
                        id: rowItem
                        required property var modelData
                        required property int index
                        readonly property bool isGroup: modelData.kind === "group"

                        width: ListView.view.width
                        height: isGroup ? 48 : 52
                        // Something is installed here: a group gets a green
                        // stripe and a light tint, so it stands out closed too.
                        readonly property bool hasInstalled: isGroup ? modelData.installed > 0
                                                                     : modelData.status !== "available"
                        color: hover.hovered ? Theme.surfaceContainerHigh
                             : isGroup && hasInstalled ? Qt.rgba(Theme.successContainer.r, Theme.successContainer.g,
                                                                 Theme.successContainer.b, 0.35)
                             : "transparent"

                        Rectangle {
                            visible: rowItem.hasInstalled
                            x: rowItem.modelData.depth * 28
                            width: 3
                            height: parent.height - 12
                            anchors.verticalCenter: parent.verticalCenter
                            radius: 2
                            color: rowItem.modelData.status === "update"
                                   || (rowItem.isGroup && rowItem.modelData.updates > 0) ? Theme.warning : Theme.success
                        }

                        HoverHandler { id: hover }
                        TapHandler {
                            enabled: rowItem.isGroup
                            onTapped: page.toggleExpanded(rowItem.modelData.key)
                        }

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 12 + rowItem.modelData.depth * 28
                            anchors.rightMargin: 20
                            spacing: 12

                            // Expander (groups) / spacer (leaves)
                            Text {
                                Layout.preferredWidth: 20
                                text: rowItem.isGroup ? Theme.iconCodes.chevronRight : ""
                                color: Theme.textOnSurfaceVariant
                                font.family: Theme.iconFontFamily
                                font.pixelSize: 20
                                rotation: rowItem.isGroup && rowItem.modelData.open ? 90 : 0
                                Behavior on rotation { NumberAnimation { duration: 120 } }
                            }

                            MCheckbox {
                                readonly property int count: rowItem.isGroup
                                    ? page.selectedCount(rowItem.modelData.paths) : 0
                                checked: rowItem.isGroup ? count === rowItem.modelData.paths.length
                                                         : page.selected[rowItem.modelData.path] === true
                                partial: rowItem.isGroup && count > 0 && !checked
                                removing: rowItem.isGroup ? page.allRemoving(rowItem.modelData.paths)
                                                          : rowItem.modelData.status === "installed"
                                onToggled: {
                                    if (rowItem.isGroup)
                                        page.setSelected(rowItem.modelData.paths, count < rowItem.modelData.paths.length)
                                    else
                                        page.setSelected([rowItem.modelData.path], !checked)
                                }
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2
                                Text {
                                    text: rowItem.modelData.title
                                    color: Theme.textOnSurface
                                    font.pixelSize: Theme.fontSizeBody
                                    font.weight: rowItem.isGroup ? Font.DemiBold : Font.Normal
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }
                                Text {
                                    visible: !rowItem.isGroup
                                    text: rowItem.modelData.path || ""
                                    color: Theme.textOnSurfaceVariant
                                    font.family: Theme.monoFamily
                                    font.pixelSize: 11
                                    elide: Text.ElideMiddle
                                    Layout.fillWidth: true
                                }
                            }

                            Text {
                                Layout.preferredWidth: 110
                                text: rowItem.isGroup ? qsTr("%n package(s)", "", rowItem.modelData.total)
                                                      : (rowItem.modelData.version || "")
                                color: Theme.textOnSurfaceVariant
                                font.pixelSize: Theme.fontSizeSmall
                                elide: Text.ElideRight
                            }

                            // Installed: space on disk. Not installed: download.
                            Text {
                                Layout.preferredWidth: 90
                                text: rowItem.isGroup ? page.bytes(page.groupSize(rowItem.modelData.paths))
                                                      : page.bytes(page.sizeOf(rowItem.modelData))
                                color: Theme.textOnSurfaceVariant
                                font.pixelSize: Theme.fontSizeSmall
                                ToolTip.visible: sizeHover.hovered && text !== ""
                                ToolTip.delay: 400
                                ToolTip.text: rowItem.isGroup || rowItem.modelData.status === "installed"
                                              ? qsTr("On disk") : qsTr("Download size")
                                HoverHandler { id: sizeHover }
                            }

                            Item {
                                Layout.preferredWidth: 130
                                Layout.fillHeight: true
                                MChip {
                                    anchors.verticalCenter: parent.verticalCenter
                                    readonly property string status: rowItem.isGroup
                                        ? (rowItem.modelData.updates > 0 ? "update"
                                           : (rowItem.modelData.installed > 0 ? "installed" : "available"))
                                        : rowItem.modelData.status
                                    text: rowItem.isGroup
                                          ? (rowItem.modelData.updates > 0
                                             ? qsTr("%1 update(s)").arg(rowItem.modelData.updates)
                                             : (rowItem.modelData.installed > 0
                                                ? qsTr("%1 of %2 installed").arg(rowItem.modelData.installed).arg(rowItem.modelData.total)
                                                : qsTr("Not installed")))
                                          : page.statusName(status)
                                    tone: status === "installed" ? "success" : status === "update" ? "update" : "neutral"
                                }
                            }
                        }
                    }
                }
            }
        }

        // ---------- Update Sites (tab 2) ----------
        ScrollView {
            visible: page.tab === 2
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentWidth: availableWidth
            rightPadding: ScrollBar.vertical.visible ? ScrollBar.vertical.width : 0 // Material bars overlay the content

            ColumnLayout {
                width: parent.width
                spacing: 14

                MCard {
                    visible: sdkManager.usesAndroidCli
                    Layout.fillWidth: true
                    cardColor: Theme.warningContainer
                    RowLayout {
                        spacing: 12
                        Layout.fillWidth: true
                        Text {
                            text: Theme.iconCodes.warningIcon
                            color: Theme.textOnTertiaryContainer
                            font.family: Theme.iconFontFamily
                            font.pixelSize: 22
                            Layout.alignment: Qt.AlignTop
                        }
                        Text {
                            text: qsTr("Your command-line tools are the new Android CLI, which only uses Google's repositories: custom sites below are saved but ignored. The update channel still applies. To use custom sites, install the classic command-line tools from the Dashboard: Kryu puts them in cmdline-tools/kryu and leaves Android Studio's copy untouched.")
                            color: Theme.textOnTertiaryContainer
                            font.pixelSize: Theme.fontSizeSmall
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }
                    }
                }

                MCard {
                    Layout.fillWidth: true
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 16
                        ColumnLayout {
                            spacing: 2
                            Layout.fillWidth: true
                            Text {
                                text: qsTr("Update channel")
                                color: Theme.textOnSurface
                                font.pixelSize: 16
                                font.weight: Font.DemiBold
                            }
                            Text {
                                text: [qsTr("Only stable releases."),
                                       qsTr("Stable and beta releases."),
                                       qsTr("Stable, beta and dev releases."),
                                       qsTr("Everything, including canary and preview builds.")][appSettings.channel]
                                color: Theme.textOnSurfaceVariant
                                font.pixelSize: Theme.fontSizeSmall
                                Layout.fillWidth: true
                            }
                        }
                        MSegmented {
                            options: [qsTr("Stable"), qsTr("Beta"), qsTr("Dev"), qsTr("Canary")]
                            currentIndex: appSettings.channel
                            onActivated: index => appSettings.channel = index
                        }
                    }
                }

                MCard {
                    Layout.fillWidth: true
                    Text {
                        text: qsTr("Google repositories")
                        color: Theme.textOnSurface
                        font.pixelSize: 16
                        font.weight: Font.DemiBold
                    }
                    Repeater {
                        model: sdkManager.defaultSites
                        delegate: RowLayout {
                            required property var modelData
                            Layout.fillWidth: true
                            Layout.preferredHeight: 36
                            spacing: 12
                            Text {
                                text: Theme.iconCodes.checkCircle
                                color: Theme.success
                                font.family: Theme.iconFontFamily
                                font.pixelSize: 18
                            }
                            Text {
                                text: modelData.name
                                color: Theme.textOnSurface
                                font.pixelSize: Theme.fontSizeBody
                                Layout.preferredWidth: 260
                                elide: Text.ElideRight
                            }
                            Text {
                                text: modelData.url
                                color: Theme.textOnSurfaceVariant
                                font.family: Theme.monoFamily
                                font.pixelSize: Theme.fontSizeSmall
                                elide: Text.ElideMiddle
                                Layout.fillWidth: true
                            }
                        }
                    }
                }

                MCard {
                    Layout.fillWidth: true
                    RowLayout {
                        Layout.fillWidth: true
                        ColumnLayout {
                            spacing: 2
                            Layout.fillWidth: true
                            Text {
                                text: qsTr("Custom update sites")
                                color: Theme.textOnSurface
                                font.pixelSize: 16
                                font.weight: Font.DemiBold
                            }
                            Text {
                                text: sdkManager.repositoriesCfgPath()
                                color: Theme.textOnSurfaceVariant
                                font.family: Theme.monoFamily
                                font.pixelSize: Theme.fontSizeSmall
                                elide: Text.ElideMiddle
                                Layout.fillWidth: true
                            }
                        }
                        MButton {
                            text: qsTr("Add Site")
                            glyph: Theme.iconCodes.add
                            variant: "tonal"
                            onClicked: siteDialog.openFor(-1)
                        }
                    }
                    Text {
                        visible: sdkManager.userSites.length === 0
                        text: qsTr("No custom sites. Add a repository XML URL, e.g. a company mirror.")
                        color: Theme.textOnSurfaceVariant
                        font.pixelSize: Theme.fontSizeBody
                        Layout.topMargin: 6
                    }
                    Repeater {
                        model: sdkManager.userSites
                        delegate: RowLayout {
                            required property var modelData
                            required property int index
                            Layout.fillWidth: true
                            Layout.preferredHeight: 44
                            spacing: 12
                            MCheckbox {
                                checked: modelData.enabled
                                onToggled: {
                                    const list = page.sitesCopy()
                                    list[index].enabled = !checked
                                    page.saveSites(list)
                                }
                            }
                            Text {
                                text: modelData.name
                                color: Theme.textOnSurface
                                font.pixelSize: Theme.fontSizeBody
                                Layout.preferredWidth: 220
                                elide: Text.ElideRight
                            }
                            Text {
                                text: modelData.url
                                color: Theme.textOnSurfaceVariant
                                font.family: Theme.monoFamily
                                font.pixelSize: Theme.fontSizeSmall
                                elide: Text.ElideMiddle
                                Layout.fillWidth: true
                            }
                            MButton {
                                text: qsTr("Edit")
                                variant: "outlined"
                                onClicked: siteDialog.openFor(index)
                            }
                            MButton {
                                text: qsTr("Remove")
                                variant: "outlined"
                                danger: true
                                onClicked: {
                                    const list = page.sitesCopy()
                                    list.splice(index, 1)
                                    page.saveSites(list)
                                }
                            }
                        }
                    }
                }
            }
        }

        // Action bar
        Rectangle {
            visible: page.tab !== 2 && sdkManager.cmdlineToolsInstalled
            Layout.fillWidth: true
            Layout.preferredHeight: 60
            radius: Theme.radiusLarge
            color: Theme.surfaceContainerHigh

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 20
                anchors.rightMargin: 12
                spacing: 12

                Text {
                    text: {
                        const u = page.selectedUpdates
                        const n = page.selectedPaths(true).length - u
                        const m = page.selectedPaths(false).length
                        const parts = []
                        if (n > 0) parts.push(qsTr("%1 to install").arg(n))
                        if (u > 0) parts.push(qsTr("%1 to update").arg(u))
                        if (m > 0) parts.push(qsTr("%1 to remove").arg(m))
                        return parts.length > 0 ? parts.join(" · ") : qsTr("Nothing selected")
                    }
                    color: Theme.textOnSurfaceVariant
                    font.pixelSize: Theme.fontSizeBody
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
                MButton {
                    text: qsTr("Clean Up…")
                    glyph: Theme.iconCodes.delete
                    variant: "outlined"
                    enabled: sdkManager.cmdlineToolsInstalled && sdkManager.installed.length > 0
                    onClicked: sdkCleaner.open()
                    SdkCleaner { id: sdkCleaner }
                }
                MButton {
                    text: qsTr("Clear")
                    variant: "text"
                    enabled: Object.keys(page.selected).length > 0
                    onClicked: page.selected = ({})
                }
                MButton {
                    text: qsTr("Remove Selected")
                    glyph: Theme.iconCodes.close
                    variant: "outlined"
                    danger: true
                    enabled: page.selectedPaths(false).length > 0
                    onClicked: {
                        const paths = page.selectedPaths(false)
                        AppState.confirm({
                            title: qsTr("Remove %1 package(s)?").arg(paths.length),
                            text: qsTr("They are deleted from the SDK folder. Projects or emulators that use them stop working until you install them again."),
                            details: paths,
                            confirmText: qsTr("Remove"),
                            danger: true,
                            onAccepted: () => { sdkManager.uninstallMany(paths); page.selected = ({}) }
                        })
                    }
                }
                MButton {
                    // Installing a package that has an update installs its newest revision.
                    readonly property int toInstall: page.selectedPaths(true).length
                    text: toInstall > 0 && page.selectedUpdates === toInstall ? qsTr("Update Selected")
                        : page.selectedUpdates > 0 ? qsTr("Install & Update")
                        : qsTr("Install Selected")
                    glyph: Theme.iconCodes.download
                    variant: "filled"
                    enabled: page.selectedPaths(true).length > 0
                    onClicked: {
                        const paths = page.selectedPaths(true)
                        let total = 0
                        for (const p of paths) total += page.downloadSizes[page.sizeKey(p)] || 0
                        AppState.confirm({
                            title: text + "?",
                            text: qsTr("%1 package(s) are downloaded into the SDK folder; installing accepts their licenses.").arg(paths.length)
                                  + (total > 0 ? " " + qsTr("Download: about %1.").arg(page.bytes(total)) : ""),
                            details: paths.map(p => {
                                const n = page.bytes(page.downloadSizes[page.sizeKey(p)] || 0)
                                return n ? p + "  ·  " + n : p
                            }),
                            confirmText: text,
                            glyph: Theme.iconCodes.download,
                            onAccepted: () => { sdkManager.installMany(paths); page.selected = ({}) }
                        })
                    }
                }
            }
        }
    }

    Dialog {
        id: siteDialog
        property int editIndex: -1
        function openFor(i) {
            editIndex = i
            const site = i >= 0 ? sdkManager.userSites[i] : { name: "", url: "" }
            siteName.text = site.name
            siteUrl.text = site.url
            open()
        }
        readonly property bool urlOk: /^https?:\/\/[^\s\/]+\/\S*$/.test(siteUrl.text.trim())
        modal: true
        anchors.centerIn: Overlay.overlay
        width: 520
        title: editIndex >= 0 ? qsTr("Edit Update Site") : qsTr("Add Update Site")
        standardButtons: Dialog.Save | Dialog.Cancel
        footer: MDialogButtons {}
        onOpened: standardButton(Dialog.Save).enabled = Qt.binding(() => siteDialog.urlOk)
        onAccepted: {
            const list = page.sitesCopy()
            const site = { name: siteName.text.trim(), url: siteUrl.text.trim(), enabled: true }
            if (editIndex >= 0) {
                site.enabled = list[editIndex].enabled
                list[editIndex] = site
            } else {
                list.push(site)
            }
            page.saveSites(list)
        }
        contentItem: ColumnLayout {
            spacing: 12
            MTextField {
                id: siteName
                label: qsTr("Name")
                placeholderText: qsTr("e.g. Company mirror")
                Layout.fillWidth: true
            }
            MTextField {
                id: siteUrl
                label: qsTr("URL")
                placeholderText: "https://example.com/android/repository2-3.xml"
                Layout.fillWidth: true
            }
            Text {
                visible: siteUrl.text !== "" && !siteDialog.urlOk
                text: qsTr("Enter a full http(s) URL to a repository XML file.")
                color: Theme.error
                font.pixelSize: Theme.fontSizeSmall
            }
        }
    }
}
