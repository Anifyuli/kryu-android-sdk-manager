import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Kryu

// First-run helper: the packages an Android app needs, each explained in
// plain words, installed in one go (plus an optional first emulator).
Dialog {
    id: dlg

    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(640, (parent ? parent.width : 640) - 40)
    height: Math.min(implicitHeight, (parent ? parent.height : 800) - 40)
    padding: 20
    header: null
    background: Rectangle { color: Theme.surfaceContainerHigh; radius: Theme.radiusLarge }

    // Unticked package keys; everything else that is missing gets installed.
    property var skipped: ({})
    property bool createEmulator: true

    readonly property string hostAbi: {
        const a = (systemInfo.info.arch || "").toLowerCase()
        return a.indexOf("arm") >= 0 || a.indexOf("aarch64") >= 0 ? "arm64-v8a" : "x86_64"
    }
    readonly property var installedPaths: sdkManager.installed.map(p => p.path)
    readonly property var allPaths: installedPaths.concat(sdkManager.available.map(p => p.path))
    readonly property bool listed: allPaths.length > 0

    function pick(re, score) {
        let best = "", bestScore = -1
        for (const p of allPaths) {
            const m = re.exec(p)
            if (m && score(m) > bestScore) { best = p; bestScore = score(m) }
        }
        return best
    }
    // Newest Google Play image for this computer's CPU; the platform matches it.
    readonly property string imagePath: pick(
        new RegExp("^system-images[;/]android-(\\d+(?:\\.\\d+)?)[;/]google_apis_playstore[;/]" + hostAbi + "$"),
        m => +m[1])
    readonly property string imageApi: (/android-([\d.]+)/.exec(imagePath) || ["", ""])[1]
    readonly property string platformPath: {
        const same = allPaths.find(p => /^platforms[;/]android-([\d.]+)$/.test(p)
                                       && p.split(/[;/]android-/)[1] === imageApi)
        return same || pick(/^platforms[;/]android-(\d+(?:\.\d+)?)$/, m => +m[1])
    }
    readonly property string buildToolsPath: pick(/^build-tools[;/](\d+)\.(\d+)\.(\d+)$/,
                                                  m => m[1] * 1e6 + m[2] * 1e3 + +m[3])

    readonly property var items: [
        { key: "platform-tools", path: allPaths.indexOf("platform-tools") >= 0 ? "platform-tools" : "",
          title: qsTr("Platform-Tools"), glyph: Theme.iconCodes.terminal,
          why: qsTr("adb and fastboot: the link to phones and emulators. Installs apps, shows logs (logcat) and runs shell commands. Kryu's Devices page needs it.") },
        { key: "platform", path: platformPath,
          title: platformPath ? qsTr("SDK Platform · Android API %1").arg(platformPath.split(/[;/]android-/)[1]) : qsTr("SDK Platform"),
          glyph: Theme.iconCodes.android,
          why: qsTr("The Android API your app is compiled against (compileSdk). Newer platforms add new features; your app can still run on older phones.") },
        { key: "build-tools", path: buildToolsPath,
          title: buildToolsPath ? qsTr("Build-Tools %1").arg(buildToolsPath.split(/[;/]/)[1]) : qsTr("Build-Tools"),
          glyph: Theme.iconCodes.build,
          why: qsTr("Turns code and resources into an installable APK or bundle: aapt2, d8, zipalign, apksigner. Gradle picks them up automatically.") },
        { key: "emulator", path: allPaths.indexOf("emulator") >= 0 ? "emulator" : "",
          title: qsTr("Android Emulator"), glyph: Theme.iconCodes.phone,
          why: qsTr("Runs virtual Android phones and tablets on this computer. Optional: skip it if you test on a real phone (the system image and first emulator need it).") },
        { key: "image", path: imagePath,
          title: imagePath ? qsTr("System image · Android API %1 (%2)").arg(imageApi).arg(hostAbi) : qsTr("System image"),
          glyph: Theme.iconCodes.sdk,
          why: qsTr("The Android system an emulator boots, with Google Play, built for your computer's processor (%1).").arg(hostAbi) }
    ]
    readonly property var missing: items.filter(i => i.path && installedPaths.indexOf(i.path) < 0)
    // A system image runs only in the emulator: skipping it skips both (even
    // with the emulator installed: then it skips the image and first emulator).
    readonly property bool wantEmulator: !skipped["emulator"]
    readonly property bool makeEmulator: createEmulator && canCreate && wantEmulator
    readonly property var chosen: missing.filter(i => !skipped[i.key]
                                                     && !(i.key === "image" && (createEmulator || !wantEmulator)))
    readonly property string deviceId: {
        const ids = avdManager.devices.map(d => d.id)
        return ["medium_phone", "pixel_9", "pixel_8", "pixel_7"].find(id => ids.indexOf(id) >= 0) || ""
    }
    readonly property bool hasAvd: avdManager.avds.length > 0
    readonly property bool canCreate: imagePath !== "" && !hasAvd

    // Package lists come from sdkmanager; ask for them when the dialog opens.
    onOpened: {
        skipped = ({})
        createEmulator = canCreate
        if (sdkManager.cmdlineToolsInstalled && !listed && !sdkManager.busy)
            sdkManager.refresh()
    }

    function start() {
        const paths = chosen.map(i => i.path)
        if (paths.length)
            sdkManager.installMany(paths)
        // The AVD wizard's path: downloads the image (queued after the
        // packages above) and creates the device once it is there.
        if (makeEmulator)
            avdManager.createVirtualDevice({ name: qsTr("My Phone"), image: imagePath,
                                             device: deviceId, config: { keyboard: "yes" } })
        close()
        AppState.currentPage = 1
    }

    MFolderDialog {
        id: sdkFolderDialog
        title: qsTr("Select Android SDK Path")
        currentFolder: appSettings.toUrl(appSettings.sdkPath)
        onAccepted: {
            const folder = appSettings.toLocalPath(selectedFolder)
            if (folder !== "") appSettings.sdkPath = folder
        }
    }

    contentItem: ColumnLayout {
        spacing: 14

        RowLayout {
            spacing: 14
            Rectangle {
                Layout.preferredWidth: 52; Layout.preferredHeight: 52; radius: 16
                color: Theme.primaryContainer
                Text {
                    anchors.centerIn: parent
                    text: Theme.iconCodes.school
                    color: Theme.textOnPrimaryContainer
                    font.family: Theme.iconFontFamily; font.pixelSize: 28
                }
            }
            ColumnLayout {
                spacing: 2
                Layout.fillWidth: true
                Text {
                    text: qsTr("Starter Pack")
                    color: Theme.textOnSurface; font.pixelSize: 20; font.weight: Font.Medium
                }
                Text {
                    text: qsTr("What an Android app needs to build and run, explained. Untick anything you don't want.")
                    color: Theme.textOnSurfaceVariant; font.pixelSize: Theme.fontSizeBody
                    wrapMode: Text.Wrap; Layout.fillWidth: true
                }
            }
        }

        ScrollView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredHeight: body.implicitHeight
            contentWidth: availableWidth
            rightPadding: ScrollBar.vertical.visible ? ScrollBar.vertical.width : 0 // Material bars overlay the content
            clip: true

            ColumnLayout {
                id: body
                width: parent.width
                spacing: 10

                // Where the SDK goes. Most worth checking before anything is
                // downloaded, so it comes first.
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12
                    Text {
                        Layout.alignment: Qt.AlignTop
                        text: Theme.iconCodes.folder
                        color: Theme.primaryText
                        font.family: Theme.iconFontFamily; font.pixelSize: 22
                    }
                    ColumnLayout {
                        spacing: 2
                        Layout.fillWidth: true
                        Text {
                            text: qsTr("SDK folder")
                            color: Theme.textOnSurface
                            font.pixelSize: Theme.fontSizeBody; font.weight: Font.Medium
                        }
                        Text {
                            text: appSettings.sdkPath || qsTr("Not set")
                            color: Theme.textOnSurface
                            font.family: Theme.monoFamily; font.pixelSize: Theme.fontSizeSmall
                            elide: Text.ElideMiddle; Layout.fillWidth: true
                        }
                        Text {
                            text: qsTr("Everything below is downloaded here (a few GB). Android Studio can share the same folder.")
                            color: Theme.textOnSurfaceVariant
                            font.pixelSize: Theme.fontSizeSmall
                            wrapMode: Text.Wrap; Layout.fillWidth: true
                        }
                    }
                    MButton {
                        Layout.alignment: Qt.AlignTop
                        text: qsTr("Change")
                        variant: "outlined"
                        enabled: !sdkManager.busy && sdkManager.downloadProgress < 0
                        onClicked: sdkFolderDialog.open()
                    }
                }

                // Step 0: without the command-line tools nothing can be listed.
                Rectangle {
                    visible: !sdkManager.cmdlineToolsInstalled
                    Layout.fillWidth: true
                    implicitHeight: toolsRow.implicitHeight + 24
                    radius: 12
                    color: Theme.secondaryContainer
                    RowLayout {
                        id: toolsRow
                        anchors.fill: parent; anchors.margins: 12
                        spacing: 12
                        Text {
                            text: qsTr("First, Kryu downloads the Android command-line tools (sdkmanager, avdmanager): the installer for everything below.")
                            color: Theme.textOnSecondaryContainer; font.pixelSize: Theme.fontSizeBody
                            wrapMode: Text.Wrap; Layout.fillWidth: true
                        }
                        MButton {
                            text: sdkManager.downloadProgress >= 0
                                  ? qsTr("Downloading… %1%").arg(sdkManager.downloadProgress) : qsTr("Download")
                            glyph: Theme.iconCodes.download
                            variant: "filled"
                            enabled: !sdkManager.busy && sdkManager.downloadProgress < 0
                            onClicked: sdkManager.installCmdlineTools()
                        }
                    }
                }

                Text {
                    visible: sdkManager.cmdlineToolsInstalled && !dlg.listed
                    text: qsTr("Loading package list from the SDK repository…")
                    color: Theme.textOnSurfaceVariant; font.pixelSize: Theme.fontSizeBody
                }

                Repeater {
                    model: dlg.listed ? dlg.items : []
                    delegate: RowLayout {
                        id: row
                        required property var modelData
                        readonly property bool isInstalled: dlg.installedPaths.indexOf(modelData.path) >= 0
                        // Installed parts are locked on, but the emulator: unticking it skips what needs it.
                        readonly property bool locked: isInstalled && modelData.key !== "emulator"
                        readonly property bool needsEmulator: modelData.key === "image" && !dlg.wantEmulator
                        readonly property bool viaEmulator: modelData.key === "image" && dlg.createEmulator && dlg.wantEmulator
                        visible: modelData.path !== ""
                        Layout.fillWidth: true
                        spacing: 12

                        MCheckbox {
                            Layout.alignment: Qt.AlignTop
                            Layout.topMargin: 2
                            enabled: !row.locked && !row.viaEmulator && !row.needsEmulator
                            checked: row.locked || row.viaEmulator
                                     || (!row.needsEmulator && !dlg.skipped[row.modelData.key])
                            onToggled: {
                                const s = Object.assign({}, dlg.skipped)
                                s[row.modelData.key] = checked // the box asks to flip: ticked now means skipped next
                                dlg.skipped = s
                            }
                        }
                        Text {
                            Layout.alignment: Qt.AlignTop
                            text: row.modelData.glyph
                            color: Theme.primaryText
                            font.family: Theme.iconFontFamily; font.pixelSize: 22
                        }
                        ColumnLayout {
                            spacing: 2
                            Layout.fillWidth: true
                            RowLayout {
                                spacing: 8
                                Text {
                                    text: row.modelData.title
                                    color: Theme.textOnSurface
                                    font.pixelSize: Theme.fontSizeBody; font.weight: Font.Medium
                                }
                                MChip {
                                    visible: row.isInstalled
                                    text: qsTr("Installed")
                                    tone: "success"
                                }
                            }
                            Text {
                                text: row.modelData.why
                                color: Theme.textOnSurfaceVariant
                                font.pixelSize: Theme.fontSizeSmall
                                wrapMode: Text.Wrap; Layout.fillWidth: true
                            }
                        }
                    }
                }

                // Optional first emulator.
                RowLayout {
                    visible: dlg.listed && dlg.canCreate
                    Layout.fillWidth: true
                    spacing: 12
                    MCheckbox {
                        Layout.alignment: Qt.AlignTop
                        Layout.topMargin: 2
                        enabled: dlg.wantEmulator
                        checked: dlg.createEmulator && dlg.wantEmulator
                        onToggled: dlg.createEmulator = !checked
                    }
                    Text {
                        Layout.alignment: Qt.AlignTop
                        text: Theme.iconCodes.phone
                        color: Theme.primaryText
                        font.family: Theme.iconFontFamily; font.pixelSize: 22
                    }
                    ColumnLayout {
                        spacing: 2
                        Layout.fillWidth: true
                        Text {
                            text: qsTr("Create my first emulator")
                            color: Theme.textOnSurface
                            font.pixelSize: Theme.fontSizeBody; font.weight: Font.Medium
                        }
                        Text {
                            text: qsTr("A phone called “My Phone” with the system image above. Start it from Emulators when everything is downloaded.")
                            color: Theme.textOnSurfaceVariant
                            font.pixelSize: Theme.fontSizeSmall
                            wrapMode: Text.Wrap; Layout.fillWidth: true
                        }
                    }
                }

                MDivider { Layout.fillWidth: true; Layout.topMargin: 4 }

                Text {
                    text: qsTr("Words you will see")
                    color: Theme.textOnSurface
                    font.pixelSize: Theme.fontSizeBody; font.weight: Font.Medium
                }
                Repeater {
                    model: [
                        [qsTr("SDK"), qsTr("Software Development Kit: the tools and libraries for building Android apps. Kryu keeps it in one folder (ANDROID_HOME).")],
                        [qsTr("API level"), qsTr("Android's version number for developers: Android 16 is API 36. Higher is newer.")],
                        [qsTr("AVD"), qsTr("Android Virtual Device: one emulator setup (screen, RAM, Android version).")],
                        [qsTr("ABI"), qsTr("The processor type a system image is built for: x86_64 for most PCs, arm64-v8a for Apple silicon and ARM laptops.")],
                        [qsTr("adb"), qsTr("Android Debug Bridge: talks to any phone or emulator with USB debugging on.")],
                        [qsTr("JDK"), qsTr("Java Development Kit: Gradle and the SDK tools need it (17 or newer). Install it from Tools if it's missing.")]
                    ]
                    delegate: RowLayout {
                        required property var modelData
                        Layout.fillWidth: true
                        spacing: 10
                        Text {
                            Layout.preferredWidth: 72
                            Layout.alignment: Qt.AlignTop
                            text: modelData[0]
                            color: Theme.primaryText
                            font.pixelSize: Theme.fontSizeSmall; font.weight: Font.Medium
                        }
                        Text {
                            Layout.fillWidth: true
                            text: modelData[1]
                            color: Theme.textOnSurfaceVariant
                            font.pixelSize: Theme.fontSizeSmall
                            wrapMode: Text.Wrap
                        }
                    }
                }

                Text {
                    Layout.fillWidth: true
                    Layout.topMargin: 4
                    text: qsTr("Next: Environment writes ANDROID_HOME and PATH into your shells, so terminals and Gradle find the SDK.")
                    color: Theme.textOnSurfaceVariant
                    font.pixelSize: Theme.fontSizeSmall
                    wrapMode: Text.Wrap
                }
            }
        }

        RowLayout {
            spacing: 8
            Text {
                Layout.fillWidth: true
                text: !dlg.listed ? ""
                      : dlg.chosen.length === 0 && !dlg.makeEmulator
                        ? qsTr("Everything here is already installed.")
                        : qsTr("%n package(s) to download", "", dlg.chosen.length
                               + (dlg.makeEmulator && dlg.installedPaths.indexOf(dlg.imagePath) < 0 ? 1 : 0))
                color: Theme.textOnSurfaceVariant
                font.pixelSize: Theme.fontSizeSmall
                elide: Text.ElideRight
            }
            MButton {
                text: qsTr("Not now")
                variant: "text"
                onClicked: dlg.close()
            }
            MButton {
                text: dlg.makeEmulator && dlg.chosen.length === 0
                      ? qsTr("Create Emulator") : qsTr("Install")
                glyph: Theme.iconCodes.download
                variant: "filled"
                enabled: dlg.listed && (dlg.chosen.length > 0 || dlg.makeEmulator)
                onClicked: dlg.start()
            }
        }
    }
}
