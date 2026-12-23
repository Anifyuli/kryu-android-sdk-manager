import QtQuick
import QtQuick.Controls
import Kryu

// Material 3 plain tooltip: small dark (inverse) label. By default it sits to
// the right of its parent, centred vertically (for the sidebar rail).
ToolTip {
    id: tip

    delay: 400
    x: parent ? parent.width + 8 : 0
    y: parent ? (parent.height - height) / 2 : 0
    leftPadding: 8
    rightPadding: 8
    topPadding: 4
    bottomPadding: 4
    margins: 4

    contentItem: Text {
        text: tip.text
        color: Theme.surface
        font.pixelSize: Theme.fontSizeSmall
    }
    background: Rectangle {
        color: Theme.textOnSurface
        radius: 4
    }
    enter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: 120 } }
    exit: Transition { NumberAnimation { property: "opacity"; from: 1; to: 0; duration: 80 } }
}
