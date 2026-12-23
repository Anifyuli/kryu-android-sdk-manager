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
    palette.link: Theme.primary
    palette.linkVisited: Theme.primary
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
    }
    property bool navCollapsed: false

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
                        ToolTip.visible: hovered
                        ToolTip.text: window.navCollapsed ? qsTr("Show sidebar") : qsTr("Collapse sidebar to icons")
                        onClicked: window.navCollapsed = !window.navCollapsed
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
                        required property var modelData
                        required property int index

                        width: ListView.view.width
                        minimumHeight: 46
                        glyph: modelData.glyph
                        title: window.navCollapsed ? "" : modelData.label
                        ToolTip.visible: window.navCollapsed && hovered
                        ToolTip.text: modelData.label
                        selected: AppState.currentPage === modelData.page
                        showDivider: false
                        onClicked: AppState.currentPage = modelData.page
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

                DashboardPage {}
                SdkPackagesPage {}
                AvdPage {}
                DevicesPage {}
                EnvironmentPage {}
                ToolsPage {}
                LogsPage {}
                SettingsPage {}
            }
        }
    }

        // Status bar spans the whole window: its top line meets the
        // sidebar's right border instead of stopping short of it.
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 30
            color: Theme.surfaceContainer

            Rectangle {
                anchors.top: parent.top
                width: parent.width
                height: 1
                color: Theme.outlineVariant
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 16
                anchors.rightMargin: 16
                spacing: 14

                Rectangle {
                    Layout.preferredWidth: 8
                    Layout.preferredHeight: 8
                    radius: 4
                    color: sdkManager.cmdlineToolsInstalled ? Theme.success : Theme.warning
                }
                Text {
                    text: sdkManager.cmdlineToolsInstalled ? qsTr("SDK ready") : qsTr("Tools missing")
                    color: Theme.textOnSurfaceVariant
                    font.pixelSize: Theme.fontSizeSmall
                }
                Text {
                    text: sdkManager.sdkPath
                    color: Theme.textOnSurfaceVariant
                    font.family: Theme.monoFamily
                    font.pixelSize: Theme.fontSizeSmall
                    elide: Text.ElideMiddle
                    Layout.fillWidth: true
                }
                Text {
                    visible: window.anyBusy
                    text: qsTr("Working…")
                    color: Theme.primary
                    font.pixelSize: Theme.fontSizeSmall
                }
                Text {
                    text: "v" + Qt.application.version
                    color: Theme.textOnSurfaceVariant
                    font.pixelSize: Theme.fontSizeSmall
                }
            }
        }
    }
}
