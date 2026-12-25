import QtQuick
import Kryu

// A slippy map from OpenStreetMap's tiles (Web Mercator, 256 px). Drag to
// pan, wheel or +/- to zoom, click to pick a point. Tiles are fetched only
// while `active`; the QML network factory (main.cpp) names Kryu in the
// User-Agent and caches them, as OSM's tile usage policy asks.
Item {
    id: map

    property bool active: true
    property real lat: 37.4219983 // the emulator's own default location
    property real lon: -122.084
    property int zoom: 12
    property real markerLat: NaN
    property real markerLon: NaN
    signal picked(real lat, real lon)

    clip: true

    readonly property real maxLat: 85.05112878
    function world(z) { return Math.pow(2, z) * 256 }
    function lonToX(lo, z) { return (lo + 180) / 360 * world(z) }
    function latToY(la, z) {
        const r = Math.max(-maxLat, Math.min(maxLat, la)) * Math.PI / 180
        return (1 - Math.log(Math.tan(r) + 1 / Math.cos(r)) / Math.PI) / 2 * world(z)
    }
    function xToLon(x, z) { return ((x / world(z) * 360 - 180) % 360 + 540) % 360 - 180 }
    function yToLat(y, z) {
        const n = Math.PI - 2 * Math.PI * y / world(z)
        return 180 / Math.PI * Math.atan((Math.exp(n) - Math.exp(-n)) / 2)
    }
    function centerOn(la, lo) { lat = Math.max(-maxLat, Math.min(maxLat, la)); lon = lo }
    function zoomAt(z, px, py) { // keeps the point under (px, py) in place
        z = Math.max(2, Math.min(19, z))
        if (z === zoom) return
        const la = yToLat(oy + py, zoom), lo = xToLon(ox + px, zoom)
        const cx = lonToX(lo, z) - (px - width / 2), cy = latToY(la, z) - (py - height / 2)
        zoom = z
        centerOn(yToLat(cy, z), xToLon(cx, z))
    }

    // World pixel at the map's top left.
    readonly property real ox: lonToX(lon, zoom) - width / 2
    readonly property real oy: latToY(lat, zoom) - height / 2
    readonly property var tiles: {
        if (!active || width <= 0 || height <= 0) return []
        const n = Math.pow(2, zoom), out = []
        const y0 = Math.max(0, Math.floor(oy / 256)), y1 = Math.min(n - 1, Math.floor((oy + height) / 256))
        for (let ty = y0; ty <= y1; ++ty)
            for (let tx = Math.floor(ox / 256); tx <= Math.floor((ox + width) / 256); ++tx)
                out.push({ x: tx, y: ty, z: zoom, wrapped: ((tx % n) + n) % n })
        return out
    }

    Rectangle { anchors.fill: parent; color: Theme.surfaceContainerHigh }

    Repeater {
        model: map.tiles
        Image {
            required property var modelData
            x: modelData.x * 256 - map.ox
            y: modelData.y * 256 - map.oy
            width: 256
            height: 256
            asynchronous: true
            source: modelData.z === map.zoom
                    ? "https://tile.openstreetmap.org/%1/%2/%3.png".arg(modelData.z).arg(modelData.wrapped).arg(modelData.y) : ""
        }
    }

    Text { // the picked point: the pin's tip on it
        visible: !isNaN(map.markerLat) && !isNaN(map.markerLon)
        text: Theme.iconCodes.location
        font.family: Theme.iconFontFamily
        font.pixelSize: 36
        color: Theme.primary
        style: Text.Outline
        styleColor: "white"
        x: map.lonToX(map.markerLon, map.zoom) - map.ox - width / 2
        y: map.latToY(map.markerLat, map.zoom) - map.oy - height + 4
    }

    MouseArea {
        anchors.fill: parent
        cursorShape: drag ? Qt.ClosedHandCursor : Qt.CrossCursor
        property bool drag: false
        property real px
        property real py
        property real startX
        property real startY
        onPressed: mouse => { drag = false; px = mouse.x; py = mouse.y; startX = map.ox + map.width / 2; startY = map.oy + map.height / 2 }
        onPositionChanged: mouse => {
            if (!drag && Math.abs(mouse.x - px) + Math.abs(mouse.y - py) < 6) return
            drag = true
            map.centerOn(map.yToLat(startY - (mouse.y - py), map.zoom), map.xToLon(startX - (mouse.x - px), map.zoom))
        }
        onReleased: mouse => {
            if (!drag)
                map.picked(map.yToLat(map.oy + mouse.y, map.zoom), map.xToLon(map.ox + mouse.x, map.zoom))
            drag = false
        }
        onWheel: wheel => map.zoomAt(map.zoom + (wheel.angleDelta.y > 0 ? 1 : -1), wheel.x, wheel.y)
    }

    Column {
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 8
        spacing: 4
        Repeater {
            model: [{ t: "+", d: 1 }, { t: "−", d: -1 }]
            Rectangle {
                required property var modelData
                width: 32; height: 32; radius: 8
                color: zoomArea.containsMouse ? Theme.surfaceContainerHighest : Theme.surfaceContainer
                border.color: Theme.outlineVariant
                Text { anchors.centerIn: parent; text: parent.modelData.t; color: Theme.textOnSurface; font.pixelSize: 18 }
                MouseArea {
                    id: zoomArea
                    anchors.fill: parent
                    hoverEnabled: true
                    onClicked: map.zoomAt(map.zoom + parent.modelData.d, map.width / 2, map.height / 2)
                }
            }
        }
    }

    Rectangle { // attribution, which OSM's tile usage policy requires
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        width: credit.implicitWidth + 10
        height: credit.implicitHeight + 4
        color: Qt.rgba(1, 1, 1, 0.8)
        Text {
            id: credit
            anchors.centerIn: parent
            text: "© <a href=\"https://www.openstreetmap.org/copyright\">OpenStreetMap</a> contributors"
            textFormat: Text.StyledText
            linkColor: "#1a5fb4"
            color: "#333333"
            font.pixelSize: 11
            onLinkActivated: link => Qt.openUrlExternally(link)
        }
    }
}
