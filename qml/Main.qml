import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Kryu


ApplicationWindow {
    id: window

    width: 1280
    height: 800
    minimumWidth: 1024
    minimumHeight: 640
    visible: true
    title: qsTr("Kryu — Android SDK Manager")
    color: Theme.background

    // Keep native controls (dialogs, combos, checkboxes) in sync with the theme.
    palette.window: Theme.background
    palette.windowText: Theme.onSurface
    palette.base: Theme.surface
    palette.alternateBase: Theme.surfaceContainer
    palette.text: Theme.onSurface
    palette.button: Theme.surfaceContainerHigh
    palette.buttonText: Theme.onSurface
    palette.highlight: Theme.primary
    palette.highlightedText: Theme.onPrimary
    palette.placeholderText: Theme.onSurfaceVariant
    palette.link: Theme.primary
    palette.linkVisited: Theme.primary
    palette.mid: Theme.outline
    palette.midlight: Theme.outlineVariant
    palette.dark: Theme.outline
    palette.light: Theme.surfaceContainerHigh
    palette.shadow: Theme.surfaceVariant

    function applyTheme() {
        const sysDark = typeof systemDarkMode !== "undefined" ? systemDarkMode
                            : (Qt.styleHints.colorScheme === Qt.Dark)
        if (appSettings.theme === "dark")
            Theme.darkMode = true
        else if (appSettings.theme === "light")
            Theme.darkMode = false
        else
            Theme.darkMode = sysDark
        // Accent follows the OS accent color (palette highlight).
        Theme.accent = systemAccent
    }

    Component.onCompleted: applyTheme()

    Connections {
        target: appSettings
        function onThemeChanged() { window.applyTheme() }
    }
    Connections {
        target: Qt.styleHints
        function onColorSchemeChanged() { window.applyTheme() }
    }

    readonly property var navItems: [
        { "glyph": Theme.iconCodes.dashboard, "label": qsTr("Dashboard"), "page": 0 },
        { "glyph": Theme.iconCodes.inventory, "label": qsTr("SDK Packages"), "page": 1 },
        { "glyph": Theme.iconCodes.android, "label": qsTr("Emulators"), "page": 2 },
        { "glyph": Theme.iconCodes.dataObject, "label": qsTr("Environment"), "page": 3 },
        { "glyph": Theme.iconCodes.build, "label": qsTr("Tools"), "page": 4 },
        { "glyph": Theme.iconCodes.listAlt, "label": qsTr("Logs"), "page": 5 },
        { "glyph": Theme.iconCodes.settings, "label": qsTr("Settings"), "page": 6 }
    ]

    RowLayout {
        anchors.fill: parent
        spacing: 0

        // ---------------- Side navigation ----------------
        Rectangle {
            Layout.fillHeight: true
            Layout.preferredWidth: 232
            color: Theme.surfaceContainer

            Rectangle {
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                width: 1
                color: Theme.outlineVariant
                opacity: 0.5
            }

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 16
                spacing: 10

                // App identity
                RowLayout {
                    spacing: 12
                    Rectangle {
                        width: 40; height: 40; radius: 12
                        color: Theme.primary
                        Text {
                            anchors.centerIn: parent
                            text: "K"
                            color: Theme.onPrimary
                            font.pixelSize: 22
                            font.weight: Font.Bold
                        }
                    }
                    ColumnLayout {
                        spacing: 0
                        Text {
                            text: "Kryu"
                            color: Theme.onSurface
                            font.pixelSize: 18
                            font.weight: Font.DemiBold
                        }
                        Text {
                            text: qsTr("Android SDK Manager")
                            color: Theme.onSurfaceVariant
                            font.pixelSize: Theme.fontSizeSmall
                        }
                    }
                }

                MDivider { Layout.fillWidth: true }

                ListView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: 2
                    model: window.navItems

                    delegate: MListItem {
                        required property var modelData
                        required property int index

                        width: ListView.view.width
                        glyph: modelData.glyph
                        title: modelData.label
                        selected: AppState.currentPage === modelData.page
                        showDivider: false
                        onClicked: AppState.currentPage = modelData.page
                    }
                }

                MDivider { Layout.fillWidth: true }

                // SDK status footer
                RowLayout {
                    spacing: 8
                    Rectangle {
                        width: 8; height: 8; radius: 4
                        color: sdkManager.cmdlineToolsInstalled ? Theme.success : Theme.warning
                    }
                    Text {
                        text: sdkManager.cmdlineToolsInstalled ? qsTr("SDK ready") : qsTr("Tools missing")
                        color: Theme.onSurfaceVariant
                        font.pixelSize: Theme.fontSizeSmall
                    }
                    Item { Layout.fillWidth: true }
                    Text {
                        text: "v" + Qt.application.version
                        color: Theme.onSurfaceVariant
                        font.pixelSize: Theme.fontSizeSmall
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
                height: commandRunner.busy ? 3 : 0
                color: "transparent"
                clip: true
                Behavior on height { NumberAnimation { duration: 120 } }

                Rectangle {
                    id: busyBar
                    width: 140
                    height: parent.height
                    radius: height / 2
                    color: Theme.primary

                    SequentialAnimation on x {
                        loops: Animation.Infinite
                        running: commandRunner.busy
                        NumberAnimation {
                            from: -busyBar.width
                            to: busyBar.parent.width
                            duration: 1100
                            easing.type: Easing.InOutQuad
                        }
                    }
                }
            }

            StackLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                currentIndex: AppState.currentPage

                DashboardPage {}
                SdkPackagesPage {}
                AvdPage {}
                EnvironmentPage {}
                ToolsPage {}
                LogsPage {}
                SettingsPage {}
            }

            // Status bar
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 30
                color: Theme.surfaceContainer

                Rectangle {
                    anchors.top: parent.top
                    width: parent.width
                    height: 1
                    color: Theme.outlineVariant
                    opacity: 0.5
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 14
                    anchors.rightMargin: 14
                    spacing: 14

                    Text {
                        text: sdkManager.sdkPath
                        color: Theme.onSurfaceVariant
                        font.family: Theme.monoFamily
                        font.pixelSize: Theme.fontSizeSmall
                        elide: Text.ElideMiddle
                        Layout.fillWidth: true
                    }
                    Text {
                        visible: commandRunner.busy
                        text: qsTr("Working…")
                        color: Theme.primary
                        font.pixelSize: Theme.fontSizeSmall
                    }
                }
            }
        }
    }
}
