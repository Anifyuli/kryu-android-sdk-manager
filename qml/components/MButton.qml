import QtQuick
import QtQuick.Layouts
import Kryu

// Material 3 button. Variants: "filled" | "tonal" | "outlined" | "text".
Rectangle {
    id: root

    property string text: ""
    property string variant: "filled" // filled | tonal | outlined | text
    property bool busy: false
    property int horizontalPadding: 20
    property int buttonHeight: 40
    signal clicked()

    property bool hovered: hoverHandler.hovered

    implicitWidth: row.implicitWidth + horizontalPadding * 2
    implicitHeight: buttonHeight
    radius: Theme.radiusFull
    clip: true

    color: {
        if (!enabled || busy)
            return Qt.rgba(0, 0, 0, 0.12)
        if (hoverHandler.hovered) {
            if (variant === "filled") return Qt.darker(Theme.primary, 1.08)
            if (variant === "tonal") return Qt.darker(Theme.secondaryContainer, 1.05)
        }
        if (variant === "filled") return Theme.primary
        if (variant === "tonal") return Theme.secondaryContainer
        if (variant === "outlined") return "transparent"
        return "transparent" // text
    }

    border.color: variant === "outlined" ? Theme.outline : "transparent"
    border.width: variant === "outlined" ? 1 : 0

    opacity: enabled ? 1.0 : 0.6

    RowLayout {
        id: row
        anchors.centerIn: parent
        spacing: 8

        Text {
            visible: root.busy
            text: "…"
            color: root.variant === "filled" ? Theme.onPrimary : Theme.primary
            font.pixelSize: Theme.fontSizeBody
        }
        Text {
            text: root.text
            color: {
                if (root.variant === "filled") return Theme.onPrimary
                if (root.variant === "tonal") return Theme.onSecondaryContainer
                return Theme.primary
            }
            font.pixelSize: Theme.fontSizeBody
            font.weight: Font.Medium
            elide: Text.ElideRight
            Layout.maximumWidth: 320
        }
    }

    HoverHandler { id: hoverHandler }
    TapHandler {
        enabled: root.enabled && !root.busy
        onTapped: root.clicked()
    }
}
