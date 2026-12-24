import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import Kryu

Item {
    id: page

    property string detectedJava: ""

    Flickable {
        anchors.fill: parent
        contentHeight: contentCol.implicitHeight + 32
        clip: true

        ColumnLayout {
            id: contentCol
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: 20
            spacing: 16
            Layout.maximumWidth: 720

            MCard {
                Layout.fillWidth: true
                ColumnLayout {
                    spacing: 14
                    Text {
                        text: qsTr("SDK & Location")
                        color: Theme.textOnSurface
                        font.pixelSize: Theme.fontSizeTitle
                        font.weight: Font.DemiBold
                    }

                    RowLayout {
                        spacing: 10
                        MTextField {
                            id: sdkPathField
                            label: appSettings.sdkPathOverridden
                                   ? qsTr("Android SDK Path (set by your Nix configuration)")
                                   : qsTr("Android SDK Path")
                            text: appSettings.sdkPath
                            enabled: !appSettings.sdkPathOverridden
                            onTextEdited: appSettings.sdkPath = text
                            Layout.fillWidth: true
                        }
                        MButton {
                            text: qsTr("Browse")
                            variant: "tonal"
                            enabled: !appSettings.sdkPathOverridden
                            Layout.alignment: Qt.AlignBottom // level with the field, not its label
                            onClicked: sdkDialog.open()
                        }
                    }

                    RowLayout {
                        spacing: 10
                        MTextField {
                            id: javaHomeField
                            label: appSettings.javaHomeOverridden
                                   ? qsTr("Java Home (JAVA_HOME, set by your Nix configuration)")
                                   : qsTr("Java Home (JAVA_HOME)")
                            placeholderText: qsTr("Leave empty to use system Java")
                            text: appSettings.javaHome
                            enabled: !appSettings.javaHomeOverridden
                            onTextEdited: appSettings.javaHome = text
                            Layout.fillWidth: true
                        }
                        MButton {
                            text: qsTr("Browse")
                            variant: "tonal"
                            enabled: !appSettings.javaHomeOverridden
                            Layout.alignment: Qt.AlignBottom // level with the field, not its label
                            onClicked: javaDialog.open()
                        }
                        MButton {
                            text: qsTr("Detect")
                            enabled: !appSettings.javaHomeOverridden
                            Layout.alignment: Qt.AlignBottom // level with the field, not its label
                            variant: "outlined"
                            onClicked: {
                                const home = envManager.detectJavaHome()
                                if (home !== "") appSettings.javaHome = home
                            }
                        }
                    }

                    MComboBox {
                        id: jdkCombo
                        property var jdks: envManager.detectJdks()
                        visible: jdks.length > 0 && !appSettings.javaHomeOverridden
                        Layout.fillWidth: true
                        model: jdks
                        displayText: qsTr("Select a detected JDK… (%1 found)").arg(jdks.length)
                        onActivated: function(index) {
                            appSettings.javaHome = jdks[index].path
                        }
                        delegate: ItemDelegate {
                            required property var modelData
                            width: jdkCombo.width
                            text: modelData.name + " — " + modelData.path
                        }
                    }

                    RowLayout {
                        spacing: 10
                        MTextField {
                            id: shotField
                            label: qsTr("Screenshot folder")
                            // The folder itself, the default (Pictures/Kryu) too, to edit in place.
                            text: appSettings.screenshotDir !== "" ? appSettings.screenshotDir : appSettings.screenshotFolder()
                            onTextEdited: if (text.trim() !== "") appSettings.screenshotDir = text
                            // Left empty: back to the default folder.
                            onEditingFinished: if (text.trim() === "") {
                                appSettings.screenshotDir = ""
                                text = appSettings.screenshotFolder()
                            }
                            Layout.fillWidth: true
                        }
                        MButton {
                            text: qsTr("Browse")
                            variant: "tonal"
                            Layout.alignment: Qt.AlignBottom
                            onClicked: shotDialog.open()
                        }
                        MButton {
                            text: qsTr("Open")
                            variant: "outlined"
                            Layout.alignment: Qt.AlignBottom
                            onClicked: appSettings.openScreenshotFolder()
                        }
                    }

                    RowLayout {
                        spacing: 16
                        Text {
                            text: qsTr("Android tools")
                            color: Theme.textOnSurfaceVariant
                            font.pixelSize: Theme.fontSizeBody
                            Layout.preferredWidth: 120
                        }
                        MSegmented {
                            options: [qsTr("Kryu"), qsTr("System")]
                            enabled: !appSettings.toolsSourceOverridden
                            currentIndex: appSettings.toolsSource === "system" ? 1 : 0
                            onActivated: function(index) {
                                appSettings.toolsSource = index === 1 ? "system" : "kryu"
                            }
                        }
                        Text {
                            text: appSettings.toolsSource === "system"
                                  ? qsTr("Use sdkmanager/avdmanager/emulator/adb from PATH")
                                  : qsTr("Download and manage tools inside the SDK path")
                            color: Theme.textOnSurfaceVariant
                            font.pixelSize: Theme.fontSizeSmall
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }
                    }

                    // The Java that runs sdkmanager/avdmanager (they are Java
                    // programs): Kryu's own JBR like Android Studio, the
                    // system's, or the Java Home above.
                    RowLayout {
                        spacing: 16
                        Text {
                            text: qsTr("Java for SDK tools")
                            color: Theme.textOnSurfaceVariant
                            font.pixelSize: Theme.fontSizeBody
                            wrapMode: Text.WordWrap
                            Layout.preferredWidth: 120
                        }
                        MSegmented {
                            readonly property var values: ["kryu", "system", "custom"]
                            enabled: !appSettings.javaHomeOverridden
                            options: [qsTr("Kryu (JBR)"), qsTr("System"), qsTr("Java Home")]
                            currentIndex: Math.max(0, values.indexOf(appSettings.javaSource))
                            onActivated: function(index) {
                                appSettings.javaSource = values[index]
                                if (values[index] === "kryu" && !javaRuntime.installed && !javaRuntime.busy)
                                    javaRuntime.install()
                            }
                        }
                        Text {
                            text: {
                                if (appSettings.javaSource === "kryu" && javaRuntime.busy)
                                    return javaRuntime.progress >= 0
                                           ? qsTr("Downloading the JetBrains Runtime… %1%").arg(javaRuntime.progress)
                                           : qsTr("Unpacking the JetBrains Runtime…")
                                if (appSettings.javaSource === "kryu" && !javaRuntime.installed)
                                    return qsTr("Kryu downloads the JetBrains Runtime, the Java Android Studio uses.")
                                if (appSettings.toolsJava === "")
                                    return appSettings.javaSource === "custom"
                                           ? qsTr("Java Home has no Java in it.")
                                           : qsTr("No Java found on this system.")
                                return appSettings.javaSource === "kryu"
                                       ? qsTr("JBR %1 · %2").arg(javaRuntime.version).arg(appSettings.toolsJava)
                                       : appSettings.toolsJava
                            }
                            color: appSettings.toolsJava === "" && !javaRuntime.busy ? Theme.warning : Theme.textOnSurfaceVariant
                            font.pixelSize: Theme.fontSizeSmall
                            wrapMode: Text.WrapAnywhere
                            Layout.fillWidth: true
                        }
                        MButton {
                            visible: appSettings.javaSource === "kryu"
                            text: javaRuntime.installed ? qsTr("Update") : qsTr("Download")
                            glyph: Theme.iconCodes.download
                            variant: "tonal"
                            busy: javaRuntime.busy
                            enabled: !javaRuntime.busy
                            onClicked: javaRuntime.install()
                        }
                    }
                }
            }

            MCard {
                Layout.fillWidth: true
                ColumnLayout {
                    spacing: 14
                    Text {
                        text: qsTr("Appearance")
                        color: Theme.textOnSurface
                        font.pixelSize: Theme.fontSizeTitle
                        font.weight: Font.DemiBold
                    }
                    // Every row: label, control, then a short note; controls line up.
                    component SettingRow: RowLayout {
                        id: settingRow
                        property string label
                        property string note
                        default property alias control: holder.data
                        spacing: 16
                        Text {
                            text: settingRow.label
                            color: Theme.textOnSurfaceVariant
                            font.pixelSize: Theme.fontSizeBody
                            Layout.preferredWidth: 120
                        }
                        Item {
                            id: holder
                            implicitWidth: childrenRect.width
                            implicitHeight: childrenRect.height
                        }
                        Text {
                            text: settingRow.note
                            visible: text !== ""
                            color: Theme.textOnSurfaceVariant
                            font.pixelSize: Theme.fontSizeSmall
                            wrapMode: Text.Wrap
                            Layout.fillWidth: true
                        }
                        Item { Layout.fillWidth: true; visible: settingRow.note === "" }
                    }

                    SettingRow {
                        label: qsTr("Theme")
                        note: appSettings.theme === "" ? qsTr("Follows your system's light or dark mode") : ""
                        MSegmented {
                            options: [qsTr("System"), qsTr("Light"), qsTr("Dark")]
                            currentIndex: appSettings.theme === "" ? 0 : (appSettings.theme === "light" ? 1 : 2)
                            onActivated: index => appSettings.theme = ["", "light", "dark"][index]
                        }
                    }

                    SettingRow {
                        label: qsTr("Accent")
                        // Same order as Theme.accentPresets.
                        readonly property var names: [qsTr("Baseline purple"), qsTr("Indigo"), qsTr("Blue"),
                                                      qsTr("Teal"), qsTr("Green"), qsTr("Yellow"), qsTr("Orange"),
                                                      qsTr("Deep orange"), qsTr("Pink")]
                        function nameOf(color) {
                            if (color === "")
                                return qsTr("Your system's accent color")
                            const i = Theme.accentPresets.indexOf(color)
                            return i >= 0 ? names[i] : color
                        }
                        id: accentRow
                        note: nameOf(appSettings.accent)
                        Row {
                            spacing: 8
                            Repeater {
                                // "" = the system's accent, then fixed colors.
                                model: [""].concat(Theme.accentPresets)
                                delegate: Rectangle {
                                    id: swatch
                                    required property string modelData
                                    readonly property bool chosen: appSettings.accent === modelData
                                    width: Theme.controlHeight; height: width; radius: width / 2
                                    color: modelData === "" ? Theme.accent : modelData
                                    border.width: chosen ? 3 : 0
                                    border.color: Theme.textOnSurface
                                    Text {
                                        anchors.centerIn: parent
                                        visible: swatch.modelData === "" || swatch.chosen
                                        text: swatch.modelData === "" && !swatch.chosen ? Theme.iconCodes.desktop
                                                                                          : Theme.iconCodes.check
                                        color: Theme.textFor(swatch.color)
                                        font.family: Theme.iconFontFamily
                                        font.pixelSize: 18
                                    }
                                    MouseArea {
                                        id: swatchArea
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: appSettings.accent = swatch.modelData
                                    }
                                    ToolTip.visible: swatchArea.containsMouse
                                    ToolTip.text: swatch.modelData === "" ? qsTr("System accent")
                                                                          : accentRow.nameOf(swatch.modelData)
                                    ToolTip.delay: 400
                                }
                            }
                        }
                    }

                    SettingRow {
                        label: qsTr("Language")
                        MComboBox {
                            // Names in their own language, so anyone finds theirs.
                            readonly property var codes: ["", "en", "es", "pt", "zh_CN", "zh_TW", "ja", "ko", "id"]
                            width: 280
                            model: [qsTr("System"), "English", "Español", "Português (Brasil)",
                                    "中文（简体）", "繁體中文（台灣）", "日本語", "한국어", "Bahasa Indonesia"]
                            currentIndex: Math.max(0, codes.indexOf(appSettings.language))
                            onActivated: function(index) { appSettings.language = codes[index] }
                        }
                    }

                    // How Kryu's windows are drawn. Read at start: Qt picks the
                    // graphics API before the first window.
                    SettingRow {
                        label: qsTr("Rendering")
                        note: appSettings.renderer === appSettings.startRenderer
                              ? qsTr("Automatic lets Qt choose. Try another if Kryu stutters or flickers.")
                              : qsTr("Takes effect the next time Kryu starts.")
                        MComboBox {
                            readonly property var codes: [""].concat(appSettings.renderers())
                            readonly property var names: ({ "": qsTr("Automatic"), "d3d11": "Direct3D 11", "d3d12": "Direct3D 12",
                                                            "metal": "Metal", "opengl": "OpenGL", "vulkan": "Vulkan",
                                                            "software": qsTr("Software (no GPU)") })
                            width: 280
                            model: codes.map(c => names[c])
                            currentIndex: Math.max(0, codes.indexOf(appSettings.renderer))
                            onActivated: function(index) { appSettings.renderer = codes[index] }
                        }
                    }

                    SettingRow {
                        label: qsTr("Font")
                        MComboBox {
                            id: fontCombo
                            width: 280
                            textRole: "label"
                            model: {
                                const opts = [{ label: qsTr("System default"), family: "" }]
                                for (const f of appSettings.fontFamilies())
                                    opts.push({ label: f, family: f })
                                return opts
                            }
                            currentIndex: {
                                const opts = fontCombo.model
                                for (let i = 0; i < opts.length; i++)
                                    if (opts[i].family === appSettings.fontFamily) return i
                                return 0
                            }
                            onActivated: function(index) {
                                appSettings.fontFamily = fontCombo.model[index].family
                            }
                            displayText: currentText
                        }
                    }

                    SettingRow {
                        label: qsTr("File chooser")
                        note: appSettings.fileChooser === "kryu"
                              ? qsTr("Kryu's own dialog, matching the app's look")
                              : qsTr("Your desktop's native dialog")
                        MSegmented {
                            options: [qsTr("System"), qsTr("Kryu")]
                            currentIndex: appSettings.fileChooser === "kryu" ? 1 : 0
                            onActivated: index => appSettings.fileChooser = index === 1 ? "kryu" : "system"
                        }
                    }
                }
            }

            MCard {
                Layout.fillWidth: true
                ColumnLayout {
                    spacing: 14
                    Text {
                        text: qsTr("Command-line Tools")
                        color: Theme.textOnSurface
                        font.pixelSize: Theme.fontSizeTitle
                        font.weight: Font.DemiBold
                    }
                    RowLayout {
                        spacing: 16
                        Text {
                            text: qsTr("Download")
                            color: Theme.textOnSurfaceVariant
                            font.pixelSize: Theme.fontSizeBody
                            Layout.preferredWidth: 120
                        }
                        MSegmented {
                            options: [qsTr("Latest"), qsTr("URL")]
                            currentIndex: appSettings.cmdlineToolsSource === "url" ? 1 : 0
                            onActivated: function(index) {
                                appSettings.cmdlineToolsSource = index === 1 ? "url" : "latest"
                            }
                        }
                        Text {
                            text: appSettings.cmdlineToolsSource === "url"
                                  ? qsTr("The archive at the URL below (a mirror, or a fixed version).")
                                  : qsTr("Google's newest, as Android Studio installs it: its sdkmanager (the Android CLI) needs no Java; avdmanager still does.")
                            color: Theme.textOnSurfaceVariant
                            font.pixelSize: Theme.fontSizeSmall
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }
                    }
                    MTextField {
                        visible: appSettings.cmdlineToolsSource === "url"
                        label: qsTr("cmdline-tools download URL")
                        text: appSettings.cmdlineToolsUrl
                        onTextEdited: appSettings.cmdlineToolsUrl = text
                        Layout.fillWidth: true
                    }
                    Text {
                        text: qsTr("Downloaded from dl.google.com when Command-line Tools are not installed yet.")
                        color: Theme.textOnSurfaceVariant
                        font.pixelSize: Theme.fontSizeSmall
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }
                }
            }

            MCard {
                Layout.fillWidth: true
                property bool showKey: false
                property string copiedKind: ""
                id: mcpCard

                ColumnLayout {
                    spacing: 14

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10
                        Text {
                            text: qsTr("MCP Server")
                            color: Theme.textOnSurface
                            font.pixelSize: Theme.fontSizeTitle
                            font.weight: Font.DemiBold
                            Layout.fillWidth: true
                        }
                        MChip {
                            text: mcpServer.httpRunning
                                  ? qsTr("HTTP running")
                                  : (mcpServer.lastError !== "" ? qsTr("Error") : qsTr("stdio only"))
                            tone: mcpServer.httpRunning
                                  ? "success"
                                  : (mcpServer.lastError !== "" ? "warning" : "neutral")
                        }
                    }

                    Text {
                        text: qsTr("Connect AI agents to Kryu for automatic screenshots, logs, settings, devices, emulators, and SDK management. The stdio transport ('kryu mcp') is always available by default.")
                        color: Theme.textOnSurfaceVariant
                        font.pixelSize: Theme.fontSizeSmall
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }

                    RowLayout {
                        spacing: 10
                        Layout.fillWidth: true
                        MCheckbox {
                            checked: appSettings.mcpHttpEnabled
                            onToggled: appSettings.mcpHttpEnabled = !appSettings.mcpHttpEnabled
                        }
                        Text {
                            text: qsTr("Enable HTTP server")
                            color: Theme.textOnSurface
                            font.pixelSize: Theme.fontSizeBody
                            Layout.fillWidth: true
                            TapHandler { onTapped: appSettings.mcpHttpEnabled = !appSettings.mcpHttpEnabled }
                        }
                    }

                    RowLayout {
                        spacing: 10
                        Layout.fillWidth: true
                        MTextField {
                            label: qsTr("Bind address")
                            placeholderText: "127.0.0.1"
                            text: appSettings.mcpBindAddress
                            onTextEdited: appSettings.mcpBindAddress = text
                            Layout.fillWidth: true
                        }
                        MTextField {
                            label: qsTr("Port")
                            placeholderText: "47821"
                            text: String(appSettings.mcpPort)
                            Layout.preferredWidth: 120
                            onTextEdited: {
                                const n = parseInt(text, 10)
                                if (!isNaN(n) && n >= 1024 && n <= 65535)
                                    appSettings.mcpPort = n
                            }
                        }
                    }

                    RowLayout {
                        spacing: 10
                        Layout.fillWidth: true
                        MTextField {
                            id: mcpKeyField
                            label: qsTr("Access key")
                            placeholderText: qsTr("Needed for HTTP; without one, only stdio runs")
                            text: appSettings.mcpApiKey
                            echoMode: mcpCard.showKey ? TextInput.Normal : TextInput.Password
                            onTextEdited: appSettings.mcpApiKey = text
                            Layout.fillWidth: true
                        }
                        MButton {
                            text: mcpCard.showKey ? qsTr("Hide") : qsTr("Show")
                            variant: "outlined"
                            Layout.alignment: Qt.AlignBottom
                            onClicked: mcpCard.showKey = !mcpCard.showKey
                        }
                        MButton {
                            text: qsTr("Generate")
                            variant: "tonal"
                            Layout.alignment: Qt.AlignBottom
                            onClicked: {
                                appSettings.generateMcpApiKey()
                                mcpCard.showKey = true
                            }
                        }
                        MButton {
                            text: qsTr("Clear")
                            variant: "outlined"
                            enabled: appSettings.mcpApiKey !== ""
                            Layout.alignment: Qt.AlignBottom
                            onClicked: appSettings.mcpApiKey = ""
                        }
                    }

                    Text {
                        visible: mcpServer.lastError !== ""
                        text: mcpServer.lastError
                        color: Theme.error
                        font.pixelSize: Theme.fontSizeSmall
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }

                    Text {
                        visible: mcpServer.httpRunning
                        text: qsTr("Endpoint: %1  ·  Health: %2  ·  Auth: %3")
                              .arg(mcpServer.endpoint)
                              .arg(mcpServer.endpoint.replace(/\/mcp$/, "/health"))
                              .arg(mcpServer.authRequired ? qsTr("Bearer / X-API-Key") : qsTr("None"))
                        color: Theme.textOnSurfaceVariant
                        font.family: Theme.monoFamily
                        font.pixelSize: Theme.fontSizeSmall
                        wrapMode: Text.WrapAnywhere
                        Layout.fillWidth: true
                    }

                    RowLayout {
                        spacing: 10
                        Layout.fillWidth: true
                        MButton {
                            text: mcpCard.copiedKind === "stdio" ? qsTr("Copied stdio config") : qsTr("Copy stdio config")
                            glyph: Theme.iconCodes.copy
                            variant: "tonal"
                            onClicked: {
                                page.copyText(mcpServer.stdioConfigJson())
                                mcpCard.copiedKind = "stdio"
                                copyResetTimer.restart()
                            }
                        }
                        MButton {
                            text: mcpCard.copiedKind === "http" ? qsTr("Copied HTTP config") : qsTr("Copy HTTP config")
                            glyph: Theme.iconCodes.copy
                            variant: "outlined"
                            enabled: appSettings.mcpHttpEnabled
                            onClicked: {
                                page.copyText(mcpServer.httpConfigJson())
                                mcpCard.copiedKind = "http"
                                copyResetTimer.restart()
                            }
                        }
                        Item { Layout.fillWidth: true }
                    }
                }
            }

            MCard {
                Layout.fillWidth: true
                ColumnLayout {
                    spacing: 8
                    Text {
                        text: qsTr("About")
                        color: Theme.textOnSurface
                        font.pixelSize: Theme.fontSizeTitle
                        font.weight: Font.DemiBold
                    }
                    RowLayout {
                        spacing: 16
                        Layout.fillWidth: true
                        Image {
                            Layout.preferredWidth: 64
                            Layout.preferredHeight: 64
                            source: "qrc:/icons/png/kryu-128.png"
                            sourceSize: Qt.size(128, 128)
                            fillMode: Image.PreserveAspectFit
                            smooth: true
                        }
                        ColumnLayout {
                            spacing: 2
                            Layout.fillWidth: true
                            Text {
                                text: "Kryu: SDK Manager for Android"
                                color: Theme.textOnSurface
                                font.pixelSize: 16
                                font.weight: Font.DemiBold
                            }
                            RowLayout {
                                spacing: 4
                                Text {
                                    text: qsTr("Version %1").arg(Qt.application.version)
                                    color: Theme.textOnSurfaceVariant
                                    font.pixelSize: Theme.fontSizeBody
                                }
                                Text { text: "·"; color: Theme.textOnSurfaceVariant; font.pixelSize: Theme.fontSizeBody }
                                Text {
                                    // This version's notes, built in: works offline.
                                    text: "<a href=\"#\">" + qsTr("What's new") + "</a>"
                                    textFormat: Text.StyledText
                                    linkColor: Theme.primaryText
                                    font.pixelSize: Theme.fontSizeBody
                                    onLinkActivated: changelogDialog.open()
                                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                                }
                            }
                        }
                    }
                    Text {
                        text: qsTr("Manage the Android SDK & emulators without Android Studio.\nBackend: sdkmanager · avdmanager · emulator · JAVA_HOME · ANDROID_HOME")
                        color: Theme.textOnSurfaceVariant
                        font.pixelSize: Theme.fontSizeSmall
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }
                    Text {
                        text: qsTr("Made by <a href=\"https://github.com/Anifyuli\">Anifyuli</a> · "
                                   + "<a href=\"https://github.com/Anifyuli/kryu-android-sdk-manager\">Source code on GitHub</a> · MIT License")
                        textFormat: Text.StyledText
                        linkColor: Theme.primaryText
                        color: Theme.textOnSurfaceVariant
                        font.pixelSize: Theme.fontSizeSmall
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                        onLinkActivated: link => Qt.openUrlExternally(link)
                        HoverHandler { cursorShape: parent.hoveredLink ? Qt.PointingHandCursor : Qt.ArrowCursor }
                    }

                    // Updates (release builds): Windows/macOS install, Linux only tells.
                    RowLayout {
                        visible: updater.supported
                        spacing: 12
                        Layout.fillWidth: true
                        Layout.topMargin: 4
                        Text {
                            text: {
                                switch (updater.state) {
                                case "checking": return qsTr("Checking for updates…")
                                case "latest": return qsTr("Kryu is up to date.")
                                case "available": return qsTr("Kryu %1 is available.").arg(updater.latestVersion)
                                case "upgrading": return qsTr("Updating with the package manager…")
                                case "upgraded": return qsTr("Kryu %1 is installed. Restart Kryu to use it.").arg(updater.latestVersion)
                                case "downloading": return qsTr("Downloading Kryu %1… %2%").arg(updater.latestVersion).arg(Math.max(0, updater.progress))
                                case "installing": return qsTr("Installing; Kryu restarts when done.")
                                case "error": return qsTr("Update check failed: %1").arg(updater.error)
                                default: return updater.canInstall ? qsTr("Updates come from GitHub Releases.")
                                                                   : qsTr("Kryu tells you when a new version is out.")
                                }
                            }
                            color: updater.state === "available" ? Theme.primaryText : Theme.textOnSurfaceVariant
                            font.pixelSize: Theme.fontSizeBody
                            wrapMode: Text.Wrap
                            Layout.fillWidth: true
                        }
                        MButton {
                            // A newer version (or an update under way): the update dialog.
                            readonly property bool newer: ["available", "downloading", "upgrading", "upgraded", "error"].includes(updater.state)
                                                          && updater.latestVersion !== ""
                            text: newer ? qsTr("Update…") : qsTr("Check for updates")
                            glyph: newer ? Theme.iconCodes.download : Theme.iconCodes.refresh
                            variant: newer ? "filled" : "tonal"
                            busy: updater.state === "checking"
                            enabled: !busy && updater.state !== "installing"
                            onClicked: newer ? AppState.confirmUpdate(updater.latestVersion) : updater.check()
                        }
                    }
                    RowLayout {
                        visible: updater.supported
                        spacing: 10
                        Layout.fillWidth: true
                        MCheckbox {
                            checked: updater.remind
                            onToggled: updater.remind = !updater.remind
                        }
                        Text {
                            text: qsTr("Tell me when a new version is out")
                            color: Theme.textOnSurface
                            font.pixelSize: Theme.fontSizeBody
                            Layout.fillWidth: true
                            TapHandler { onTapped: updater.remind = !updater.remind }
                        }
                    }
                }
            }
        }
    }

    function copyText(s) {
        mcpClip.text = s
        mcpClip.selectAll()
        mcpClip.copy()
    }

    TextEdit {
        id: mcpClip
        visible: false
    }

    Timer {
        id: copyResetTimer
        interval: 2000
        onTriggered: mcpCard.copiedKind = ""
    }

    ChangelogDialog { id: changelogDialog }

    MFolderDialog {
        id: shotDialog
        title: qsTr("Select Screenshot Folder")
        currentFolder: appSettings.toUrl(appSettings.screenshotFolder())
        onAccepted: {
            const folder = appSettings.toLocalPath(selectedFolder)
            if (folder !== "") {
                appSettings.screenshotDir = folder
                shotField.text = folder
            }
        }
    }

    MFolderDialog {
        id: sdkDialog
        title: qsTr("Select Android SDK Path")
        currentFolder: appSettings.toUrl(appSettings.sdkPath)
        onAccepted: {
            const folder = appSettings.toLocalPath(selectedFolder)
            if (folder !== "") appSettings.sdkPath = folder
        }
    }

    MFolderDialog {
        id: javaDialog
        title: qsTr("Select Java Home")
        currentFolder: appSettings.toUrl(appSettings.javaHome !== "" ? appSettings.javaHome : "/usr/lib/jvm")
        onAccepted: {
            const folder = appSettings.toLocalPath(selectedFolder)
            if (folder !== "") appSettings.javaHome = folder
        }
    }
}
