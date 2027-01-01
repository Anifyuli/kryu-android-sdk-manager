import QtQuick
import Kryu

// Theme-aware checkbox. `partial` draws the indeterminate dash (used by
// tree group rows when only some children are selected). `removing` marks a
// selection that deletes something: an X in the error colour, not a tick.
Rectangle {
    id: root

    property bool checked: false
    property bool partial: false
    property bool removing: false
    // Asks for the other state: the user sets checked (usually through its
    // binding). The box doesn't flip itself, which would break that binding.
    signal toggled()

    readonly property bool filled: checked || partial

    implicitWidth: 20
    implicitHeight: 20
    radius: 4
    color: !filled ? "transparent" : removing && checked ? Theme.error : Theme.primary
    border.width: filled ? 0 : 2
    border.color: Theme.textOnSurfaceVariant
    opacity: enabled ? 1.0 : 0.38

    // Keyboard and screen readers. Its label is a Text beside it: set
    // Accessible.name where it is used.
    activeFocusOnTab: enabled
    Accessible.role: Accessible.CheckBox
    Accessible.checkable: true
    Accessible.checked: checked
    Accessible.onToggleAction: toggled()
    Accessible.onPressAction: toggled()
    Keys.onPressed: e => {
        if (e.key === Qt.Key_Space) {
            if (!e.isAutoRepeat) toggled()
            e.accepted = true
        }
    }
    Rectangle {
        anchors.fill: parent
        anchors.margins: -3
        radius: 6
        color: "transparent"
        border.width: 2
        border.color: Theme.primary
        visible: root.activeFocus
    }

    Text {
        anchors.centerIn: parent
        visible: root.filled
        text: !root.checked ? "\uE15B" // remove (dash)
              : root.removing ? Theme.iconCodes.close : Theme.iconCodes.check
        color: root.removing && root.checked ? (Theme.darkMode ? "#601410" : "#FFFFFF") : Theme.textOnPrimary
        font.family: Theme.iconFontFamily
        font.pixelSize: 16
    }

    TapHandler {
        enabled: root.enabled
        onTapped: root.toggled()
    }
}
