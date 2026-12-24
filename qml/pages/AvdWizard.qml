import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import Kryu

// "Add Device" wizard modelled on Android Studio's Device Manager:
// step 0 picks a hardware profile, step 1 configures image + settings.
// openEdit() reuses it for an existing AVD, filled from its config.ini.
Dialog {
    id: wiz

    signal importFrameRequested()

    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(1120, Overlay.overlay ? Overlay.overlay.width - 48 : 1120)
    height: Math.min(780, Overlay.overlay ? Overlay.overlay.height - 48 : 780)
    padding: 0
    title: editing ? qsTr("Edit Device") : qsTr("Add Device")

    property int step: 0

    // ---- Edit mode ----
    property string editName: ""      // AVD id; "" = creating
    readonly property bool editing: editName !== ""
    property var editCfg: ({})        // avdManager.avdConfig(editName)
    property var snapshots: []

    // ---- Step 0 state ----
    property string category: "phone"
    property bool showObsolete: false
    property string search: ""
    property var device: null

    readonly property var categories: [
        { id: "phone", label: qsTr("Phone") }, { id: "tablet", label: qsTr("Tablet") },
        { id: "wear", label: qsTr("Wear OS") }, { id: "desktop", label: qsTr("Desktop") },
        { id: "tv", label: qsTr("TV") }, { id: "car", label: qsTr("Automotive") },
        { id: "xr", label: qsTr("XR") }
    ]

    readonly property var deviceRows: avdManager.devices.filter(d =>
        d.category === category && (showObsolete || !d.obsolete)
        && (search === "" || d.name.toLowerCase().indexOf(search.toLowerCase()) >= 0))

    // ---- Step 1 state ----
    property int configTab: 0
    property string apiFilter: ""     // "" = newest compatible
    property string servicesFilter: "" // "" = all
    property bool showUnsupported: false
    property var image: null

    readonly property string hostArch: (systemInfo.info.arch || "").toString()
    function abiSupported(abi) {
        if (hostArch.indexOf("arm") >= 0 || hostArch.indexOf("aarch64") >= 0)
            return abi.startsWith("arm64")
        return abi === "x86_64" || abi === "x86"
    }

    // System image tag families per form factor.
    function tagFits(tag, cat) {
        const fam = /wear/.test(tag) ? "wear" : /tv/.test(tag) ? "tv"
                  : /automotive/.test(tag) ? "car" : /desktop/.test(tag) ? "desktop"
                  : /xr|glasses/.test(tag) ? "xr" : "phone"
        if (cat === "tablet") return fam === "phone"
        if (fam === "phone" && /_tablet$/.test(tag)) return false
        return fam === cat
    }

    readonly property var compatibleImages: !device ? [] : avdManager.imageCatalog.filter(i =>
        tagFits(i.tag, device.category) && i.apiNum >= (device.minApi || 0)
        && (showUnsupported || abiSupported(i.abi)))

    readonly property var apiLevels: {
        const seen = {}
        const out = []
        for (const i of compatibleImages.slice().sort((a, b) => b.apiNum - a.apiNum))
            if (!seen[i.api]) { seen[i.api] = true; out.push(i.api) }
        return out
    }
    readonly property string currentApi: apiFilter !== "" && apiLevels.indexOf(apiFilter) >= 0
                                         ? apiFilter : (installedApi() || apiLevels[0] || "")
    // Prefer the newest API that already has an installed image.
    function installedApi() {
        const inst = compatibleImages.filter(i => i.installed).sort((a, b) => b.apiNum - a.apiNum)
        return inst.length ? inst[0].api : ""
    }

    readonly property var servicesList: [...new Set(compatibleImages.filter(i => i.api === currentApi)
                                                    .map(i => i.services))]
    readonly property var imageRows: compatibleImages
        .filter(i => i.api === currentApi && (servicesFilter === "" || i.services === servicesFilter))
        .sort((a, b) => (b.installed - a.installed) || (/ps16k/.test(a.tag) - /ps16k/.test(b.tag)))

    // Studio stars the first image that matches the host and the device's Play support.
    function recommended(rows) {
        // Already-installed images win over a download.
        const want = device && device.play ? "Google Play Store" : "Google APIs"
        const ok = i => abiSupported(i.abi) && !/ps16k|atd/.test(i.tag)
        return rows.find(i => i.installed && i.services === want && ok(i))
            || rows.find(i => i.installed && ok(i))
            || rows.find(i => i.services === want && ok(i))
            || rows.find(i => abiSupported(i.abi)) || rows[0] || null
    }
    onImageRowsChanged: {
        // Editing keeps the AVD's image until another one is clicked.
        if (editing) return
        if (!image || !imageRows.some(i => i.path === image.path)) image = recommended(imageRows)
    }

    function apiLabel(api) {
        const base = api.split(".")[0]
        const ver = Theme.androidVersions[base]
        return ver ? qsTr("API %1 · Android %2").arg(api).arg(ver) : qsTr("API %1").arg(api)
    }

    readonly property var gpuValues: ["auto", "host", "swiftshader_indirect", "angle_indirect", "off"]
    readonly property var defaults: ({ cameraFront: "emulated", cameraBack: "virtualscene", netSpeed: "full",
                                       netLatency: "none", boot: "quick", keyboard: "yes", dataPartition: "6G",
                                       sdcard: "", cores: "4", gpuMode: "auto", ramSize: "2G", heapSize: "256" })

    // "6G" / "800M" / "2048" (MB) / "6442450944" (bytes) -> [number, unit index GB=0 MB=1].
    function sizeParts(v, bareUnit) {
        const m = /^(\d+)\s*([KMG]?)B?$/.exec(String(v || "").trim())
        if (!m) return null
        let mb = m[2] === "G" ? m[1] * 1024 : m[2] === "M" ? +m[1] : m[2] === "K" ? m[1] / 1024
               : bareUnit === "MB" ? +m[1] : m[1] / 1048576
        mb = Math.round(mb)
        return mb >= 1024 && mb % 1024 === 0 ? [mb / 1024, 0] : [mb, 1]
    }

    // Puts an avdConfig()-shaped object into the settings fields.
    function fill(c) {
        const pick = (list, v) => Math.max(0, list.indexOf(v))
        frontBox.currentIndex = /^webcam/.test(c.cameraFront) ? 2 : pick(["emulated", "none"], c.cameraFront)
        backBox.currentIndex = /^webcam/.test(c.cameraBack) ? 3 : pick(["virtualscene", "emulated", "none"], c.cameraBack)
        speedBox.currentIndex = pick(["full", "lte", "hsdpa", "umts", "edge", "gprs", "gsm"], c.netSpeed)
        latencyBox.currentIndex = pick(["none", "umts", "edge", "gprs"], c.netLatency)
        orientationBox.currentIndex = c.orientation === "landscape" ? 1 : 0
        bootBox.currentIndex = c.boot === "cold" ? 1 : c.boot === "snapshot" && snapshots.length ? 2 : 0
        snapBox.currentIndex = Math.max(0, snapshots.indexOf(c.snapshot))
        kbCheck.checked = c.keyboard !== "no"
        const st = sizeParts(c.dataPartition, "bytes") || [6, 0]
        storageField.text = st[0]; storageUnit.currentIndex = st[1]
        const sd = String(c.sdcard || "")
        sdBox.currentIndex = sd === "" ? 0 : /^\d+[MG]$/.test(sd) ? 1 : 2
        const sp = sizeParts(sd, "MB")
        sdField.text = sp ? sp[0] : 512
        sdUnit.currentIndex = sp && sp[1] === 0 ? 1 : 0
        sdPath.text = sdBox.currentIndex === 2 ? sd : ""
        coresBox.currentIndex = Math.min(coresBox.count - 1, Math.max(0, (parseInt(c.cores) || 4) - 1))
        gpuBox.currentIndex = pick(gpuValues, c.gpuMode)
        const ram = sizeParts(c.ramSize, "MB") || [2, 0]
        ramField.text = ram[0]; ramUnit.currentIndex = ram[1]
        heapField.text = parseInt(c.heapSize) || 256
        abiBox.currentIndex = Math.max(0, abiOptions.indexOf(c.preferredAbi || ""))
    }

    function openFresh() {
        editName = ""; editCfg = ({}); snapshots = []
        step = 0; configTab = 0; search = ""; device = null; image = null
        apiFilter = ""; servicesFilter = ""; showUnsupported = false
        fill(defaults)
        open()
    }

    function openEdit(name) {
        const c = avdManager.avdConfig(name)
        const avd = avdManager.avds.find(a => a.name === name) || {}
        editName = name; editCfg = c; snapshots = avdManager.avdSnapshots(name)
        step = 1; configTab = 0; search = ""; servicesFilter = ""
        // A profile Kryu doesn't list (custom hardware) stays as it is.
        device = { id: c.device, name: c.device || qsTr("Custom"), category: avd.type || "phone", minApi: 0, stub: true }
        category = device.category
        image = null
        apiFilter = ""
        matchEdit()
        nameField.text = c.displayName || name
        const skinIdx = frameOptions.findIndex(f => f.path === c.skin)
        skinBox.currentIndex = skinIdx >= 0 ? skinIdx : 0
        fill(c)
        open()
    }

    // The AVD's profile and image, once their lists are loaded (they may
    // still be loading when the editor opens). Never undoes a user's pick.
    function matchEdit() {
        if (!editing) return
        if (device && device.stub) {
            const real = avdManager.devices.find(d => d.id === editCfg.device)
            if (real) { device = real; category = real.category }
        }
        if (!image) {
            const img = avdManager.imageCatalog.find(i => i.path === editCfg.imagePath)
            if (img) {
                apiFilter = img.api
                showUnsupported = !abiSupported(img.abi)
                image = img
                abiBox.currentIndex = Math.max(0, abiOptions.indexOf(editCfg.preferredAbi || ""))
            }
        }
    }
    Connections {
        target: avdManager
        function onSystemImagesChanged() { wiz.matchEdit() }
        function onDevicesChanged() { wiz.matchEdit() }
    }

    function goConfigure() {
        if (editing) { step = 1; return } // a new profile keeps the AVD's other settings
        nameField.text = device.name
        const skinIdx = frameOptions.findIndex(f => f.name === device.skin)
        skinBox.currentIndex = skinIdx >= 0 ? skinIdx : 0
        orientationBox.currentIndex = device.category === "tv" || device.category === "car"
                                      || device.category === "desktop" ? 1 : 0
        step = 1
    }

    readonly property var frameOptions: [{ label: qsTr("No frame"), path: "", name: "" }]
                                        .concat(avdManager.skins)

    function finish() {
        const boot = ["quick", "cold", "snapshot"][bootBox.currentIndex]
        const cfg = {
            skin: frameOptions[skinBox.currentIndex].path,
            cameraFront: ["emulated", "none", "webcam0"][frontBox.currentIndex],
            cameraBack: ["virtualscene", "emulated", "none", "webcam0"][backBox.currentIndex],
            netSpeed: ["full", "lte", "hsdpa", "umts", "edge", "gprs", "gsm"][speedBox.currentIndex],
            netLatency: ["none", "umts", "edge", "gprs"][latencyBox.currentIndex],
            orientation: orientationBox.currentIndex === 0 ? "portrait" : "landscape",
            boot: boot,
            snapshot: boot === "snapshot" ? snapshots[snapBox.currentIndex] : "",
            dataPartition: storageField.text.trim() + (storageUnit.currentIndex === 0 ? "G" : "M"),
            cores: String(coresBox.currentIndex + 1),
            gpuMode: gpuValues[gpuBox.currentIndex],
            ramSize: String(parseInt(ramField.text) * (ramUnit.currentIndex === 0 ? 1024 : 1)),
            heapSize: heapField.text.trim(),
            keyboard: kbCheck.checked ? "yes" : "no"
        }
        cfg.preferredAbi = abiBox.currentIndex > 0 ? abiOptions[abiBox.currentIndex] : ""
        const sdcard = sdBox.currentIndex === 1 ? sdField.text.trim() + (sdUnit.currentIndex === 0 ? "M" : "G")
                     : sdBox.currentIndex === 2 ? sdPath.text.trim() : ""
        if (!editing) {
            avdManager.createVirtualDevice({ name: nameField.text.trim(), image: image.path,
                                             device: device.id, config: cfg, sdcard: sdcard })
            close()
            return
        }
        cfg.displayName = nameField.text.trim()
        if (sdcard !== (editCfg.sdcard || "")) cfg.sdcard = sdcard
        if (device.id !== editCfg.device && avdManager.devices.some(d => d.id === device.id)) cfg.device = device.id
        const name = editName
        if (image && image.path !== editCfg.imagePath) {
            cfg.image = image.path
            AppState.confirm({
                title: qsTr("Change the system image of '%1'?").arg(cfg.displayName),
                text: qsTr("Its data (apps, files, snapshots) is erased; it starts like a new device.")
                      + (image.installed ? "" : "\n" + qsTr("%1 is downloaded first.").arg(image.path)),
                confirmText: qsTr("Change and erase"),
                danger: true,
                onAccepted: () => { avdManager.updateAvdConfig(name, cfg); wiz.close() }
            })
            return
        }
        avdManager.updateAvdConfig(name, cfg)
        close()
    }

    readonly property bool canFinish: device !== null && image !== null && nameField.text.trim() !== ""
                                      && /^\d+$/.test(storageField.text.trim()) && /^\d+$/.test(ramField.text.trim())
                                      && /^\d+$/.test(heapField.text.trim())
                                      && (sdBox.currentIndex !== 1 || /^\d+$/.test(sdField.text.trim()))
                                      && (sdBox.currentIndex !== 2 || sdPath.text.trim() !== "")

    // "Optimal" lets the emulator pick; otherwise native or translated ABI.
    readonly property var abiOptions: [qsTr("Optimal")].concat(
        image ? [image.abi].concat(image.translatedAbis || []) : [])

    // ---------------------------------------------------------------
    component Label2: Text {
        color: Theme.textOnSurfaceVariant
        font.pixelSize: Theme.fontSizeBody
    }
    component Section: RowLayout {
        property string text
        Layout.fillWidth: true
        Layout.topMargin: 10
        spacing: 10
        Text { text: parent.text; color: Theme.textOnSurface; font.pixelSize: Theme.fontSizeBody; font.weight: Font.DemiBold }
        Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.outlineVariant }
    }
    component Field: RowLayout {
        property string label
        default property alias content: holder.data
        spacing: 12
        Layout.fillWidth: true
        Label2 { text: parent.label; Layout.preferredWidth: 170 }
        RowLayout { id: holder; spacing: 8 }
        Item { Layout.fillWidth: true }
    }
    component Combo: MComboBox {
        Layout.preferredWidth: 220
    }
    component InfoRow: RowLayout {
        property string k
        property string v
        visible: v !== ""
        Layout.fillWidth: true
        Label2 { text: parent.k; Layout.preferredWidth: 120; font.pixelSize: Theme.fontSizeSmall }
        Text {
            text: parent.v; color: Theme.textOnSurface; font.pixelSize: Theme.fontSizeSmall
            Layout.fillWidth: true; wrapMode: Text.WordWrap
        }
    }
    component Header: Text {
        color: Theme.textOnSurfaceVariant
        font.pixelSize: Theme.fontSizeSmall
        font.weight: Font.Medium
    }

    background: Rectangle { color: Theme.surface; radius: Theme.radiusLarge }
    header: Item { implicitHeight: 0 }

    contentItem: ColumnLayout {
        spacing: 0

        StackLayout {
            currentIndex: wiz.step
            Layout.fillWidth: true
            Layout.fillHeight: true

            // ================= Step 0: device profile =================
            RowLayout {
                spacing: 0
                ColumnLayout {
                    Layout.preferredWidth: 220
                    Layout.fillHeight: true
                    Layout.margins: 20
                    spacing: 6
                    Text {
                        text: qsTr("Form factor")
                        color: Theme.textOnSurface
                        font.pixelSize: 16
                        font.weight: Font.DemiBold
                        Layout.bottomMargin: 6
                    }
                    Repeater {
                        model: wiz.categories
                        delegate: MListItem {
                            required property var modelData
                            Layout.fillWidth: true
                            title: modelData.label
                            showDivider: false
                            glyph: Theme.deviceGlyph(modelData.id)
                            selected: wiz.category === modelData.id
                            onClicked: { wiz.category = modelData.id; wiz.device = null }
                        }
                    }
                    RowLayout {
                        Layout.topMargin: 12
                        spacing: 8
                        MCheckbox { checked: wiz.showObsolete; onToggled: wiz.showObsolete = !wiz.showObsolete }
                        Label2 { text: qsTr("Show obsolete profiles"); font.pixelSize: Theme.fontSizeSmall }
                    }
                    Item { Layout.fillHeight: true }
                }
                Rectangle { Layout.fillHeight: true; Layout.preferredWidth: 1; color: Theme.outlineVariant }
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.margins: 20
                    spacing: 10
                    MTextField {
                        placeholderText: qsTr("Search for a device by name")
                        Layout.fillWidth: true
                        onTextEdited: wiz.search = text
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        Layout.leftMargin: 44
                        Layout.rightMargin: 12
                        spacing: 0
                        Header { text: qsTr("Name"); Layout.fillWidth: true }
                        Header { text: qsTr("Play"); Layout.preferredWidth: 56 }
                        Header { text: qsTr("API"); Layout.preferredWidth: 64 }
                        Header { text: qsTr("Width"); Layout.preferredWidth: 72 }
                        Header { text: qsTr("Height"); Layout.preferredWidth: 72 }
                        Header { text: qsTr("Density"); Layout.preferredWidth: 80 }
                    }
                    ListView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        model: wiz.deviceRows
                        ScrollBar.vertical: ScrollBar {}
                        delegate: Rectangle {
                            required property var modelData
                            readonly property bool sel: wiz.device && wiz.device.id === modelData.id
                            width: ListView.view.width
                            height: 36
                            radius: Theme.radiusSmall
                            color: sel ? Theme.primaryContainer : rowHover.hovered ? Theme.surfaceContainerHigh : "transparent"
                            HoverHandler { id: rowHover }
                            TapHandler {
                                onTapped: wiz.device = modelData
                                onDoubleTapped: { wiz.device = modelData; wiz.goConfigure() }
                            }
                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 12
                                anchors.rightMargin: 12
                                spacing: 0
                                readonly property color fg: parent.sel ? Theme.textOnPrimaryContainer : Theme.textOnSurface
                                Text {
                                    text: Theme.deviceGlyph(modelData.category)
                                    font.family: Theme.iconFontFamily
                                    font.pixelSize: 18
                                    color: parent.fg
                                    Layout.preferredWidth: 32
                                }
                                Text { text: modelData.name; color: parent.fg; font.pixelSize: Theme.fontSizeBody; elide: Text.ElideRight; Layout.fillWidth: true }
                                Text {
                                    text: modelData.play ? Theme.iconCodes.play : ""
                                    font.family: Theme.iconFontFamily; font.pixelSize: 18
                                    color: parent.fg; Layout.preferredWidth: 56
                                }
                                Text { text: modelData.minApi ? modelData.minApi + "+" : ""; color: parent.fg; font.pixelSize: Theme.fontSizeBody; Layout.preferredWidth: 64 }
                                Text { text: modelData.width || ""; color: parent.fg; font.pixelSize: Theme.fontSizeBody; Layout.preferredWidth: 72 }
                                Text { text: modelData.height || ""; color: parent.fg; font.pixelSize: Theme.fontSizeBody; Layout.preferredWidth: 72 }
                                Text { text: modelData.density ? modelData.density + " dpi" : ""; color: parent.fg; font.pixelSize: Theme.fontSizeBody; Layout.preferredWidth: 80 }
                            }
                        }
                    }
                    Label2 {
                        visible: avdManager.devices.length === 0
                        text: qsTr("Loading device profiles… (needs command-line tools)")
                    }
                }
            }

            // ================= Step 1: configure =================
            RowLayout {
                spacing: 0
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.margins: 20
                    spacing: 12
                    Text {
                        text: wiz.editing ? qsTr("Edit virtual device") : qsTr("Configure virtual device")
                        color: Theme.textOnSurface
                        font.pixelSize: Theme.fontSizeTitle
                        font.weight: Font.DemiBold
                    }
                    MSegmented {
                        options: [qsTr("Device"), qsTr("Additional settings")]
                        currentIndex: wiz.configTab
                        onActivated: index => wiz.configTab = index
                    }

                    StackLayout {
                        currentIndex: wiz.configTab
                        Layout.fillWidth: true
                        Layout.fillHeight: true

                        // ---- Device tab ----
                        ColumnLayout {
                            spacing: 10
                            MTextField {
                                id: nameField
                                label: qsTr("Name")
                                Layout.preferredWidth: 320
                            }
                            Text {
                                text: qsTr("Select system image")
                                color: Theme.textOnSurface
                                font.pixelSize: 16
                                font.weight: Font.DemiBold
                                Layout.topMargin: 6
                            }
                            Label2 {
                                text: qsTr("Use the filters to find the system image you prefer. The combination of device profile and system image is only an approximation of the equivalent physical hardware.")
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                                font.pixelSize: Theme.fontSizeSmall
                            }
                            RowLayout {
                                spacing: 16
                                ColumnLayout {
                                    spacing: 4
                                    Label2 { text: qsTr("API"); font.pixelSize: Theme.fontSizeSmall }
                                    MComboBox {
                                        id: apiBox
                                        Layout.preferredWidth: 300
                                        model: wiz.apiLevels.map(a => wiz.apiLabel(a))
                                        // displayText, not currentIndex: model resets would break a binding.
                                        displayText: wiz.currentApi !== "" ? wiz.apiLabel(wiz.currentApi) : ""
                                        onActivated: index => { wiz.apiFilter = wiz.apiLevels[index]; wiz.servicesFilter = "" }
                                    }
                                }
                                ColumnLayout {
                                    spacing: 4
                                    Label2 { text: qsTr("Services"); font.pixelSize: Theme.fontSizeSmall }
                                    MComboBox {
                                        Layout.preferredWidth: 220
                                        model: [qsTr("All")].concat(wiz.servicesList)
                                        displayText: wiz.servicesFilter === "" ? qsTr("All") : wiz.servicesFilter
                                        onActivated: index => wiz.servicesFilter = index === 0 ? "" : wiz.servicesList[index - 1]
                                    }
                                }
                            }
                            Rectangle {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                radius: Theme.radiusMedium
                                color: Theme.surfaceContainer
                                ColumnLayout {
                                    anchors.fill: parent
                                    anchors.margins: 8
                                    spacing: 2
                                    RowLayout {
                                        Layout.fillWidth: true
                                        Layout.leftMargin: 64
                                        Layout.rightMargin: 12
                                        Header { text: qsTr("System Image"); Layout.fillWidth: true }
                                        Header { text: qsTr("ABI"); Layout.preferredWidth: 100 }
                                        Header { text: qsTr("API"); Layout.preferredWidth: 60 }
                                    }
                                    ListView {
                                        Layout.fillWidth: true
                                        Layout.fillHeight: true
                                        clip: true
                                        model: wiz.imageRows
                                        ScrollBar.vertical: ScrollBar {}
                                        delegate: Rectangle {
                                            required property var modelData
                                            readonly property bool sel: wiz.image && wiz.image.path === modelData.path
                                            width: ListView.view.width
                                            height: 34
                                            radius: Theme.radiusSmall
                                            color: sel ? Theme.primaryContainer : imgHover.hovered ? Theme.surfaceContainerHigh : "transparent"
                                            HoverHandler { id: imgHover }
                                            TapHandler { onTapped: wiz.image = modelData }
                                            RowLayout {
                                                anchors.fill: parent
                                                anchors.leftMargin: 8
                                                anchors.rightMargin: 12
                                                spacing: 6
                                                readonly property color fg: parent.sel ? Theme.textOnPrimaryContainer : Theme.textOnSurface
                                                Text {
                                                    text: (wiz.recommended(wiz.imageRows) || {}).path === modelData.path ? Theme.iconCodes.star : ""
                                                    font.family: Theme.iconFontFamily; font.pixelSize: 18
                                                    color: Theme.warning; Layout.preferredWidth: 22
                                                }
                                                Text {
                                                    text: modelData.installed ? Theme.iconCodes.checkCircle : Theme.iconCodes.download
                                                    font.family: Theme.iconFontFamily; font.pixelSize: 18
                                                    color: modelData.installed ? Theme.success : parent.fg
                                                    Layout.preferredWidth: 26
                                                }
                                                Text {
                                                    text: modelData.description || modelData.tag
                                                    color: parent.fg; font.pixelSize: Theme.fontSizeBody
                                                    elide: Text.ElideRight; Layout.fillWidth: true
                                                }
                                                Text { text: modelData.abi; color: parent.fg; font.pixelSize: Theme.fontSizeBody; Layout.preferredWidth: 100 }
                                                Text { text: modelData.api; color: parent.fg; font.pixelSize: Theme.fontSizeBody; Layout.preferredWidth: 60 }
                                            }
                                        }
                                    }
                                    Label2 {
                                        visible: wiz.imageRows.length === 0
                                        text: avdManager.imageCatalog.length === 0
                                              ? qsTr("Loading system images…") : qsTr("No compatible system image.")
                                        Layout.margins: 12
                                    }
                                }
                            }
                            RowLayout {
                                spacing: 8
                                MCheckbox { checked: wiz.showUnsupported; onToggled: wiz.showUnsupported = !wiz.showUnsupported }
                                Label2 { text: qsTr("Show unsupported system images"); font.pixelSize: Theme.fontSizeSmall }
                            }
                        }

                        // ---- Additional settings tab ----
                        ScrollView {
                            clip: true
                            contentWidth: availableWidth
                            rightPadding: ScrollBar.vertical.visible ? ScrollBar.vertical.width : 0 // Material bars overlay the content
                            ColumnLayout {
                                width: parent.width
                                spacing: 10
                                Field {
                                    label: qsTr("Device skin")
                                    MComboBox {
                                        id: skinBox
                                        Layout.preferredWidth: 260
                                        model: wiz.frameOptions
                                        textRole: "label"
                                    }
                                    MButton { text: qsTr("Import…"); variant: "outlined"; onClicked: wiz.importFrameRequested() }
                                }
                                Section { text: qsTr("Camera") }
                                Field {
                                    label: qsTr("Front")
                                    Combo { id: frontBox; model: [qsTr("Emulated"), qsTr("None"), qsTr("Webcam")] }
                                }
                                Field {
                                    label: qsTr("Rear")
                                    Combo { id: backBox; model: [qsTr("VirtualScene"), qsTr("Emulated"), qsTr("None"), qsTr("Webcam")] }
                                }
                                Section { text: qsTr("Network") }
                                Field {
                                    label: qsTr("Speed")
                                    Combo { id: speedBox; model: [qsTr("Full"), "LTE", "HSDPA", "UMTS", "EDGE", "GPRS", "GSM"] }
                                }
                                Field {
                                    label: qsTr("Latency")
                                    Combo { id: latencyBox; model: [qsTr("None"), "UMTS", "EDGE", "GPRS"] }
                                }
                                Section { text: qsTr("Startup") }
                                Field {
                                    label: qsTr("Orientation")
                                    Combo { id: orientationBox; model: [qsTr("Portrait"), qsTr("Landscape")] }
                                }
                                Field {
                                    label: qsTr("Default boot")
                                    Combo {
                                        id: bootBox
                                        model: [qsTr("Quick"), qsTr("Cold")].concat(wiz.snapshots.length ? [qsTr("From a snapshot")] : [])
                                    }
                                    Combo { id: snapBox; visible: bootBox.currentIndex === 2; model: wiz.snapshots }
                                }
                                // Off = no virtual key device: the emulator's own
                                // Power/Volume/Back buttons stop working.
                                RowLayout {
                                    spacing: 8
                                    MCheckbox { id: kbCheck; onToggled: checked = !checked }
                                    Label2 { text: qsTr("Enable keyboard input (also needed by the emulator's side buttons)"); font.pixelSize: Theme.fontSizeSmall }
                                }
                                Section { text: qsTr("Storage") }
                                Field {
                                    label: qsTr("Internal storage")
                                    MTextField { id: storageField; text: "6"; Layout.preferredWidth: 120; Layout.maximumWidth: 120 }
                                    MComboBox { id: storageUnit; model: ["GB", "MB"]; Layout.preferredWidth: 96 }
                                }
                                Field {
                                    label: qsTr("Expanded storage")
                                    MComboBox { id: sdBox; model: [qsTr("None"), qsTr("Custom"), qsTr("Existing image")]; Layout.preferredWidth: 170 }
                                }
                                Field {
                                    visible: sdBox.currentIndex === 1
                                    label: qsTr("SD card size")
                                    MTextField { id: sdField; text: "512"; Layout.preferredWidth: 120; Layout.maximumWidth: 120 }
                                    MComboBox { id: sdUnit; model: ["MB", "GB"]; Layout.preferredWidth: 96 }
                                }
                                Field {
                                    visible: sdBox.currentIndex === 2
                                    label: qsTr("SD card image")
                                    MTextField { id: sdPath; placeholderText: qsTr("/path/to/sdcard.img"); Layout.preferredWidth: 300; Layout.maximumWidth: 300 }
                                    MButton { text: qsTr("Browse…"); variant: "outlined"; onClicked: sdDialog.open() }
                                }
                                Section { text: qsTr("Emulated performance") }
                                Field {
                                    label: qsTr("CPU cores")
                                    Combo {
                                        id: coresBox
                                        model: Math.max(1, systemInfo.info.threads || 4)
                                        displayText: currentIndex + 1
                                        delegate: ItemDelegate { required property int index; text: index + 1; width: coresBox.width }
                                        currentIndex: Math.min(3, count - 1)
                                    }
                                }
                                Field {
                                    label: qsTr("Graphics acceleration")
                                    Combo { id: gpuBox; model: [qsTr("Automatic"), qsTr("Hardware"), qsTr("Software"), qsTr("Software (ANGLE)"), qsTr("Off")] }
                                }
                                Field {
                                    label: qsTr("RAM")
                                    MTextField { id: ramField; text: "2"; Layout.preferredWidth: 120; Layout.maximumWidth: 120 }
                                    MComboBox { id: ramUnit; model: ["GB", "MB"]; Layout.preferredWidth: 96 }
                                }
                                Field {
                                    label: qsTr("VM heap size")
                                    MTextField { id: heapField; text: "256"; Layout.preferredWidth: 120; Layout.maximumWidth: 120 }
                                    Label2 { text: "MB" }
                                }
                                Field {
                                    label: qsTr("Preferred ABI")
                                    Combo { id: abiBox; model: wiz.abiOptions }
                                }
                            }
                        }
                    }
                }

                // ---- Right info panel ----
                Rectangle { Layout.fillHeight: true; Layout.preferredWidth: 1; color: Theme.outlineVariant }
                ScrollView {
                    Layout.preferredWidth: 280
                    Layout.fillHeight: true
                    clip: true
                    contentWidth: availableWidth
                    rightPadding: ScrollBar.vertical.visible ? ScrollBar.vertical.width : 0 // Material bars overlay the content
                    ColumnLayout {
                        width: parent.width - 32
                        x: 16
                        spacing: 6
                        Text {
                            text: wiz.device ? wiz.device.name : ""
                            color: Theme.textOnSurface
                            font.pixelSize: 18
                            font.weight: Font.DemiBold
                            Layout.topMargin: 20
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                        }
                        // Device outline with resolution and diagonal, scaled to fit.
                        Item {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 230
                            readonly property real w: wiz.device ? (wiz.device.width || 1) : 1
                            readonly property real h: wiz.device ? (wiz.device.height || 1) : 1
                            readonly property real k: Math.min(150 / w, 190 / h)
                            Rectangle {
                                id: outline
                                anchors.centerIn: parent
                                anchors.verticalCenterOffset: 8
                                width: parent.w * parent.k
                                height: parent.h * parent.k
                                radius: wiz.device && wiz.device.category === "wear" ? width / 2 : 14
                                color: "transparent"
                                border.color: Theme.textOnSurfaceVariant
                                border.width: 1.5
                                Text {
                                    anchors.centerIn: parent
                                    text: wiz.device && wiz.device.diagonal ? wiz.device.diagonal.toFixed(1) + "\u2033" : ""
                                    color: Theme.textOnSurface
                                    font.pixelSize: 18
                                }
                            }
                            Text {
                                anchors.bottom: outline.top
                                anchors.bottomMargin: 4
                                anchors.horizontalCenter: outline.horizontalCenter
                                text: wiz.device ? (wiz.device.width || "?") + " px" : ""
                                color: Theme.textOnSurfaceVariant
                                font.pixelSize: Theme.fontSizeSmall
                            }
                            Text {
                                // Rotated around its centre: its visual width is its height.
                                anchors.right: outline.left
                                anchors.rightMargin: 4 - (implicitWidth - implicitHeight) / 2
                                anchors.verticalCenter: outline.verticalCenter
                                rotation: -90
                                text: wiz.device ? (wiz.device.height || "?") + " px" : ""
                                color: Theme.textOnSurfaceVariant
                                font.pixelSize: Theme.fontSizeSmall
                            }
                        }
                        Rectangle {
                            visible: wiz.image !== null && !wiz.image.installed
                            Layout.fillWidth: true
                            Layout.preferredHeight: dlText.implicitHeight + 20
                            radius: Theme.radiusSmall
                            color: Theme.primaryContainer
                            RowLayout {
                                anchors.fill: parent
                                anchors.margins: 10
                                spacing: 8
                                Text { text: Theme.iconCodes.download; font.family: Theme.iconFontFamily; font.pixelSize: 18; color: Theme.textOnPrimaryContainer }
                                Text {
                                    id: dlText
                                    text: qsTr("The system image will be downloaded first")
                                    color: Theme.textOnPrimaryContainer
                                    font.pixelSize: Theme.fontSizeSmall
                                    wrapMode: Text.WordWrap
                                    Layout.fillWidth: true
                                }
                            }
                        }
                        Text { text: qsTr("Device"); color: Theme.textOnSurface; font.weight: Font.DemiBold; Layout.topMargin: 8 }
                        InfoRow { k: qsTr("OEM"); v: wiz.device ? (wiz.device.oem || "") : "" }
                        InfoRow { k: qsTr("Supported API"); v: wiz.device && wiz.device.minApi ? wiz.device.minApi + "+" : "" }
                        InfoRow { k: qsTr("RAM"); v: wiz.device && wiz.device.ram ? Math.round(wiz.device.ram / 1024) + " GB" : "" }
                        Text { visible: wiz.image !== null; text: qsTr("System Image"); color: Theme.textOnSurface; font.weight: Font.DemiBold; Layout.topMargin: 8 }
                        InfoRow { k: qsTr("API level"); v: wiz.image ? wiz.image.api : "" }
                        InfoRow { k: qsTr("Services"); v: wiz.image ? wiz.image.services : "" }
                        InfoRow { k: qsTr("ABI"); v: wiz.image ? wiz.image.abi : "" }
                        InfoRow { k: qsTr("Translated ABI"); v: wiz.image && wiz.image.translatedAbis ? wiz.image.translatedAbis.join(", ") : "" }
                        Text { text: qsTr("Screen"); color: Theme.textOnSurface; font.weight: Font.DemiBold; Layout.topMargin: 8 }
                        InfoRow { k: qsTr("Resolution"); v: wiz.device && wiz.device.width ? wiz.device.width + " × " + wiz.device.height : "" }
                        InfoRow { k: qsTr("Density"); v: wiz.device && wiz.device.density ? wiz.device.density + " dpi" : "" }
                        Item { Layout.preferredHeight: 16 }
                    }
                }
            }
        }

        // ---- Footer ----
        Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.outlineVariant }
        RowLayout {
            Layout.fillWidth: true
            Layout.margins: 14
            spacing: 8
            Label2 {
                visible: wiz.step === 0
                text: wiz.deviceRows.length + qsTr(" profiles")
                font.pixelSize: Theme.fontSizeSmall
            }
            Item { Layout.fillWidth: true }
            MButton { text: qsTr("Cancel"); variant: "text"; onClicked: wiz.close() }
            MButton { text: qsTr("Previous"); variant: "outlined"; enabled: wiz.step > 0; onClicked: wiz.step = 0 }
            MButton {
                visible: wiz.step === 0
                text: qsTr("Next")
                enabled: wiz.device !== null
                onClicked: wiz.goConfigure()
            }
            MButton {
                visible: wiz.step === 1
                text: wiz.editing ? qsTr("Save") : qsTr("Finish")
                enabled: wiz.canFinish && !avdManager.busy
                onClicked: wiz.finish()
            }
        }
    }

    MFileDialog {
        id: sdDialog
        title: qsTr("Choose an SD card image")
        nameFilters: [qsTr("Disk images (*.img *.iso)"), qsTr("All files (*)")]
        onAccepted: sdPath.text = appSettings.toLocalPath(selectedFile)
    }
}
