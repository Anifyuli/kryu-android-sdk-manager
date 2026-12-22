import QtQuick
import Kryu

// Theme-aware checkbox. `partial` draws the indeterminate dash (used by
// tree group rows when only some children are selected).
Rectangle {
    id: root

    property bool checked: false
    property bool partial: false
    signal toggled()

    readonly property bool filled: checked || partial

    implicitWidth: 20
    implicitHeight: 20
    radius: 4
    color: filled ? Theme.primary : "transparent"
    border.width: filled ? 0 : 2
    border.color: Theme.textOnSurfaceVariant
    opacity: enabled ? 1.0 : 0.38

    Text {
        anchors.centerIn: parent
        visible: root.filled
        text: root.checked ? Theme.iconCodes.check : "\uE15B" // remove (dash)
        color: Theme.textOnPrimary
        font.family: Theme.iconFontFamily
        font.pixelSize: 16
    }

    TapHandler {
        enabled: root.enabled
        onTapped: {
            root.checked = !root.checked
            root.toggled()
        }
    }
}
