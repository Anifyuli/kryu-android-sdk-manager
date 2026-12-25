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
    // Closing the main window while a device is popped out only hides it:
    // the pop-out stays, and "Back to Kryu" (or starting Kryu again, which
    // brings this one forward) shows it again. Otherwise Kryu quits.
    // While Kryu downloads or installs, closing it only hides it: the work
    // goes on, the tray icon brings it back, and Kryu quits when it's done.
    onClosing: close => {
        if (AppState.popOutOpen) {
            close.accepted = false
            window.hide()
        } else if (window.working) {
            close.accepted = false
            window.hide()
            window.inBackground = true
            tray.notify(qsTr("Kryu keeps working in the background"),
                        qsTr("It quits by itself when the downloads are done. Its tray icon opens it again."))
        } else {
            Qt.quit()
        }
    }

    // ---- Downloads and installs in the background ----
    readonly property bool working: (sdkManager.taskTitle !== "" && sdkManager.taskTitle !== qsTr("Loading the package list"))
                                    || sdkManager.queuedTasks > 0 || sdkManager.downloadProgress >= 0
                                    || toolDetector.installing !== "" || toolDetector.queuedInstalls > 0
    property bool inBackground: false // closed while working
    onWorkingChanged: {
        if (working)
            return
        trayLinger.restart() // a last notification can still be clicked
        if (inBackground && !AppState.popOutOpen && !window.visible)
            backgroundQuit.start()
    }
    // Long enough for the last notification to show (Windows drops it with the icon).
    Timer { id: backgroundQuit; interval: 8000; onTriggered: if (!window.visible && !window.working) Qt.quit() }
    Timer { id: trayLinger; interval: 10000 }
    Binding { target: tray; property: "visible"; value: window.working || window.inBackground || trayLinger.running }
    Binding {
        target: tray
        property: "status"
        value: taskPanel.title === "" ? []
             : [taskPanel.title + (taskPanel.progress >= 0 ? " · " + taskPanel.progress + "%" : "")]
               .concat(taskPanel.queued > 0 ? [qsTr("%1 more queued").arg(taskPanel.queued)] : [])
    }
    Binding {
        target: tray
        property: "toolTip"
        value: taskPanel.title === "" ? "Kryu"
             : "Kryu: " + taskPanel.title + (taskPanel.progress >= 0 ? " (" + taskPanel.progress + "%)" : "")
    }
    function showFromTray() {
        backgroundQuit.stop()
        window.inBackground = false
        window.show()
        window.raise()
        window.requestActivate()
    }
    Connections {
        target: tray
        function onOpenRequested() { window.showFromTray() }
        function onQuitRequested() { Qt.quit() }
    }
    // Finished work, told on the desktop when Kryu isn't the window in front.
    function taskEnded(title, ok) {
        if (window.active)
            return
        tray.notify(ok ? qsTr("Done: %1").arg(title) : qsTr("Failed: %1").arg(title),
                    ok ? "" : qsTr("Logs in Kryu has the details."), !ok)
    }
    Connections {
        target: sdkManager
        function onTaskFinished(title, ok) { window.taskEnded(title, ok) }
    }
    // And on the way: when a download starts, then at 50% and 90%.
    property string milestoneTask: ""
    property int milestoneStep: 0 // 0 started, 1 past 50%, 2 past 90%
    function checkMilestones() {
        const t = taskPanel.title, p = taskPanel.progress
        if (t === "" || !(taskPanel.sdkTask || toolDetector.installing !== "")) {
            milestoneTask = ""
            return
        }
        if (t !== milestoneTask) {
            milestoneTask = t
            milestoneStep = 0
            if (!window.active)
                tray.notify(qsTr("Started: %1").arg(t), "")
        }
        const step = p >= 90 ? 2 : p >= 50 ? 1 : 0
        if (step > milestoneStep) {
            milestoneStep = step
            if (!window.active)
                tray.notify(t, qsTr("%1% done").arg(step === 2 ? 90 : 50))
        }
    }
    Connections {
        target: taskPanel
        function onTitleChanged() { window.checkMilestones() }
        function onProgressChanged() { window.checkMilestones() }
    }
    Connections {
        target: toolDetector
        function onInstallFinished(tool, ok) {
            window.taskEnded(ok ? qsTr("Installed %1").arg(tool) : qsTr("Installing %1").arg(tool), ok)
        }
    }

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
    }
    property bool navCollapsed: false
    property bool starterSeen: false

    // Release builds look for a new version at start and offer it once per
    // run, unless that version was skipped or reminders are off; Settings ›
    // About opens the same dialog any time.
    property bool updateOffered: false
    Connections {
        target: updater
        function onChanged() {
            if (updater.shouldOffer && !window.updateOffered) {
                window.updateOffered = true
                updateDialog.open()
            }
        }
    }
    UpdateDialog { id: updateDialog }

    // The AVD wizard has closed by the time avdmanager fails: say why here,
    // with the way out (Settings for Java, else Logs for its output).
    Connections {
        target: avdManager
        function onCreateFailed(name, why, javaProblem) {
            AppState.confirm({
                title: qsTr("Could not create %1").arg(name),
                text: why,
                // Not destructive: the usual button, a warning icon.
                confirmText: javaProblem ? qsTr("Open Settings") : qsTr("Open Logs"),
                glyph: Theme.iconCodes.warningIcon,
                onAccepted: () => AppState.currentPage = javaProblem ? 7 : 6
            })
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
                enter.restart()
            } else if (!keep && active) {
                idle.restart()
            }
        }
        // A page comes in with a short fade and rise, not a hard cut.
        transform: Translate { id: rise }
        ParallelAnimation {
            id: enter
            NumberAnimation { target: lazy; property: "opacity"; from: 0; to: 1; duration: 180; easing.type: Easing.OutCubic }
            NumberAnimation { target: rise; property: "y"; from: 10; to: 0; duration: 220; easing.type: Easing.OutCubic }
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
        function onUpdateRequested(version) { updateDialog.open() }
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
        id: taskPanel
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.rightMargin: 20
        // The SDK Packages page has a selection bar along the bottom.
        anchors.bottomMargin: AppState.currentPage === 1 ? 96 : 20
        Behavior on anchors.bottomMargin { NumberAnimation { duration: 160 } }
        z: 10
    }
}
