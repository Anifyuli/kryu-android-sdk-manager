import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtCore
import Kryu


ApplicationWindow {
    id: window

    width: 1280
    height: 800
    minimumWidth: 1024
    minimumHeight: 640
    visible: true
    title: "Kryu: SDK Manager for Android"
    color: Theme.background

    // Material style draws ComboBox, Dialog, menus and popups from these, not
    // from the palette: without them they stay Light (dark text) in dark mode.
    Material.theme: Theme.darkMode ? Material.Dark : Material.Light
    Material.accent: Theme.primary
    Material.primary: Theme.primary
    Material.foreground: Theme.textOnSurface
    Material.background: Theme.surfaceContainer
    Material.roundedScale: Material.MediumScale

    // Keep native controls (dialogs, combos, checkboxes) in sync with the theme.
    palette.window: Theme.background
    palette.windowText: Theme.textOnSurface
    palette.base: Theme.surface
    palette.alternateBase: Theme.surfaceContainer
    palette.text: Theme.textOnSurface
    palette.buttonText: Theme.textOnSurface
    palette.placeholderText: Theme.textOnSurfaceVariant
    palette.button: Theme.surfaceContainerHigh
    palette.highlight: Theme.primary
    palette.highlightedText: Theme.textOnPrimary
    palette.link: Theme.primaryText
    palette.linkVisited: Theme.primaryText
    palette.mid: Theme.outline
    palette.midlight: Theme.outlineVariant
    palette.dark: Theme.outline
    palette.light: Theme.surfaceContainerHigh
    palette.shadow: Theme.surfaceVariant

    function applyTheme() {
        // systemDarkMode is computed in C++ (main.cpp) from the real application
        // palette before we override it — reading window.palette here would be
        // circular because palette.* is bound to Theme.* below.
        let sysDark = (typeof systemDarkMode !== "undefined") ? !!systemDarkMode : false
        const scheme = Qt.styleHints.colorScheme
        // Qt 6 exposes Qt.ColorScheme.Dark/Light; also accept legacy Qt.Dark/Light.
        const darkEnum = (Qt.ColorScheme && Qt.ColorScheme.Dark !== undefined) ? Qt.ColorScheme.Dark : Qt.Dark
        const lightEnum = (Qt.ColorScheme && Qt.ColorScheme.Light !== undefined) ? Qt.ColorScheme.Light : Qt.Light
        if (scheme === darkEnum || scheme === Qt.Dark)
            sysDark = true
        else if (scheme === lightEnum || scheme === Qt.Light)
            sysDark = false
        // Unknown scheme: keep the C++ palette-luminance result.

        if (appSettings.theme === "dark")
            Theme.darkMode = true
        else if (appSettings.theme === "light")
            Theme.darkMode = false
        else
            Theme.darkMode = sysDark

        // Accent follows the OS accent color injected from C++ (the real
        // palette highlight before our overrides).
        const accent = (typeof systemAccent !== "undefined") ? systemAccent
                                                          : window.palette.highlight
        if (accent && accent.r !== undefined)
            Theme.accent = accent
    }

    Component.onCompleted: {
        applyTheme()
        // Qt sets palette/scheme slightly after construction on some platforms.
        Qt.callLater(window.applyTheme)
        Qt.callLater(window.maybeOfferStarter)
        if (updater.supported)
            updater.check()
    }

    Connections {
        target: appSettings
        function onThemeChanged() { window.applyTheme() }
    }
    Connections {
        target: Qt.styleHints
        function onColorSchemeChanged() { window.applyTheme() }
    }


    readonly property bool anyBusy: commandRunner.busy || avdManager.busy

    readonly property var navItems: [
        { "glyph": Theme.iconCodes.dashboard, "label": qsTr("Dashboard"), "page": 0 },
        { "glyph": Theme.iconCodes.inventory, "label": qsTr("SDK Packages"), "page": 1 },
        { "glyph": Theme.iconCodes.android, "label": qsTr("Emulators"), "page": 2 },
        { "glyph": Theme.iconCodes.devices, "label": qsTr("Devices"), "page": 3 },
        { "glyph": Theme.iconCodes.terminal, "label": qsTr("Environment"), "page": 4 },
        { "glyph": Theme.iconCodes.build, "label": qsTr("Tools"), "page": 5 },
        { "glyph": Theme.iconCodes.listAlt, "label": qsTr("Logs"), "page": 6 },
        { "glyph": Theme.iconCodes.settings, "label": qsTr("Settings"), "page": 7 }
    ]

    // Sidebar folded to an icon rail (remembered between runs).
    Settings {
        category: "ui"
        property alias navCollapsed: window.navCollapsed
        property alias starterSeen: window.starterSeen
        property alias updateOffered: window.updateOffered
    }
    property bool navCollapsed: false
    property bool starterSeen: false
    property string updateOffered: "" // version already offered at startup

    // Release builds look for a new version at start and offer it once per
    // version (install on Windows/macOS, a notice on Linux); also in Settings › About.
    Connections {
        target: updater
        function onChanged() {
            if (updater.state === "available" && updater.latestVersion !== window.updateOffered) {
                window.updateOffered = updater.latestVersion
                AppState.confirmUpdate(updater.latestVersion)
            }
        }
    }

    // Pages are built on first visit. Dashboard, SDK Packages (selection,
    // search) and Devices (live mirroring, console) then stay; the others are
    // let go a minute after you leave them, and the memory goes back to the
    // system. Coming back rebuilds them in a blink.
    component LazyPage: Loader {
        id: lazy
        required property int page
        property bool keep: false
        readonly property bool current: AppState.currentPage === page
        active: false
        Component.onCompleted: active = current
        onCurrentChanged: {
            if (current) {
                idle.stop()
                active = true
            } else if (!keep && active) {
                idle.restart()
            }
        }
        Timer {
            id: idle
            interval: 60000
            onTriggered: { lazy.active = false; trimTimer.restart() }
        }
    }
    Timer {
        id: trimTimer
        interval: 1000 // after the page is deleted
        onTriggered: { gc(); systemInfo.releaseMemory() }
    }

    // Made when first needed: usually never after the first run, so the
    // package-list bindings inside it don't rerun on every refresh.
    property StarterPack starterPack: null
    function starter() {
        if (!starterPack)
            starterPack = starterKind.createObject(window, { parent: Overlay.overlay })
        return starterPack
    }
    Component { id: starterKind; StarterPack {} }
    Connections {
        target: AppState
        function onOpenStarterPack() { window.starter().open() }
        function onUpdateRequested(version) {
            if (!updater.canInstall) { // Linux: the package manager updates
                AppState.confirm({
                    title: qsTr("Kryu %1 is out").arg(version),
                    text: qsTr("Update it the way you installed it:"),
                    details: ["Fedora/EPEL:  sudo dnf upgrade kryu-android-sdk-manager",
                              "openSUSE:     sudo zypper update kryu-android-sdk-manager",
                              "Debian/Ubuntu: sudo apt update && sudo apt upgrade"],
                    confirmText: qsTr("What's new"),
                    glyph: Theme.iconCodes.download,
                    onAccepted: () => Qt.openUrlExternally(updater.releaseUrl)
                })
                return
            }
            AppState.confirm({
                title: qsTr("Update to Kryu %1?").arg(version),
                text: qsTr("Kryu downloads the new version from GitHub Releases, closes, installs it and starts again."),
                details: [Qt.platform.os === "windows" ? qsTr("Windows may ask for administrator rights.")
                          : qsTr("The old app is moved to the Trash.")],
                confirmText: qsTr("Update now"),
                glyph: Theme.iconCodes.download,
                onAccepted: () => updater.install()
            })
        }
        function onConfirmRequested(opts) {
            confirmDialog.heading = opts.title || ""
            confirmDialog.text = opts.text || ""
            confirmDialog.details = opts.details || []
            confirmDialog.confirmText = opts.confirmText || qsTr("Continue")
            confirmDialog.danger = !!opts.danger
            confirmDialog.glyph = opts.glyph || (opts.danger ? Theme.iconCodes.delete : Theme.iconCodes.warningIcon)
            confirmDialog.onConfirm = opts.onAccepted || null
            confirmDialog.open()
        }
    }
    MConfirmDialog { id: confirmDialog }
    // No SDK yet (no command-line tools): open the Starter Pack at every
    // start until one is set up. Otherwise offer it once, on the first run,
    // when something essential (platform-tools, a platform, …) is missing.
    function maybeOfferStarter() {
        if (starterPack && starterPack.opened)
            return
        if (!sdkManager.cmdlineToolsInstalled) {
            starter().open()
            return
        }
        if (starterSeen)
            return
        if (!starter().listed)
            return // wait for the package list
        starterSeen = true
        if (starterPack.missing.some(i => i.key !== "image"))
            starterPack.open()
    }
    Connections {
        target: sdkManager
        function onPackagesChanged() { window.maybeOfferStarter() }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

    RowLayout {
        Layout.fillWidth: true
        Layout.fillHeight: true
        spacing: 0

        // ---------------- Side navigation ----------------
        Rectangle {
            Layout.fillHeight: true
            Layout.preferredWidth: window.navCollapsed ? 72 : 248
            Behavior on Layout.preferredWidth { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }
            color: Theme.surfaceContainer
            clip: true

            Rectangle {
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                width: 1
                color: Theme.outlineVariant
            }

            ColumnLayout {
                anchors.fill: parent
                anchors.leftMargin: window.navCollapsed ? 10 : 14
                anchors.rightMargin: window.navCollapsed ? 11 : 15 // + 1px border
                anchors.topMargin: 20
                anchors.bottomMargin: 14
                spacing: 6

                // Fold toggle + app identity
                RowLayout {
                    Layout.leftMargin: window.navCollapsed ? 0 : 2
                    Layout.bottomMargin: 14
                    spacing: 8
                    MButton {
                        glyph: window.navCollapsed ? Theme.iconCodes.menu : Theme.iconCodes.menuOpen
                        variant: "text"
                        muted: true
                        horizontalPadding: 0
                        implicitWidth: 40
                        implicitHeight: 40
                        Layout.alignment: window.navCollapsed ? Qt.AlignHCenter : Qt.AlignLeft
                        Layout.fillWidth: window.navCollapsed
                        onClicked: window.navCollapsed = !window.navCollapsed
                        MToolTip {
                            visible: parent.hovered
                            text: window.navCollapsed ? qsTr("Show sidebar") : qsTr("Collapse sidebar to icons")
                        }
                    }
                    ColumnLayout {
                        visible: !window.navCollapsed
                        spacing: 0
                        Text {
                            text: "Kryu"
                            color: Theme.textOnSurface
                            font.pixelSize: 17
                            font.weight: Font.DemiBold
                        }
                        Text {
                            text: qsTr("SDK Manager for Android")
                            color: Theme.textOnSurfaceVariant
                            font.pixelSize: 11
                        }
                    }
                }

                ListView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: 4
                    interactive: contentHeight > height
                    model: window.navItems

                    delegate: MListItem {
                        id: navItem
                        required property var modelData
                        required property int index

                        width: ListView.view.width
                        minimumHeight: 46
                        glyph: modelData.glyph
                        title: window.navCollapsed ? "" : modelData.label
                        // MListItem's children go to its trailing slot, so
                        // anchor the tooltip to the row itself.
                        MToolTip {
                            parent: navItem
                            visible: window.navCollapsed && navItem.hovered
                            text: navItem.modelData.label
                        }
                        selected: AppState.currentPage === modelData.page
                        showDivider: false
                        onClicked: AppState.currentPage = modelData.page
                    }
                }

                // SDK status: a dot (with a tooltip) in the rail, the dot and a
                // label in the drawer.
                Item {
                    id: sdkStatus
                    Layout.fillWidth: true
                    Layout.preferredHeight: 40
                    readonly property bool ready: sdkManager.cmdlineToolsInstalled
                    HoverHandler { id: statusHover }
                    MToolTip {
                        visible: statusHover.hovered
                        text: (sdkStatus.ready ? qsTr("SDK ready") : qsTr("Tools missing"))
                              + (sdkManager.sdkPath ? " · " + sdkManager.sdkPath : "")
                              + (window.anyBusy ? " · " + qsTr("Working…") : "")
                    }
                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: window.navCollapsed ? (sdkStatus.width - 8) / 2 : 16
                        spacing: 10
                        Rectangle {
                            id: statusDot
                            Layout.alignment: Qt.AlignVCenter
                            Layout.preferredWidth: 8
                            Layout.preferredHeight: 8
                            radius: 4
                            color: sdkStatus.ready ? Theme.success : Theme.warning
                            SequentialAnimation on opacity {
                                running: window.anyBusy
                                loops: Animation.Infinite
                                onRunningChanged: if (!running) statusDot.opacity = 1
                                NumberAnimation { to: 0.3; duration: 500 }
                                NumberAnimation { to: 1; duration: 500 }
                            }
                        }
                        ColumnLayout {
                            visible: !window.navCollapsed
                            spacing: 0
                            Layout.fillWidth: true
                            Text {
                                text: window.anyBusy ? qsTr("Working…")
                                      : sdkStatus.ready ? qsTr("SDK ready") : qsTr("Tools missing")
                                color: window.anyBusy ? Theme.primaryText : Theme.textOnSurfaceVariant
                                font.pixelSize: Theme.fontSizeSmall
                            }
                            Text {
                                text: "v" + Qt.application.version
                                color: Theme.textOnSurfaceVariant
                                opacity: 0.7
                                font.pixelSize: 11
                            }
                        }
                    }
                }
            }
        }

        // ---------------- Content ----------------
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            // Busy indicator
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: window.anyBusy ? 3 : 0
                color: "transparent"
                clip: true
                Behavior on Layout.preferredHeight { NumberAnimation { duration: 120 } }

                Rectangle {
                    id: busyBar
                    width: 140
                    height: parent.height
                    radius: height / 2
                    color: Theme.primary

                    SequentialAnimation on x {
                        loops: Animation.Infinite
                        running: window.anyBusy
                        NumberAnimation {
                            from: -busyBar.width
                            to: busyBar.parent.width
                            duration: 1100
                            easing.type: Easing.InOutQuad
                        }
                    }
                }
            }

            // Poll adb devices on Emulators (running state) and Devices.
            Binding { target: adbManager; property: "active"; value: AppState.currentPage === 2 || AppState.currentPage === 3 }
            StackLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                currentIndex: AppState.currentPage

                // Pages are built when first opened, then kept: unvisited
                // ones cost no memory.
                LazyPage { page: 0; keep: true; sourceComponent: Component { DashboardPage {} } }
                LazyPage { page: 1; keep: true; sourceComponent: Component { SdkPackagesPage {} } }
                LazyPage { page: 2; sourceComponent: Component { AvdPage {} } }
                LazyPage { page: 3; keep: true; sourceComponent: Component { DevicesPage {} } }
                LazyPage { page: 4; sourceComponent: Component { EnvironmentPage {} } }
                LazyPage { page: 5; sourceComponent: Component { ToolsPage {} } }
                LazyPage { page: 6; sourceComponent: Component { LogsPage {} } }
                LazyPage { page: 7; sourceComponent: Component { SettingsPage {} } }
            }
        }
    }

    }

    // Running work, in the bottom-right corner above the pages.
    TaskPanel {
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.rightMargin: 20
        // The SDK Packages page has a selection bar along the bottom.
        anchors.bottomMargin: AppState.currentPage === 1 ? 96 : 20
        Behavior on anchors.bottomMargin { NumberAnimation { duration: 160 } }
        z: 10
    }
}
