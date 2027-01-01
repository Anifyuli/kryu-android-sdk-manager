import QtQuick
import QtQuick.Window
import Kryu

// A device screen inside its emulator skin frame. Used by the Devices page
// and the floating window. Shows streamed (scrcpy) or screencap frames from
// the "adbscreen" image provider; forwards touch, drag and scroll.
Item {
    id: root

    property string serial: ""
    property var layout: ({})        // AdbManager.skinLayout()
    property bool dragWindow: false  // pressing the frame moves the window
    // Who mirrors this device: adbManager, or a pop-out's own manager
    // (adbManager.createMirror()), so several devices can show at once.
    property var manager: adbManager

    readonly property bool streaming: root.manager.mirrorMode === "stream"
    property int frameNo: 0
    Connections {
        target: root.manager
        function onFrameReady(serial, frame) { if (serial === root.serial) root.frameNo = frame }
    }
    // Frame numbers belong to one device: start over when it changes, so we
    // never ask the provider for another device's frame.
    onSerialChanged: { frameNo = 0; deviceRotation = 1 }
    Connections {
        target: root.manager
        function onMirroringChanged() { if (root.manager.mirroring !== root.serial) root.frameNo = 0 }
    }

    // Size of the device picture in device pixels.
    readonly property real srcW: shot.implicitWidth
    readonly property real srcH: shot.implicitHeight
    readonly property bool hasPicture: srcW > 0 && srcH > 0
    // Device rotation (quarter turns counter-clockwise), from Kryu's rotate
    // buttons. ponytail: rotations made on the device itself aren't seen;
    // a landscape picture then assumes "turned left" (1), the usual way.
    property int deviceRotation: 1
    Connections {
        target: root.manager
        function onRotationChanged(serial, r) { if (serial === root.serial) root.deviceRotation = r }
    }
    readonly property bool framed: layout.width !== undefined && hasPicture
    // The screen's orientation differs from the frame's: the whole device
    // turns a quarter, like a real phone held sideways.
    readonly property bool turned: framed && (layout.displayWidth > layout.displayHeight) !== (srcW > srcH)
    readonly property real turnAngle: !turned ? 0 : deviceRotation === 3 ? 90 : -90
    // The picture as seen in the frame's own orientation.
    readonly property real effW: turned ? srcH : srcW
    readonly property real effH: turned ? srcW : srcH
    // The frame's display area is resized to the screen's aspect (one side
    // kept), and the frame art stretches with it: no black bars.
    readonly property real dispW0: framed ? layout.displayWidth : 0
    readonly property real dispH0: framed ? layout.displayHeight : 0
    // Only the long side changes: cameras and notches sit across the short
    // side's middle, so stretching that way would squash them into ovals.
    readonly property bool portrait: dispH0 >= dispW0
    readonly property real dispW: !framed ? 0 : portrait ? dispW0 : dispH0 * effW / effH
    readonly property real dispH: !framed ? 0 : portrait ? dispW0 * effH / effW : dispH0
    readonly property real natW: framed ? layout.width + dispW - dispW0 : Math.max(1, srcW)
    readonly property real natH: framed ? layout.height + dispH - dispH0 : Math.max(1, srcH)
    // On screen (after turning).
    readonly property real boxW: turned ? natH : natW
    readonly property real boxH: turned ? natW : natH
    readonly property real k: Math.min(width / boxW, height / boxH)
    // Tell the backend when a new frame is actually on screen (latency stats).
    property int _shown: 0
    Connections {
        target: root.Window.window
        enabled: root.streaming && root.visible
        function onFrameSwapped() {
            if (root.frameNo === root._shown) return
            root._shown = root.frameNo
            root.manager.frameShown()
        }
    }

    // Typing goes to the device once its screen was clicked (stream only).
    Keys.onPressed: e => { if (root.streaming && root.manager.keyboard(e.key, e.modifiers, e.text, true)) e.accepted = true }
    Keys.onReleased: e => { if (root.streaming && root.manager.keyboard(e.key, e.modifiers, e.text, false)) e.accepted = true }

    // Natural aspect, for sizing a window around it.
    readonly property real aspect: boxW / boxH
    // Where the device (frame or bare screen) is drawn, in this item.
    readonly property rect paintedRect: Qt.rect((width - boxW * k) / 2, (height - boxH * k) / 2, boxW * k, boxH * k)

    Text {
        anchors.centerIn: parent
        visible: !root.hasPicture
        text: qsTr("Connecting to screen…")
        color: Theme.textOnSurfaceVariant
    }

    Item {
        id: canvas
        width: root.natW
        height: root.natH
        scale: root.k
        rotation: root.turnAngle
        transformOrigin: Item.TopLeft
        // Turning about the top-left corner swings the canvas out of its box:
        // -90 lifts it up by its (scaled) width, +90 pushes it left.
        x: root.paintedRect.x + (root.turnAngle > 0 ? root.boxW * root.k : 0)
        y: root.paintedRect.y + (root.turnAngle < 0 ? root.boxH * root.k : 0)
        opacity: root.hasPicture ? 1 : 0

        // Press on the frame (not the screen) to move a frameless window.
        MouseArea {
            anchors.fill: parent
            enabled: root.dragWindow
            onPressed: root.Window.window.startSystemMove()
        }

        // Black under the display hole, a bit past its edges: scaled, the
        // screen's edge falls between pixels and the see-through hole in the
        // art (and a transparent pop-out window) would show as a thin seam.
        Rectangle {
            z: -1
            visible: root.framed
            x: screen.x - 2 / root.k; y: screen.y - 2 / root.k
            width: screen.width + 4 / root.k; height: screen.height + 4 / root.k
            color: "black"
        }
        Item {
            id: screen
            z: 1
            x: root.framed ? root.layout.displayX : 0
            y: root.framed ? root.layout.displayY : 0
            width: root.framed ? root.dispW : root.natW
            height: root.framed ? root.dispH : root.natH
            clip: true

            // A screen with another aspect than the frame's display is
            // letterboxed, never stretched.
            Rectangle { anchors.fill: parent; color: "black" }
            Item {
                id: pic
                anchors.centerIn: parent
                readonly property real a: root.hasPicture ? root.srcW / root.srcH : parent.width / parent.height
                // Turned back so the picture stays upright in a turned frame.
                rotation: -root.turnAngle
                readonly property real cw: root.turned ? parent.height : parent.width
                readonly property real ch: root.turned ? parent.width : parent.height
                width: Math.min(cw, ch * a)
                height: Math.min(ch, cw / a)

                Image {
                    id: shot
                    anchors.fill: parent
                    // A hidden instance (page behind the pop-out) loads nothing.
                    source: root.visible && root.frameNo > 0 ? "image://adbscreen/" + root.serial + "?" + root.frameNo : ""
                    cache: false
                    smooth: true
                }

                MouseArea {
                    anchors.fill: parent
                    property point start
                    property double t0
                    // Item coords -> device pixels.
                    function px(x) { return Math.round(x / width * root.srcW) }
                    function py(y) { return Math.round(y / height * root.srcH) }
                    onPressed: m => {
                        root.forceActiveFocus()
                        start = Qt.point(m.x, m.y); t0 = Date.now()
                        if (root.streaming) root.manager.touch(0, px(m.x), py(m.y), root.srcW, root.srcH)
                    }
                    onPositionChanged: m => {
                        if (root.streaming && pressed) root.manager.touch(2, px(m.x), py(m.y), root.srcW, root.srcH)
                    }
                    onReleased: m => {
                        if (root.streaming) {
                            root.manager.touch(1, px(m.x), py(m.y), root.srcW, root.srcH)
                        } else if (Math.hypot(m.x - start.x, m.y - start.y) < 8 / root.k) {
                            root.manager.tap(root.serial, px(m.x), py(m.y))
                        } else {
                            root.manager.swipe(root.serial, px(start.x), py(start.y), px(m.x), py(m.y), Date.now() - t0)
                        }
                    }
                    onWheel: w => root.manager.scroll(px(w.x), py(w.y), root.srcW, root.srcH,
                                                    w.angleDelta.y / 120, w.angleDelta.x / 120)
                }
            }
        }
        // Display mask (rounded corners, cutout), then the device art. Both
        // are 9-sliced: corners, notch and buttons near the ends stay put;
        // only the middle 40% of the body stretches.
        BorderImage {
            z: 2
            visible: root.framed && source !== ""
            x: screen.x; y: screen.y
            width: screen.width; height: screen.height
            source: root.framed && root.layout.mask ? root.layout.mask : ""
            border.left: sourceSize.width * 0.3; border.right: sourceSize.width * 0.3
            border.top: sourceSize.height * 0.3; border.bottom: sourceSize.height * 0.3
            smooth: true
        }
        BorderImage {
            id: body
            // See-through display hole: art goes on top; opaque: under.
            z: root.layout.artOverScreen ? 2 : 0
            visible: root.framed
            x: root.framed ? (root.layout.backgroundX || 0) : 0
            y: root.framed ? (root.layout.backgroundY || 0) : 0
            width: sourceSize.width + root.dispW - root.dispW0
            height: sourceSize.height + root.dispH - root.dispH0
            source: root.framed ? root.layout.background : ""
            // Display position inside the art.
            readonly property real dx: root.framed ? root.layout.displayX - x : 0
            readonly property real dy: root.framed ? root.layout.displayY - y : 0
            border.left: Math.max(0, dx + root.dispW0 * 0.3)
            border.right: Math.max(0, sourceSize.width - dx - root.dispW0 * 0.7)
            border.top: Math.max(0, dy + root.dispH0 * 0.3)
            border.bottom: Math.max(0, sourceSize.height - dy - root.dispH0 * 0.7)
            smooth: true
        }
        BorderImage {
            z: 3
            visible: root.framed && source !== ""
            x: body.x; y: body.y
            width: body.width; height: body.height
            source: root.framed && root.layout.onion ? root.layout.onion : ""
            border.left: body.border.left; border.right: body.border.right
            border.top: body.border.top; border.bottom: body.border.bottom
            smooth: true
        }
    }

    // Screenshot feedback: a camera-style flash, then a short notice.
    property string shotFile: ""
    Connections {
        target: adbManager // screenshots are taken through it
        function onScreenshotSaved(serial, file) {
            if (serial !== root.serial || !root.visible) return
            root.shotFile = file
            flashAnim.restart()
            shotTimer.restart()
        }
    }
    Rectangle {
        id: flash
        x: root.paintedRect.x; y: root.paintedRect.y
        width: root.paintedRect.width; height: root.paintedRect.height
        radius: 12
        color: "white"
        opacity: 0
        NumberAnimation on opacity { id: flashAnim; running: false; from: 0.7; to: 0; duration: 350 }
    }
    Timer { id: shotTimer; interval: 4000; onTriggered: root.shotFile = "" }

    // Files dropped on the screen: an APK installs, anything else is copied
    // to the device's Download folder. The notice below shows how it goes.
    property string dropText: ""
    property bool dropBusy: false
    property bool dropOk: true
    Connections {
        target: adbManager
        function onDropStatus(serial, text, busy, ok) {
            if (serial !== root.serial) return
            root.dropText = text
            root.dropBusy = busy
            root.dropOk = ok
            if (busy) dropTimer.stop(); else dropTimer.restart()
        }
    }
    Timer { id: dropTimer; interval: 6000; onTriggered: root.dropText = "" }
    DropArea {
        id: drop
        x: root.paintedRect.x; y: root.paintedRect.y
        width: root.paintedRect.width; height: root.paintedRect.height
        keys: ["text/uri-list"]
        onDropped: drag => {
            // Local files only: a link dragged from a browser is no file.
            const paths = drag.urls.filter(u => u.toString().startsWith("file:")).map(u => appSettings.toLocalPath(u))
            if (paths.length > 0)
                adbManager.dropFiles(root.serial, paths)
        }
    }
    Rectangle {
        visible: drop.containsDrag
        x: root.paintedRect.x; y: root.paintedRect.y
        width: root.paintedRect.width; height: root.paintedRect.height
        radius: 12
        color: Qt.rgba(0, 0, 0, 0.55)
        border.width: 3
        border.color: Theme.primary
        Column {
            anchors.centerIn: parent
            width: parent.width - 24
            spacing: 8
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: Theme.iconCodes.download
                font.family: Theme.iconFontFamily
                font.pixelSize: 40
                color: "white"
            }
            Text {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                text: qsTr("Drop to install APKs and copy other files to Download")
                color: "white"
                font.pixelSize: Theme.fontSizeBody
            }
        }
    }

    Rectangle {
        visible: root.dropText !== "" && root.shotFile === ""
        anchors.horizontalCenter: parent.horizontalCenter
        y: root.paintedRect.y + root.paintedRect.height - height - 24
        width: dropRow.width + 24
        height: Math.max(36, dropRow.height + 16)
        radius: 18
        color: Theme.surfaceContainerHigh
        border.color: Theme.outlineVariant
        Row {
            id: dropRow
            anchors.centerIn: parent
            spacing: 8
            RingSpinner {
                anchors.verticalCenter: parent.verticalCenter
                width: 18; height: 18
                stroke: 2
                running: root.dropBusy
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                width: Math.min(implicitWidth, root.width - 80)
                wrapMode: Text.WordWrap
                text: root.dropText
                color: root.dropOk ? Theme.textOnSurface : Theme.error
                font.pixelSize: Theme.fontSizeSmall
            }
        }
    }
    Rectangle {
        visible: root.shotFile !== ""
        anchors.horizontalCenter: parent.horizontalCenter
        y: root.paintedRect.y + root.paintedRect.height - height - 24
        width: shotRow.implicitWidth + 24
        height: 36
        radius: 18
        color: Theme.surfaceContainerHigh
        border.color: Theme.outlineVariant
        Row {
            id: shotRow
            anchors.centerIn: parent
            spacing: 10
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("Screenshot saved")
                color: Theme.textOnSurface
                font.pixelSize: Theme.fontSizeSmall
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("Open")
                color: Theme.primaryText
                font.pixelSize: Theme.fontSizeSmall
                font.weight: Font.Medium
                MouseArea {
                    anchors.fill: parent
                    anchors.margins: -8
                    cursorShape: Qt.PointingHandCursor
                    onClicked: { Qt.openUrlExternally("file://" + root.shotFile); root.shotFile = "" }
                }
            }
        }
    }
}
