import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import QtQuick.Window
import Kryu

// ADB devices: detection, wireless pairing, saved devices, console and a
// framed live screen.
Item {
    id: page

    property string selSerial: ""
    property bool logcatTab: false // the console card shows Logcat

    function confirmReboot(mode, label) {
        const serial = page.selSerial
        AppState.confirm({
            title: label + "?",
            text: mode === "" ? qsTr("The device restarts; unsaved work in its apps is lost.")
                              : qsTr("The device restarts into %1 and leaves Android until you boot it again.").arg(mode),
            details: [page.dev ? [page.dev.manufacturer, page.dev.model, serial].filter(x => x).join(" · ") : serial],
            confirmText: label,
            glyph: Theme.iconCodes.power,
            danger: mode !== "",
            onAccepted: () => adbManager.reboot(serial, mode)
        })
    }
    readonly property var dev: adbManager.devices.find(d => d.serial === selSerial) || null
    readonly property bool online: dev !== null && dev.state === "device"

    // Poll only while visible; stop mirroring when leaving the page.
    // Pop-out windows keep streaming while other pages are shown.
    onVisibleChanged: if (!visible) adbManager.stopMirror()

    // ---- Pop-outs: any number of devices, each in its own window with its
    // own mirror (DeviceWindow). popOutModel drives the windows one by one
    // (an array model would recreate them all on every change); popOuts is
    // the same list for bindings.
    ListModel { id: popOutModel }
    property var popOuts: []
    readonly property bool floating: popOuts.indexOf(selSerial) >= 0
    Binding { target: AppState; property: "popOutOpen"; value: page.popOuts.length > 0 }
    function popOut(serial) {
        if (popOuts.indexOf(serial) >= 0)
            return
        if (adbManager.mirroring === serial) // one stream per device: the window takes it over
            adbManager.stopMirror()
        popOutModel.append({ serial: serial })
        popOuts = popOuts.concat([serial])
    }
    function dropPopOut(serial) {
        for (let i = 0; i < popOutModel.count; ++i)
            if (popOutModel.get(i).serial === serial) { popOutModel.remove(i); break }
        popOuts = popOuts.filter(s => s !== serial)
    }
    function showMainWindow() {
        const w = page.Window.window
        if (w && !w.visible) {
            w.show()
            w.raise()
            w.requestActivate()
        }
    }
    // "Back to Kryu": the device goes back on this page, and the main
    // window shows again if it was closed meanwhile.
    function backToKryu(serial) {
        dropPopOut(serial)
        selSerial = serial
        if (page.visible)
            adbManager.startMirror(serial)
        showMainWindow()
    }
    Instantiator {
        model: popOutModel
        // DeviceWindow's required "serial" takes the model's role.
        delegate: DeviceWindow {
            manager: adbManager.createMirror()
            // frameChoice as an argument: re-read when the frame is changed on
            // the page (frameFor() is a call, so it alone isn't watched).
            layout: page.frameLayoutFor(serial, page.frameChoice)
            deviceName: (adbManager.devices.find(d => d.serial === serial) || { name: serial }).name
            onBackToKryu: page.backToKryu(serial)
            // Closing a pop-out while the main window is closed too: that was
            // Kryu's last window, so Kryu quits.
            // dropPopOut() destroys this window, and with it this handler's
            // scope: keep the page in a local first.
            onClosedByUser: {
                const p = page
                p.dropPopOut(serial)
                if (p.popOuts.length === 0 && p.Window.window && !p.Window.window.visible)
                    Qt.quit()
            }
            // The device went away: a hidden Kryu comes back rather than
            // running on with no window at all.
            onEnded: {
                const p = page
                p.dropPopOut(serial)
                if (p.popOuts.length === 0)
                    p.showMainWindow()
            }
        }
    }

    // Back / Home / Recents / Volume / Power, shared by the page and the window.
    component ActionLabel: Text {
        color: Theme.textOnSurfaceVariant
        font.pixelSize: Theme.fontSizeSmall
        font.weight: Font.Medium
        Layout.alignment: Qt.AlignTop
        Layout.topMargin: (Theme.controlHeight - implicitHeight) / 2
        Layout.preferredWidth: 64
    }
    component NavKeys: Grid {
        property bool vertical: false
        columns: vertical ? 1 : 6
        spacing: 0
        Repeater {
            model: [
                { g: Theme.iconCodes.triangle, r: -90, k: "KEYCODE_BACK", t: qsTr("Back") },
                { g: Theme.iconCodes.circle, k: "KEYCODE_HOME", t: qsTr("Home") },
                { g: Theme.iconCodes.square, k: "KEYCODE_APP_SWITCH", t: qsTr("Recent apps") },
                { g: Theme.iconCodes.volumeDown, k: "KEYCODE_VOLUME_DOWN", t: qsTr("Volume down") },
                { g: Theme.iconCodes.volumeUp, k: "KEYCODE_VOLUME_UP", t: qsTr("Volume up") },
                { g: Theme.iconCodes.power, k: "KEYCODE_POWER", t: qsTr("Power") }
            ]
            delegate: MButton {
                required property var modelData
                glyph: modelData.g
                glyphRotation: modelData.r || 0 // Back: a triangle turned left, as in the pop-out
                muted: true // every key grey, as in the floating window
                glyphFamily: Theme.iconFontOutlined // all outline, like the emulator's keys
                variant: "text"
                horizontalPadding: 0
                width: 40
                ToolTip.visible: hovered
                ToolTip.text: modelData.t
                // Down on press, up on release: holding works like the real
                // button (long Power press opens the power menu).
                property double t0
                onPressedChanged: {
                    if (pressed) { t0 = Date.now(); adbManager.keyDown(page.selSerial, modelData.k) }
                    else adbManager.keyUp(page.selSerial, modelData.k, Date.now() - t0)
                }
            }
        }
    }

    // ---- ADB console: Bash-like colours ----
    // Tango palette (as GNOME Terminal and Konsole), lighter shades in dark mode.
    readonly property var ansi: Theme.darkMode
        ? ["#555753", "#EF2929", "#8AE234", "#FCE94F", "#729FCF", "#AD7FA8", "#34E2E2", "#EEEEEC"]
        : ["#2E3436", "#CC0000", "#4E9A06", "#C4A000", "#3465A4", "#75507B", "#06989A", "#555753"]
    function esc(s) { return s.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;") }
    // Output with ANSI colour codes (logcat -v color, ls --color) as rich text;
    // other escape sequences are dropped.
    function ansiToHtml(text) {
        let out = "", open = false
        const parts = text.replace(/\r/g, "").split(/\x1b\[([0-9;]*)m/)
        for (let i = 0; i < parts.length; ++i) {
            if (i % 2 === 0) {
                out += esc(parts[i].replace(/\x1b\[[0-9;?]*[A-Za-z]/g, "")).replace(/\n/g, "<br>")
                continue
            }
            if (open) { out += "</span>"; open = false }
            let color = "", bold = false
            for (const c of (parts[i] === "" ? ["0"] : parts[i].split(";")).map(Number)) {
                if (c === 1) bold = true
                else if (c >= 30 && c <= 37) color = ansi[c - 30]
                else if (c >= 90 && c <= 97) color = ansi[c - 90]
            }
            if (color !== "" || bold) {
                out += `<span style="${color !== "" ? "color:" + color + ";" : ""}${bold ? "font-weight:bold;" : ""}">`
                open = true
            }
        }
        return open ? out + "</span>" : out
    }
    function consoleAppend(html) {
        // insert() appends without re-parsing what is already there (logcat floods).
        console_.insert(console_.length, `<span style="white-space:pre-wrap">${html}</span>`)
        consoleView.ScrollBar.vertical.position = 1.0 - consoleView.ScrollBar.vertical.size
    }

    // Keep a selection: first online device by default.
    Connections {
        target: adbManager
        function onDevicesChanged() {
            if (!page.dev && adbManager.devices.length > 0) page.selSerial = adbManager.devices[0].serial
        }
        function onConsoleOutput(text) { page.consoleAppend(page.ansiToHtml(text)) }
        function onConsoleCommand(command) {
            // A Bash-style prompt: user@host in bold green, the path in blue.
            const host = (page.dev && page.dev.name ? page.dev.name : "device").replace(/\s+/g, "-")
            page.consoleAppend(`<b style="color:${page.ansi[2]}">kryu@${page.esc(host)}</b>`
                               + `:<b style="color:${page.ansi[4]}">~</b>$ ${page.esc(command)}<br>`)
        }
        function onConsoleExit(code) {
            if (code === 0)
                return
            const line = qsTr("[exit %1]").arg(code)
            page.consoleAppend(`<span style="color:${page.ansi[1]}">${page.esc(line)}</span><br>`)
        }
    }

    // ---- Frame selection: "auto" picks a skin named after the model. ----
    property string frameChoice: selSerial !== "" ? adbManager.frameFor(selSerial) : "auto"
    onSelSerialChanged: {
        frameChoice = selSerial !== "" ? adbManager.frameFor(selSerial) : "auto"
        keptAwake = selSerial !== "" && adbManager.isKeptAwake(selSerial)
        soundOn = selSerial !== "" && adbManager.isAudioOn(selSerial)
    }
    property bool keptAwake: false
    property bool soundOn: false
    Connections {
        target: adbManager
        function onKeepAwakeChanged(serial) { if (serial === page.selSerial) page.keptAwake = adbManager.isKeptAwake(serial) }
        function onAudioChanged(serial) { if (serial === page.selSerial) page.soundOn = adbManager.isAudioOn(serial) }
    }
    readonly property string framePath: {
        if (frameChoice !== "auto") return frameChoice
        if (!dev || !dev.model) return ""
        const key = dev.model.toLowerCase().replace(/[^a-z0-9]+/g, "_")
        const hit = avdManager.skins.find(s => s.name === key)
        return hit ? hit.path : ""
    }
    readonly property var frameLayout: framePath !== "" ? adbManager.skinLayout(framePath) : ({})
    // The same choice for any device (pop-out windows): its saved frame, or
    // the skin named after its model.
    function frameLayoutFor(serial, _choice) {
        let path = adbManager.frameFor(serial)
        if (path === "auto") {
            const d = adbManager.devices.find(x => x.serial === serial)
            const key = d && d.model ? d.model.toLowerCase().replace(/[^a-z0-9]+/g, "_") : ""
            const hit = key !== "" ? avdManager.skins.find(sk => sk.name === key) : null
            path = hit ? hit.path : ""
        }
        return path !== "" ? adbManager.skinLayout(path) : ({})
    }
    readonly property var frameOptions: [{ label: qsTr("Auto (match model)"), path: "auto" },
                                         { label: qsTr("No frame"), path: "" }].concat(avdManager.skins)

    function statusText(d) {
        if (d.state === "unauthorized") return qsTr("Unauthorized: allow USB debugging on the device")
        if (d.state === "offline") return qsTr("Offline")
        if (d.state !== "device") return d.state
        const parts = []
        if (d.android) parts.push(qsTr("Android %1 (API %2)").arg(d.android).arg(d.sdk))
        if (d.battery !== undefined) parts.push(qsTr("%1% battery").arg(d.battery))
        return parts.join(" · ")
    }

    RowLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 16

        // ================= Left: device list =================
        Rectangle {
            Layout.preferredWidth: 300
            Layout.fillHeight: true
            radius: Theme.radiusLarge
            color: Theme.surfaceContainer

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 16
                spacing: 10

                Text {
                    text: qsTr("Devices")
                    color: Theme.textOnSurface
                    font.pixelSize: Theme.fontSizeTitle
                    font.weight: Font.DemiBold
                }
                RowLayout {
                    Layout.fillWidth: true
                    MButton {
                        text: qsTr("Pair")
                        glyph: Theme.iconCodes.wifi
                        variant: "tonal"
                        enabled: adbManager.adbAvailable
                        onClicked: pairDialog.open()
                    }
                    MButton {
                        text: qsTr("Connect")
                        glyph: Theme.iconCodes.link
                        variant: "tonal"
                        enabled: adbManager.adbAvailable
                        onClicked: connectDialog.openWith("", "")
                    }
                }

                Text {
                    visible: !adbManager.adbAvailable
                    text: qsTr("adb not found. Install Android SDK Platform-Tools from SDK Packages.")
                    color: Theme.error
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }
                Text {
                    visible: adbManager.adbAvailable && adbManager.devices.length === 0
                    text: qsTr("No device connected.")
                    color: Theme.textOnSurfaceVariant
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                    topPadding: 16
                }

                ListView {
                    id: devList
                    Layout.fillWidth: true
                    Layout.preferredHeight: contentHeight
                    Layout.maximumHeight: parent.height * 0.6
                    clip: true
                    spacing: 6
                    model: adbManager.devices
                    delegate: Rectangle {
                        required property var modelData
                        readonly property bool sel: modelData.serial === page.selSerial
                        width: ListView.view.width
                        height: 64
                        radius: Theme.radiusMedium
                        color: sel ? Theme.primaryContainer : devHover.hovered ? Theme.surfaceContainerHigh : Theme.surface
                        HoverHandler { id: devHover }
                        TapHandler { onTapped: page.selSerial = modelData.serial }
                        RowLayout {
                            anchors.fill: parent
                            anchors.margins: 10
                            spacing: 10
                            readonly property color fg: parent.sel ? Theme.textOnPrimaryContainer : Theme.textOnSurface
                            Text {
                                text: modelData.emulator ? Theme.iconCodes.android
                                      : modelData.wireless ? Theme.iconCodes.wifi : Theme.iconCodes.usb
                                font.family: Theme.iconFontFamily
                                font.pixelSize: 22
                                color: modelData.state === "device" ? parent.fg : Theme.warning
                            }
                            ColumnLayout {
                                spacing: 2
                                Layout.fillWidth: true
                                RowLayout {
                                    spacing: 4
                                    Text {
                                        text: modelData.name
                                        color: parent.parent.parent.fg
                                        font.pixelSize: Theme.fontSizeBody
                                        font.weight: Font.Medium
                                        elide: Text.ElideRight
                                        Layout.maximumWidth: 200
                                    }
                                    Text {
                                        visible: modelData.saved === true
                                        text: Theme.iconCodes.star
                                        font.family: Theme.iconFontFamily
                                        font.pixelSize: 14
                                        color: Theme.warning
                                    }
                                }
                                Text {
                                    text: page.statusText(modelData)
                                    color: modelData.state === "device" ? Theme.textOnSurfaceVariant : Theme.warning
                                    font.pixelSize: Theme.fontSizeSmall
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }
                            }
                        }
                    }
                }

                // Saved devices that are not connected now.
                readonly property var offlineSaved: adbManager.saved.filter(s =>
                    !adbManager.devices.some(d => d.serial === s.address))
                Text {
                    visible: parent.offlineSaved.length > 0
                    text: qsTr("Saved devices")
                    color: Theme.textOnSurfaceVariant
                    font.pixelSize: Theme.fontSizeSmall
                    font.weight: Font.Medium
                    Layout.topMargin: 8
                }
                Repeater {
                    model: parent.offlineSaved
                    delegate: RowLayout {
                        required property var modelData
                        readonly property bool network: /:\d+$/.test(modelData.address)
                        Layout.fillWidth: true
                        spacing: 8
                        Text {
                            text: network ? Theme.iconCodes.wifi : Theme.iconCodes.usb
                            font.family: Theme.iconFontFamily
                            font.pixelSize: 18
                            color: Theme.textOnSurfaceVariant
                        }
                        ColumnLayout {
                            spacing: 0
                            Layout.fillWidth: true
                            Text { text: modelData.name; color: Theme.textOnSurface; font.pixelSize: Theme.fontSizeBody; elide: Text.ElideRight; Layout.fillWidth: true }
                            Text { text: modelData.address; color: Theme.textOnSurfaceVariant; font.pixelSize: Theme.fontSizeSmall; elide: Text.ElideMiddle; Layout.fillWidth: true }
                        }
                        MButton {
                            visible: network
                            text: qsTr("Connect")
                            compact: true
                            variant: "tonal"
                            onClicked: adbManager.connectDevice(modelData.address)
                        }
                        MButton {
                            glyph: Theme.iconCodes.edit
                            variant: "text"
                            muted: true
                            compact: true
                            horizontalPadding: 6
                            ToolTip.visible: hovered
                            ToolTip.text: qsTr("Edit name and address")
                            onClicked: editSavedDialog.edit(modelData)
                        }
                        MButton {
                            glyph: Theme.iconCodes.close
                            variant: "text"
                            muted: true
                            compact: true
                            horizontalPadding: 6
                            ToolTip.visible: hovered
                            ToolTip.text: qsTr("Forget this device")
                            onClicked: adbManager.forgetDevice(modelData.address)
                        }
                    }
                }
                Item { Layout.fillHeight: true }
            }
        }

        // ================= Right: selected device =================
        // Too narrow for the screen and the console side by side (a 1024 px
        // window): the console goes below the screen and the panel scrolls.
        Flickable {
            id: rightFlick
            readonly property bool narrow: width < 820
            Layout.fillWidth: true
            Layout.fillHeight: true
            contentWidth: width
            contentHeight: rightCol.height
            interactive: narrow
            clip: narrow
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar { policy: rightFlick.narrow ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff }
            ColumnLayout {
                id: rightCol
                width: rightFlick.width - (rightFlick.narrow ? 12 : 0) // room for the scroll bar
                height: rightFlick.narrow && page.dev !== null ? implicitHeight : rightFlick.height
                spacing: 12

                // Nothing selected: centred in the whole panel.
                Item {
                    visible: page.dev === null
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    ColumnLayout {
                        anchors.centerIn: parent
                        width: Math.min(parent.width - 48, 380)
                        spacing: 10
                        Rectangle {
                            Layout.alignment: Qt.AlignHCenter
                            Layout.preferredWidth: 88
                            Layout.preferredHeight: 88
                            radius: 44
                            color: Theme.secondaryContainer
                            Text {
                                anchors.centerIn: parent
                                text: Theme.iconCodes.phone
                                font.family: Theme.iconFontFamily
                                font.pixelSize: 44
                                color: Theme.textOnSecondaryContainer
                            }
                        }
                        Text {
                            Layout.alignment: Qt.AlignHCenter
                            Layout.topMargin: 6
                            text: adbManager.devices.length > 0 ? qsTr("Select a device") : qsTr("No device connected")
                            color: Theme.textOnSurface
                            font.pixelSize: Theme.fontSizeTitle
                            font.weight: Font.DemiBold
                        }
                        Text {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignHCenter
                            wrapMode: Text.WordWrap
                            text: adbManager.devices.length > 0
                                  ? qsTr("Pick one from the list to see its screen, controls and ADB console.")
                                  : qsTr("Plug in a phone with USB debugging on, start an emulator, or use Pair / Connect for wireless debugging.")
                            color: Theme.textOnSurfaceVariant
                            font.pixelSize: Theme.fontSizeBody
                        }
                    }
                }

                // Header + actions
                MCard {
                    visible: page.dev !== null
                    Layout.fillWidth: true
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12
                        ColumnLayout {
                            spacing: 2
                            Layout.fillWidth: true
                            RowLayout {
                                spacing: 4
                                Text {
                                    text: page.dev ? page.dev.name : ""
                                    color: Theme.textOnSurface
                                    font.pixelSize: Theme.fontSizeTitle
                                    font.weight: Font.DemiBold
                                    elide: Text.ElideRight
                                    Layout.maximumWidth: 420
                                }
                                MButton {
                                    visible: page.dev !== null && !page.dev.emulator
                                    glyph: Theme.iconCodes.edit
                                    variant: "text"
                                    muted: true
                                    compact: true
                                    horizontalPadding: 6
                                    ToolTip.visible: hovered
                                    ToolTip.text: qsTr("Rename this device")
                                    onClicked: renameDialog.open()
                                }
                            }
                            Text {
                                text: page.dev ? [page.dev.manufacturer, page.dev.model, page.dev.serial,
                                                  page.dev.width ? page.dev.width + "×" + page.dev.height : "",
                                                  page.dev.density ? page.dev.density + " dpi" : "", page.dev.abi]
                                                 .filter(x => x).join("  ·  ") : ""
                                color: Theme.textOnSurfaceVariant
                                font.pixelSize: Theme.fontSizeSmall
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }
                        }
                        MButton {
                            text: page.dev && page.dev.saved ? qsTr("Saved") : qsTr("Save")
                            glyph: Theme.iconCodes.star
                            variant: "outlined"
                            onClicked: saveDialog.open()
                        }
                        MButton {
                            visible: page.dev !== null && page.dev.wireless
                            text: qsTr("Disconnect")
                            glyph: Theme.iconCodes.linkOff
                            variant: "outlined"
                            danger: true
                            onClicked: adbManager.disconnectDevice(page.selSerial)
                        }
                    }
                    // Actions in three labelled rows: what you see, how the
                    // device behaves, one-off tools.
                    GridLayout {
                        Layout.fillWidth: true
                        columns: 2
                        columnSpacing: 16
                        rowSpacing: 8
                        ActionLabel { text: qsTr("Screen") }
                        Flow {
                            Layout.fillWidth: true
                            spacing: 8
                            MButton {
                                text: adbManager.mirroring === page.selSerial ? qsTr("Stop Screen") : qsTr("Show Screen")
                                glyph: adbManager.mirroring === page.selSerial ? Theme.iconCodes.stopScreenShare : Theme.iconCodes.screenShare
                                enabled: page.online
                                onClicked: adbManager.mirroring === page.selSerial ? adbManager.stopMirror()
                                                                                   : adbManager.startMirror(page.selSerial)
                            }
                            // Framed floating window (Kryu's own stream). Plain scrcpy
                            // draws its own window, which cannot carry a frame.
                            MButton {
                                text: qsTr("Pop Out")
                                glyph: Theme.iconCodes.pip
                                variant: "tonal"
                                enabled: page.online && !page.floating
                                onClicked: page.popOut(page.selSerial)
                            }
                            MButton {
                                visible: adbManager.scrcpyAvailable
                                text: qsTr("scrcpy (no frame)")
                                glyph: Theme.iconCodes.openInNew
                                variant: "tonal"
                                enabled: page.online
                                ToolTip.visible: hovered
                                ToolTip.text: qsTr("scrcpy draws its own window, so it cannot show the device frame")
                                onClicked: adbManager.launchScrcpy(page.selSerial)
                            }
                        }
                        ActionLabel { text: qsTr("Controls") }
                        Flow {
                            Layout.fillWidth: true
                            spacing: 8
                            MButton {
                                text: page.keptAwake ? qsTr("Staying Awake") : qsTr("Keep Awake")
                                glyph: Theme.iconCodes.brightness
                                variant: page.keptAwake ? "filled" : "tonal"
                                enabled: page.online
                                ToolTip.visible: hovered
                                ToolTip.text: page.keptAwake
                                              ? qsTr("The device never sleeps. Click to restore its original sleep settings.")
                                              : qsTr("Stop the device from sleeping (stays on while powered, longest screen timeout). Your original settings are restored when you turn it off.")
                                onClicked: adbManager.setKeepAwake(page.selSerial, !page.keptAwake)
                            }
                            MButton {
                                // Streaming: only the phone's own screen goes dark.
                                // Otherwise: lock it, like its power button.
                                readonly property bool streamed: !page.selSerial.startsWith("emulator-")
                                                                 && adbManager.mirroring === page.selSerial
                                                                 && adbManager.mirrorMode === "stream"
                                text: streamed && adbManager.screenOff ? qsTr("Screen Off") : qsTr("Turn Screen Off")
                                glyph: Theme.iconCodes.mobileOff
                                variant: streamed && adbManager.screenOff ? "filled" : "tonal"
                                enabled: page.online
                                ToolTip.visible: hovered
                                ToolTip.text: streamed
                                    ? qsTr("Keep mirroring and controlling the phone with its own screen dark (saves battery). Turned back on when mirroring stops.")
                                    : qsTr("Lock the device and turn its screen off, like its power button.")
                                onClicked: streamed ? adbManager.setScreenOff(!adbManager.screenOff)
                                                    : adbManager.keyEvent(page.selSerial, "KEYCODE_SLEEP")
                            }
                            MButton {
                                visible: adbManager.scrcpyAvailable
                                text: qsTr("Sound")
                                glyph: Theme.iconCodes.headset
                                variant: page.soundOn ? "filled" : "tonal"
                                enabled: page.online
                                ToolTip.visible: hovered
                                ToolTip.text: page.soundOn ? qsTr("Playing the device's sound here. Click to stop.")
                                                           : qsTr("Play the device's sound on this computer (Android 11 or newer)")
                                onClicked: adbManager.setAudio(page.selSerial, !page.soundOn)
                            }
                        }
                        ActionLabel { text: qsTr("Tools") }
                        Flow {
                            Layout.fillWidth: true
                            spacing: 8
                            MButton {
                                text: qsTr("Screenshot")
                                glyph: Theme.iconCodes.screenshot
                                variant: "tonal"
                                enabled: page.online
                                onClicked: adbManager.screenshot(page.selSerial)
                            }
                            MButton {
                                text: qsTr("Install APK…")
                                glyph: Theme.iconCodes.download
                                variant: "tonal"
                                enabled: page.online
                                onClicked: apkDialog.open()
                            }
                            MButton {
                                visible: page.dev !== null && page.dev.emulator
                                text: qsTr("Extended controls…")
                                glyph: Theme.iconCodes.tune
                                variant: "tonal"
                                enabled: page.online
                                onClicked: extDialog.open()
                            }
                            MButton {
                                id: rebootBtn
                                text: qsTr("Reboot…")
                                glyph: Theme.iconCodes.power
                                variant: "outlined"
                                danger: true
                                enabled: page.online
                                onClicked: rebootMenu.popup(rebootBtn, 0, rebootBtn.height)
                                Menu {
                                    id: rebootMenu
                                    MenuItem { text: qsTr("Reboot"); onTriggered: page.confirmReboot("", text) }
                                    MenuItem { text: qsTr("Reboot to recovery"); onTriggered: page.confirmReboot("recovery", text) }
                                    MenuItem { text: qsTr("Reboot to bootloader"); onTriggered: page.confirmReboot("bootloader", text) }
                                }
                            }
                        }
                    }
                }

                GridLayout {
                    visible: page.dev !== null
                    columns: rightFlick.narrow ? 1 : 2
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    rowSpacing: 12
                    columnSpacing: 12

                    // ---------- Screen ----------
                    MCard {
                        visible: adbManager.mirroring === page.selSerial
                        Layout.fillWidth: rightFlick.narrow
                        Layout.preferredWidth: 360
                        Layout.fillHeight: !rightFlick.narrow
                        Layout.preferredHeight: rightFlick.narrow ? 560 : -1
                        RowLayout {
                            Layout.fillWidth: true
                            Text { text: qsTr("Frame"); color: Theme.textOnSurfaceVariant; font.pixelSize: Theme.fontSizeSmall }
                            MComboBox {
                                Layout.fillWidth: true
                                Layout.preferredWidth: 1 // don't grow to the longest skin name
                                Layout.minimumWidth: 0
                                model: page.frameOptions
                                textRole: "label"
                                currentIndex: Math.max(0, page.frameOptions.findIndex(f => f.path === page.frameChoice))
                                onActivated: index => {
                                    // Save first: frameChoice changing makes pop-outs re-read frameFor().
                                    adbManager.setFrameFor(page.selSerial, page.frameOptions[index].path)
                                    page.frameChoice = page.frameOptions[index].path
                                }
                            }
                        }
                        FramedScreen {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            visible: !page.floating
                            serial: page.selSerial
                            layout: page.frameLayout
                        }
                        Item {
                            visible: page.floating
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            Column {
                                anchors.centerIn: parent
                                spacing: 12
                                Text {
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    text: Theme.iconCodes.pip
                                    font.family: Theme.iconFontOutlined // like the pop-out button
                                    font.pixelSize: 40
                                    color: Theme.textOnSurfaceVariant
                                }
                                Text {
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    text: qsTr("Shown in a floating window")
                                    color: Theme.textOnSurfaceVariant
                                }
                                MButton {
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    text: qsTr("Bring Back")
                                    variant: "tonal"
                                    onClicked: page.backToKryu(page.selSerial)
                                }
                            }
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            Layout.alignment: Qt.AlignHCenter
                            NavKeys { Layout.alignment: Qt.AlignVCenter }
                            Item { Layout.fillWidth: true }
                            MButton {
                                glyph: Theme.iconCodes.pip
                                glyphFamily: Theme.iconFontOutlined
                                variant: "text"
                                muted: true
                                horizontalPadding: 8
                                enabled: !page.floating
                                ToolTip.visible: hovered
                                ToolTip.text: qsTr("Open in a floating window")
                                onClicked: page.popOut(page.selSerial)
                            }
                        }
                        Text {
                            Layout.fillWidth: true
                            text: adbManager.mirrorMode === "stream"
                                  ? (adbManager.emulatorStream ? qsTr("Live stream from the emulator")
                                                               : qsTr("Live stream via scrcpy-server"))
                                  : adbManager.scrcpyAvailable
                                    ? qsTr("Screenshot mode (slow): the stream failed, see Logs")
                                    : qsTr("Screenshot mode (install scrcpy for a smooth stream)")
                            color: Theme.textOnSurfaceVariant
                            font.pixelSize: Theme.fontSizeSmall
                            horizontalAlignment: Text.AlignHCenter
                            elide: Text.ElideRight
                        }
                    }

                    // ---------- Console ----------
                    MCard {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        // Narrow: a fixed height, so long output scrolls in the console,
                        // not the whole panel (the content's implicit height would grow it).
                        Layout.preferredHeight: rightFlick.narrow ? Math.max(460, rightFlick.height) : -1
                        RowLayout {
                            Layout.fillWidth: true
                            MSegmented {
                                options: [qsTr("ADB console"), qsTr("Logcat")]
                                currentIndex: page.logcatTab ? 1 : 0
                                onActivated: index => page.logcatTab = index === 1
                            }
                            Item { Layout.fillWidth: true }
                            MButton {
                                visible: page.logcatTab
                                glyph: logcatModel.paused ? Theme.iconCodes.play : Theme.iconCodes.pause
                                variant: "text"
                                muted: true
                                horizontalPadding: 8
                                Layout.preferredWidth: implicitHeight // square: the card can be narrow
                                ToolTip.visible: hovered
                                ToolTip.text: logcatModel.paused ? qsTr("Resume") : qsTr("Pause")
                                onClicked: logcatModel.paused = !logcatModel.paused
                            }
                            MButton {
                                visible: page.logcatTab
                                glyph: Theme.iconCodes.copy
                                glyphFamily: Theme.iconFontOutlined
                                variant: "text"
                                muted: true
                                horizontalPadding: 8
                                Layout.preferredWidth: implicitHeight // square: the card can be narrow
                                enabled: logcatView.count > 0
                                ToolTip.visible: hovered
                                ToolTip.text: qsTr("Copy the lines shown")
                                onClicked: logcatModel.copy()
                            }
                            MButton {
                                glyph: Theme.iconCodes.delete
                                variant: "text"
                                muted: true
                                horizontalPadding: 8
                                Layout.preferredWidth: implicitHeight // square: the card can be narrow
                                enabled: page.logcatTab ? logcatModel.total > 0 : console_.length > 0
                                ToolTip.visible: hovered
                                ToolTip.text: page.logcatTab ? qsTr("Clear the list (the device keeps its log)") : qsTr("Clear the output")
                                onClicked: page.logcatTab ? logcatModel.clear() : console_.clear()
                            }
                        }

                        // ---- Logcat ----
                        Binding { target: logcatModel; property: "serial"; value: page.selSerial }
                        Binding { target: logcatModel; property: "active"; value: page.logcatTab && page.online && page.visible }
                        RowLayout {
                            visible: page.logcatTab
                            Layout.fillWidth: true
                            spacing: 8
                            MComboBox {
                                model: [qsTr("Verbose"), qsTr("Debug"), qsTr("Info"), qsTr("Warning"), qsTr("Error")]
                                currentIndex: logcatModel.minLevel
                                onActivated: index => logcatModel.minLevel = index
                                Layout.preferredWidth: 130
                            }
                            MTextField {
                                placeholderText: qsTr("App package (all apps)")
                                font.family: Theme.monoFamily
                                onEditingFinished: logcatModel.package = text
                                Layout.fillWidth: true
                                Layout.preferredWidth: 1 // share the row, don't grow to the placeholder
                                Layout.minimumWidth: 0
                            }
                            MTextField {
                                placeholderText: qsTr("Search tag or message")
                                onTextChanged: logcatModel.search = text
                                Layout.fillWidth: true
                                Layout.preferredWidth: 1 // share the row, don't grow to the placeholder
                                Layout.minimumWidth: 0
                            }
                        }
                        Rectangle {
                            visible: page.logcatTab
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            color: Theme.surface
                            radius: Theme.radiusSmall
                            ListView {
                                id: logcatView
                                anchors.fill: parent
                                anchors.margins: 6
                                clip: true
                                model: logcatModel
                                reuseItems: true
                                boundsBehavior: Flickable.StopAtBounds
                                // Follows new lines while at the bottom; scrolled up, it stays put.
                                property bool follow: true
                                onMovementEnded: follow = atYEnd
                                onCountChanged: if (follow) Qt.callLater(positionViewAtEnd)
                                ScrollBar.vertical: ScrollBar { }
                                delegate: Text {
                                    required property string time
                                    required property int pid
                                    required property string level
                                    required property string tag
                                    required property string message
                                    width: ListView.view.width - 12
                                    text: time.slice(6) + "  " + pid + "  " + level + "  " + tag + ": " + message
                                    font.family: Theme.monoFamily
                                    font.pixelSize: Theme.fontSizeSmall
                                    wrapMode: Text.WrapAnywhere
                                    textFormat: Text.PlainText
                                    color: level === "E" || level === "F" ? Theme.error
                                         : level === "W" ? Theme.warning
                                         : level === "I" ? Theme.textOnSurface : Theme.textOnSurfaceVariant
                                }
                                Text {
                                    anchors.centerIn: parent
                                    visible: logcatView.count === 0
                                    width: parent.width - 32
                                    horizontalAlignment: Text.AlignHCenter
                                    wrapMode: Text.WordWrap
                                    color: Theme.textOnSurfaceVariant
                                    text: !page.online ? qsTr("The device is offline.")
                                        : logcatModel.total > 0 ? qsTr("No line matches the filters.")
                                        : qsTr("Waiting for log lines…")
                                }
                            }
                        }

                        // ---- ADB console ----
                        // Quick commands: small chips, so the output keeps the room.
                        Flow {
                            visible: !page.logcatTab
                            Layout.fillWidth: true
                            spacing: 6
                            Repeater {
                                model: [
                                    { t: qsTr("Packages"), c: "shell pm list packages -3" },
                                    { t: qsTr("Logcat"), c: "logcat -d -t 200" },
                                    { t: qsTr("Battery"), c: "shell dumpsys battery" },
                                    { t: qsTr("Properties"), c: "shell getprop" },
                                    { t: qsTr("Storage"), c: "shell df -h /data" },
                                    { t: qsTr("Wireless (tcpip 5555)"), c: "tcpip 5555" }
                                ]
                                delegate: MButton {
                                    required property var modelData
                                    text: modelData.t
                                    compact: true
                                    variant: "tonal"
                                    ToolTip.visible: hovered
                                    ToolTip.text: "adb " + modelData.c
                                    enabled: page.online && !adbManager.commandRunning
                                    onClicked: adbManager.runCommand(page.selSerial, modelData.c)
                                }
                            }
                        }
                        ScrollView {
                            id: consoleView
                            visible: !page.logcatTab
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            background: Rectangle { color: Theme.surface; radius: Theme.radiusSmall }
                            TextArea {
                                id: console_
                                readOnly: true
                                selectByMouse: true
                                placeholderText: qsTr("Pick a quick command or type one below; its output shows here.")
                                placeholderTextColor: Theme.textOnSurfaceVariant
                                wrapMode: TextEdit.WrapAnywhere
                                textFormat: TextEdit.RichText
                                font.family: Theme.monoFamily
                                font.pixelSize: Theme.fontSizeSmall
                                color: Theme.textOnSurface
                                background: null
                            }
                        }
                        RowLayout {
                            visible: !page.logcatTab
                            Layout.fillWidth: true
                            spacing: 8
                            Text { text: "adb"; font.family: Theme.monoFamily; color: Theme.textOnSurfaceVariant }
                            MTextField {
                                id: cmdField
                                placeholderText: qsTr("shell ls /sdcard   ·   install app.apk   ·   logcat -d")
                                font.family: Theme.monoFamily
                                Layout.fillWidth: true
                                onAccepted: runBtn.clicked()
                            }
                            MButton {
                                id: runBtn
                                text: adbManager.commandRunning ? qsTr("Stop") : qsTr("Run")
                                glyph: adbManager.commandRunning ? Theme.iconCodes.stop : Theme.iconCodes.play
                                enabled: adbManager.adbAvailable
                                onClicked: {
                                    if (adbManager.commandRunning) { adbManager.cancelCommand(); return }
                                    if (cmdField.text.trim() === "") return
                                    adbManager.runCommand(page.selSerial, cmdField.text)
                                    cmdField.text = ""
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    // ---------------- Dialogs ----------------
    Dialog {
        id: pairDialog
        // QR code (as Android Studio) or the 6-digit pairing code.
        property bool byCode: false
        modal: true
        anchors.centerIn: Overlay.overlay
        width: 460
        title: qsTr("Pair with wireless debugging")
        standardButtons: byCode ? Dialog.Ok | Dialog.Cancel : Dialog.Close
        footer: MDialogButtons {}
        onOpened: if (!byCode) qrPairing.start()
        onClosed: qrPairing.cancel()
        onByCodeChanged: if (opened) { if (byCode) qrPairing.cancel(); else qrPairing.start() }
        onAccepted: if (byCode) adbManager.pair(pairAddr.text, pairCode.text)
        contentItem: ColumnLayout {
            spacing: 12
            MSegmented {
                options: [qsTr("QR code"), qsTr("Pairing code")]
                currentIndex: pairDialog.byCode ? 1 : 0
                onActivated: index => pairDialog.byCode = index === 1
                Layout.alignment: Qt.AlignHCenter
            }

            // ---- QR code ----
            Text {
                visible: !pairDialog.byCode
                text: qsTr("On the device: Developer options › Wireless debugging › Pair device with QR code, then scan this. The phone and this computer must be on the same Wi-Fi.")
                color: Theme.textOnSurfaceVariant
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }
            Rectangle {
                // White around the code, in dark mode too: scanners need the contrast.
                visible: !pairDialog.byCode
                Layout.alignment: Qt.AlignHCenter
                // Whole device pixels per module, about 300 px: phone cameras read it off a screen more easily.
                readonly property int px: Math.max(1, Math.floor(300 * Screen.devicePixelRatio / Math.max(1, qrPairing.qrModules)))
                readonly property real side: px * qrPairing.qrModules / Screen.devicePixelRatio
                implicitWidth: side; implicitHeight: side
                radius: 8
                color: "white"
                Image {
                    anchors.fill: parent
                    source: qrPairing.qrImage
                    sourceSize: Qt.size(parent.px * qrPairing.qrModules, parent.px * qrPairing.qrModules)
                    smooth: false
                    opacity: qrPairing.state === "waiting" ? 1 : 0.15
                }
                RingSpinner {
                    anchors.centerIn: parent
                    width: 56; height: 56
                    running: qrPairing.state === "pairing" || qrPairing.state === "connecting"
                }
            }
            Text {
                visible: !pairDialog.byCode
                text: qrPairing.state === "waiting" ? qsTr("Waiting for the phone to scan…")
                    : qrPairing.state === "pairing" ? qsTr("Pairing…")
                    : qrPairing.state === "connecting" ? qsTr("Paired. Connecting…")
                    : qrPairing.message
                color: qrPairing.state === "failed" ? Theme.error : Theme.textOnSurfaceVariant
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }
            Text {
                // Some phones' scanners (seen on ColorOS) never read the code.
                visible: !pairDialog.byCode && qrPairing.state === "waiting"
                text: qsTr("If the phone doesn't react, use Pairing code.")
                color: Theme.textOnSurfaceVariant
                font.pixelSize: Theme.fontSizeSmall
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }
            MButton {
                visible: !pairDialog.byCode && (qrPairing.state === "failed" || qrPairing.state === "done")
                text: qrPairing.state === "done" ? qsTr("Pair another") : qsTr("Try again")
                variant: "tonal"
                Layout.alignment: Qt.AlignHCenter
                onClicked: qrPairing.start()
            }

            // ---- Pairing code ----
            Text {
                visible: pairDialog.byCode
                text: qsTr("On the device: Developer options › Wireless debugging › Pair device with pairing code. Enter the IP address & port and the code shown there.")
                color: Theme.textOnSurfaceVariant
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }
            MTextField { id: pairAddr; visible: pairDialog.byCode; label: qsTr("IP address & port"); placeholderText: "192.168.1.20:37099"; Layout.fillWidth: true }
            MTextField { id: pairCode; visible: pairDialog.byCode; label: qsTr("Pairing code"); placeholderText: "123456"; Layout.fillWidth: true }
            Text {
                visible: pairDialog.byCode
                text: qsTr("After pairing, use Connect with the port shown on the Wireless debugging screen.")
                color: Theme.textOnSurfaceVariant
                font.pixelSize: Theme.fontSizeSmall
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }
        }
    }

    Dialog {
        id: connectDialog
        function openWith(addr, name) { connAddr.text = addr; connName.text = name; open() }
        modal: true
        anchors.centerIn: Overlay.overlay
        width: 460
        title: qsTr("Connect to a device")
        standardButtons: Dialog.Ok | Dialog.Cancel
        footer: MDialogButtons {}
        onAccepted: {
            const addr = connAddr.text.trim()
            if (connSave.checked) adbManager.saveDevice(addr, connName.text, "")
            adbManager.connectDevice(addr)
        }
        contentItem: ColumnLayout {
            spacing: 12
            MTextField { id: connAddr; label: qsTr("IP address & port"); placeholderText: "192.168.1.20:5555"; Layout.fillWidth: true }
            RowLayout {
                spacing: 8
                MCheckbox { id: connSave; checked: true; onToggled: checked = !checked }
                Text { text: qsTr("Save this device"); color: Theme.textOnSurface }
            }
            MTextField { id: connName; visible: connSave.checked; label: qsTr("Name (optional)"); Layout.fillWidth: true }
        }
    }

    // A saved connection: its name, and its address (a wireless port often
    // changes when debugging is turned off and on).
    Dialog {
        id: editSavedDialog
        property var entry: ({})
        function edit(e) { entry = e; savedName.text = e.name || ""; savedAddr.text = e.address || ""; open() }
        modal: true
        anchors.centerIn: Overlay.overlay
        width: 420
        title: qsTr("Edit saved device")
        standardButtons: Dialog.Save | Dialog.Cancel
        footer: MDialogButtons {}
        onAccepted: {
            const addr = savedAddr.text.trim()
            if (addr === "") return
            if (addr !== entry.address) adbManager.forgetDevice(entry.address)
            adbManager.saveDevice(addr, savedName.text, entry.model || "")
        }
        contentItem: ColumnLayout {
            spacing: 12
            MTextField { id: savedName; label: qsTr("Name"); Layout.fillWidth: true }
            MTextField {
                id: savedAddr
                label: qsTr("Address")
                placeholderText: "192.168.1.20:5555"
                Layout.fillWidth: true
                onAccepted: editSavedDialog.accept()
            }
        }
    }

    Dialog {
        id: renameDialog
        modal: true
        anchors.centerIn: Overlay.overlay
        width: 420
        title: qsTr("Rename device")
        standardButtons: page.dev && page.dev.renamed ? (Dialog.Save | Dialog.Reset | Dialog.Cancel) : (Dialog.Save | Dialog.Cancel)
        footer: MDialogButtons {}
        onOpened: renameField.text = page.dev ? page.dev.name : ""
        onAccepted: adbManager.renameDevice(page.selSerial, renameField.text)
        onReset: { adbManager.renameDevice(page.selSerial, ""); close() }
        contentItem: ColumnLayout {
            spacing: 12
            MTextField { id: renameField; label: qsTr("Name"); Layout.fillWidth: true; onAccepted: renameDialog.accept() }
            Text {
                text: qsTr("Kept for this phone over USB and wireless debugging. Reset goes back to its model name.")
                color: Theme.textOnSurfaceVariant
                font.pixelSize: Theme.fontSizeSmall
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }
        }
    }

    Dialog {
        id: saveDialog
        modal: true
        anchors.centerIn: Overlay.overlay
        width: 420
        title: qsTr("Save device")
        standardButtons: page.dev && page.dev.saved ? (Dialog.Save | Dialog.Discard | Dialog.Cancel) : (Dialog.Save | Dialog.Cancel)
        footer: MDialogButtons {}
        onOpened: saveName.text = page.dev ? page.dev.name : ""
        onAccepted: adbManager.saveDevice(page.selSerial, saveName.text, page.dev ? (page.dev.model || "") : "")
        onDiscarded: { adbManager.forgetDevice(page.selSerial); close() }
        contentItem: ColumnLayout {
            spacing: 12
            MTextField { id: saveName; label: qsTr("Name"); Layout.fillWidth: true }
            Text {
                text: page.dev && page.dev.wireless
                      ? qsTr("Saved wireless devices can be reconnected from the list.")
                      : qsTr("The name is shown whenever this device is plugged in.")
                color: Theme.textOnSurfaceVariant
                font.pixelSize: Theme.fontSizeSmall
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }
        }
    }

    EmulatorControls { id: extDialog; serial: page.selSerial }

    MFileDialog {
        id: apkDialog
        title: qsTr("Choose an APK to install")
        nameFilters: [qsTr("Android packages (*.apk)")]
        onAccepted: adbManager.installApk(page.selSerial, appSettings.toLocalPath(selectedFile))
    }
}
