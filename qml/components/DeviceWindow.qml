import QtQuick
import QtQuick.Controls
import QtQuick.Window
import Kryu

// A device in its own window, framed like the emulator's, with an
// emulator-style toolbar. Frameless and transparent, shaped by the frame;
// drag the frame to move it. Each one mirrors through its own manager, so
// several devices can be popped out at once (see DevicesPage).
Window {
    id: floatWin

    required property string serial
    // Its own manager: this window mirrors on its own (adbManager.createMirror()).
    required property var manager
    property var layout: ({})
    property string deviceName: ""
    signal backToKryu()      // the device goes back to the Devices page
    signal closedByUser()    // the window was closed
    signal ended()           // the device went away

    visible: !replacing
    // Its own top-level window: not minimized or hidden with Kryu's.
    transientParent: null
    flags: Qt.Window | Qt.FramelessWindowHint
    color: "transparent"
    title: deviceName !== "" ? deviceName : qsTr("Device")
    property real zoom: 1.0

    Window {
        id: extWin
        width: 800
        height: 720
        title: qsTr("Extended controls") + " · " + floatWin.title
        color: Theme.surface
        EmulatorControls {
            id: extDialog
            serial: floatWin.serial
            modal: false
            dim: false
            closePolicy: Popup.CloseOnEscape
            onClosed: extWin.close()
        }
        onClosing: extDialog.close()
    }
    // Emulator-style toolbar to the right of the device, top-aligned,
    // with a gap; only the device and the toolbar take input.
    readonly property int gap: 10
    readonly property int barW: 48
    // The device's long side keeps one length, so turning it sideways
    // keeps its size; the window is never shorter than the toolbar.
    readonly property real longSide: Math.min(Screen.desktopAvailableHeight * 0.85, 900) * zoom
    readonly property real devW: Math.min(floatScreen.aspect >= 1 ? longSide : longSide * floatScreen.aspect,
                                          Screen.desktopAvailableWidth * 0.9 - gap - barW)
    readonly property real devH: devW / floatScreen.aspect
    height: Math.round(Math.max(devH, toolbar.height))
    width: Math.round(devW) + gap + barW
    // Closing the pop-out itself: with the main window closed too, that
    // was Kryu's last window, so Kryu quits.
    onClosing: closedByUser()

    // Turning the device resizes the window, which grows right/down from
    // where it stands and can push the toolbar off screen. Keep it on
    // screen: X11/Windows/macOS let us move it (keep its centre, then
    // clamp); Wayland doesn't, so the window is shown again and the
    // compositor places it whole.
    readonly property bool landscape: floatScreen.aspect >= 1
    property bool replacing: false
    // Size before the turn (plain values, recorded when shown/refitted).
    property real lastW: 0
    property real lastH: 0
    onLandscapeChanged: if (visible) Qt.callLater(refit)
    function refit() {
        if (Qt.platform.pluginName.startsWith("wayland")) {
            replacing = true
            reshowTimer.restart()
        } else {
            const ax = Screen.virtualX, ay = Screen.virtualY
            const cx = lastW > 0 ? x + (lastW - width) / 2 : x
            const cy = lastH > 0 ? y + (lastH - height) / 2 : y
            x = Math.max(ax, Math.min(cx, ax + Screen.desktopAvailableWidth - width))
            y = Math.max(ay, Math.min(cy, ay + Screen.desktopAvailableHeight - height))
        }
        lastW = width; lastH = height
    }
    Timer { id: reshowTimer; interval: 60; onTriggered: floatWin.replacing = false }
    Component.onCompleted: {
        adbManager.setWindowIcon(floatWin, ":/icons/device-window.svg")
        adbManager.setWindowAppId(floatWin, "kryu-android-sdk-manager-device")
        manager.startMirror(serial)
    }
    Component.onDestruction: adbManager.releaseMirror(manager)
    // The stream ended (device unplugged, emulator stopped): close.
    Connections {
        target: floatWin.manager
        function onMirroringChanged() { if (floatWin.manager.mirroring === "") floatWin.ended() }
    }

    FramedScreen {
        id: floatScreen
        anchors.fill: parent
        anchors.rightMargin: floatWin.gap + floatWin.barW
        serial: floatWin.serial
        manager: floatWin.manager
        layout: floatWin.layout
        dragWindow: true
        focus: true
    }

    component ToolKey: MButton {
        property string tip
        property string key // Android key: sent as press + release
        property double t0
        onPressedChanged: {
            if (key === "") return
            if (pressed) { t0 = Date.now(); floatWin.manager.keyDown(floatWin.serial, key) }
            else floatWin.manager.keyUp(floatWin.serial, key, Date.now() - t0)
        }
        variant: "text"
        muted: true // every key grey, like the emulator's toolbar
        glyphFamily: Theme.iconFontOutlined
        horizontalPadding: 0
        implicitWidth: 40
        implicitHeight: 40
        ToolTip.visible: hovered && tip !== ""
        ToolTip.text: tip
    }
    component ToolSep: Rectangle {
        width: 24; height: 1
        anchors.horizontalCenter: parent.horizontalCenter
        color: Theme.outlineVariant
    }

    Rectangle {
        id: toolbar
        x: floatScreen.paintedRect.x + floatScreen.paintedRect.width + floatWin.gap
        y: Math.max(0, Math.min(floatScreen.paintedRect.y, floatWin.height - height))
        width: floatWin.barW
        height: tools.implicitHeight + 12
        radius: 24
        color: Theme.surfaceContainerHigh
        border.color: Theme.outlineVariant
        Column {
            id: tools
            anchors.centerIn: parent
            spacing: 2
            Row {
                anchors.horizontalCenter: parent.horizontalCenter
                ToolKey { glyph: Theme.iconCodes.minimize; tip: qsTr("Minimize"); implicitWidth: 22; implicitHeight: 28; onClicked: floatWin.showMinimized() }
                ToolKey { glyph: Theme.iconCodes.close; tip: qsTr("Back to Kryu"); implicitWidth: 22; implicitHeight: 28; onClicked: floatWin.backToKryu() }
            }
            ToolSep {}
            ToolKey { glyph: Theme.iconCodes.power; tip: qsTr("Power (hold for the power menu)"); key: "KEYCODE_POWER" }
            ToolKey { glyph: Theme.iconCodes.volumeUp; tip: qsTr("Volume up"); key: "KEYCODE_VOLUME_UP" }
            ToolKey { glyph: Theme.iconCodes.volumeDown; tip: qsTr("Volume down"); key: "KEYCODE_VOLUME_DOWN" }
            ToolKey { glyph: Theme.iconCodes.camera; tip: qsTr("Take screenshot"); onClicked: adbManager.screenshot(floatWin.serial) }
            ToolKey { glyph: Theme.iconCodes.zoomIn; tip: qsTr("Zoom in"); onClicked: floatWin.zoom = Math.min(1.5, floatWin.zoom + 0.1) }
            ToolKey { glyph: Theme.iconCodes.zoomOut; tip: qsTr("Zoom out"); onClicked: floatWin.zoom = Math.max(0.4, floatWin.zoom - 0.1) }
            ToolKey { glyph: Theme.iconCodes.rotateLeft; tip: qsTr("Rotate left"); onClicked: floatWin.manager.rotate(floatWin.serial, 1) }
            ToolKey { glyph: Theme.iconCodes.rotateRight; tip: qsTr("Rotate right"); onClicked: floatWin.manager.rotate(floatWin.serial, -1) }
            ToolKey { glyph: Theme.iconCodes.triangle; glyphRotation: -90; tip: qsTr("Back"); key: "KEYCODE_BACK" }
            ToolKey { glyph: Theme.iconCodes.circle; tip: qsTr("Home"); key: "KEYCODE_HOME" }
            ToolKey { glyph: Theme.iconCodes.square; tip: qsTr("Recent apps"); key: "KEYCODE_APP_SWITCH" }
            ToolKey {
                id: moreKey
                glyph: Theme.iconCodes.moreHoriz
                tip: qsTr("More")
                onClicked: moreMenu.popup(moreKey, -moreMenu.width - 8, 0)
                Menu {
                    id: moreMenu
                    width: 240
                    padding: 6
                    // The window is transparent: give the menu its own surface.
                    background: Rectangle {
                        implicitWidth: 240
                        color: Theme.surfaceContainerHigh
                        border.color: Theme.outlineVariant
                        radius: 12
                    }
                    property bool sound
                    property bool awake
                    onAboutToShow: {
                        sound = adbManager.isAudioOn(floatWin.serial)
                        awake = adbManager.isKeptAwake(floatWin.serial)
                    }
                    MenuItem {
                        text: qsTr("Sound on this computer")
                        checkable: true; checked: moreMenu.sound
                        onTriggered: adbManager.setAudio(floatWin.serial, !moreMenu.sound)
                    }
                    MenuItem {
                        // Physical devices: mirror with the phone's own screen dark.
                        visible: !floatWin.serial.startsWith("emulator-") && floatWin.manager.mirrorMode === "stream"
                        height: visible ? implicitHeight : 0
                        text: qsTr("Turn device screen off")
                        checkable: true; checked: floatWin.manager.screenOff
                        onTriggered: floatWin.manager.setScreenOff(!floatWin.manager.screenOff)
                    }
                    MenuItem {
                        text: qsTr("Keep screen awake")
                        checkable: true; checked: moreMenu.awake
                        onTriggered: adbManager.setKeepAwake(floatWin.serial, !moreMenu.awake)
                    }
                    MenuItem {
                        visible: floatWin.serial.startsWith("emulator-")
                        height: visible ? implicitHeight : 0
                        text: qsTr("Extended controls…")
                        onTriggered: {
                            // Its own window next to this one: the pop-out is
                            // transparent and too small to hold the dialog.
                            extWin.x = floatWin.x + floatWin.width + 12
                            extWin.y = floatWin.y
                            extWin.show()
                            extWin.raise()
                            extWin.requestActivate()
                            extDialog.open()
                        }
                    }
                    MenuSeparator {}
                    MenuItem { text: qsTr("Open in scrcpy"); onTriggered: adbManager.launchScrcpy(floatWin.serial) }
                    MenuItem { text: qsTr("Back to Kryu"); onTriggered: floatWin.backToKryu() }
                }
            }
            ToolSep { visible: floatWin.manager.streamLatency >= 0 }
            Text {
                visible: floatWin.manager.streamLatency >= 0
                anchors.horizontalCenter: parent.horizontalCenter
                horizontalAlignment: Text.AlignHCenter
                text: Math.round(floatWin.manager.streamLatency) + "\nms\n" + floatWin.manager.streamFps + "\nfps"
                color: Theme.textOnSurfaceVariant
                font.pixelSize: 10
                lineHeight: 0.9
                HoverHandler { id: latHover }
                ToolTip.visible: latHover.hovered
                ToolTip.text: qsTr("Time from the device's video data reaching this computer to it being on screen, and frames shown per second. Encoding on the device and USB transfer come on top.")
            }
        }
        // The toolbar also moves the window.
        DragHandler { target: null; onActiveChanged: if (active) floatWin.startSystemMove() }
    }

    // Clicks on the transparent parts go to whatever is behind.
    readonly property var inputRects: [floatScreen.paintedRect,
                                       Qt.rect(toolbar.x, toolbar.y, toolbar.width, toolbar.height)]
                                      .concat(moreMenu.visible ? [moreKey.mapToItem(null, moreMenu.x, moreMenu.y, moreMenu.width, moreMenu.height)] : [])
    onInputRectsChanged: if (visible) adbManager.setInputMask(floatWin, inputRects)
    onVisibleChanged: {
        if (!visible) return
        adbManager.setInputMask(floatWin, inputRects)
        if (!replacing) { lastW = width; lastH = height }
    }
}
