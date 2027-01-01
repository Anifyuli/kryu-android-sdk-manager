import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Kryu

// Material 3 button. Variants: "filled" | "tonal" | "outlined" | "text".
// All variants share one height and one outline geometry so rows line up.
Item {
    id: root

    property string text: ""
    property string glyph: ""
    property string variant: "filled" // filled | tonal | outlined | text
    property bool busy: false
    property bool muted: false // grey icon, like the emulator's own toolbar
    property bool danger: false // destructive action: error colour
    property real glyphRotation: 0
    property string glyphFamily: Theme.iconFontFamily
    property bool compact: false // small chip-like button (quick actions)
    property int horizontalPadding: compact ? 12 : variant === "text" ? 12 : 20
    signal clicked()

    // Keyboard and screen readers: Tab reaches it, Space/Enter press it, and
    // it reads as a button named by its label (icon-only: by its tooltip).
    activeFocusOnTab: enabled && !busy
    Accessible.role: Accessible.Button
    Accessible.name: text !== "" ? text : ToolTip.text
    Accessible.focusable: true
    Accessible.onPressAction: click()
    Keys.onPressed: e => {
        if (e.key === Qt.Key_Space || e.key === Qt.Key_Return || e.key === Qt.Key_Enter) {
            if (!e.isAutoRepeat) click()
            e.accepted = true
        }
    }
    function click() {
        if (!enabled || busy)
            return
        if (glyph === Theme.iconCodes.refresh)
            spinHold.restart()
        clicked()
    }

    readonly property bool hovered: hoverHandler.hovered
    readonly property bool pressed: tapHandler.pressed
    // Many refreshes finish within the click (a rescan, a re-read): busy is
    // never seen. A refresh button spins at least this long, so the click shows.
    readonly property bool spinning: busy || spinHold.running
    Timer { id: spinHold; interval: 700 }
    onBusyChanged: if (busy) spinHold.restart()

    scale: pressed ? 0.96 : 1
    Behavior on scale { NumberAnimation { duration: 90; easing.type: Easing.OutQuad } }

    implicitWidth: Math.max(compact ? 0 : 64, row.implicitWidth + horizontalPadding * 2)
    implicitHeight: compact ? 32 : Theme.controlHeight
    Layout.alignment: Qt.AlignVCenter

    readonly property color contentColor: {
        if (!enabled) return Qt.rgba(Theme.textOnSurface.r, Theme.textOnSurface.g, Theme.textOnSurface.b, 0.38)
        if (variant === "filled") return danger ? Theme.white : Theme.textOnPrimary
        if (variant === "tonal") return Theme.textOnSecondaryContainer
        return muted ? Theme.textOnSurfaceVariant : danger ? Theme.error : Theme.primaryText
    }

    // Fill + state layer in one rectangle (no overlapping children eating
    // the outline's antialiased edge).
    Rectangle {
        id: bg
        anchors.fill: parent
        radius: height / 2
        antialiasing: true
        color: {
            let base
            if (!root.enabled)
                base = (root.variant === "filled" || root.variant === "tonal")
                       ? Qt.rgba(Theme.textOnSurface.r, Theme.textOnSurface.g, Theme.textOnSurface.b, 0.12)
                       : Qt.rgba(0, 0, 0, 0)
            else if (root.variant === "filled") base = root.danger ? Theme.error : Theme.primary
            else if (root.variant === "tonal") base = Theme.secondaryContainer
            else base = Qt.rgba(Theme.primary.r, Theme.primary.g, Theme.primary.b, 0)
            if (!root.enabled) return base
            const layer = root.pressed ? 0.14 : (root.hovered ? 0.08 : 0)
            const c = root.contentColor
            return Qt.rgba(base.r * (1 - layer) + c.r * layer, base.g * (1 - layer) + c.g * layer,
                           base.b * (1 - layer) + c.b * layer, Math.max(base.a, layer))
        }
        // Text buttons with a label get a light outline too: no button is
        // bare text. Icon-only ones (toolbars) stay plain.
        border.width: root.variant === "outlined" || (root.variant === "text" && root.text !== "") ? 1 : 0
        border.color: !root.enabled ? Theme.outlineVariant
                      : root.danger ? Qt.rgba(Theme.error.r, Theme.error.g, Theme.error.b, root.variant === "outlined" ? 0.7 : 0.4)
                      : root.variant === "outlined" ? Theme.outline : Theme.outlineVariant
        Behavior on color { ColorAnimation { duration: 100 } }
    }

    RowLayout {
        id: row
        anchors.centerIn: parent
        spacing: 8

        Text {
            id: glyphText
            visible: root.glyph !== "" || root.spinning
            text: root.spinning ? Theme.iconCodes.refresh : root.glyph
            color: root.contentColor
            font.family: root.glyphFamily
            font.pixelSize: root.compact ? 16 : 18
            rotation: root.glyphRotation
            RotationAnimator on rotation {
                running: root.spinning
                from: 0; to: 360; duration: 900; loops: Animation.Infinite
                // The spin stops at whatever angle it reached: finish the turn.
                onStopped: settle.start()
            }
            RotationAnimator {
                id: settle
                target: glyphText
                to: 360
                duration: 220
                easing.type: Easing.OutCubic
                onFinished: glyphText.rotation = Qt.binding(() => root.glyphRotation)
            }
        }
        Text {
            visible: root.text !== "" // icon-only buttons stay centered
            text: root.text
            color: root.contentColor
            font.pixelSize: root.compact ? Theme.fontSizeSmall : Theme.fontSizeBody
            font.weight: Font.Medium
            elide: Text.ElideRight
            Layout.maximumWidth: 320
        }
    }

    HoverHandler { id: hoverHandler; enabled: root.enabled && !root.busy; cursorShape: Qt.PointingHandCursor }
    TapHandler {
        id: tapHandler
        enabled: root.enabled && !root.busy
        onTapped: root.click()
    }
    // Focus ring, shown only when the keyboard focused it (a click takes no focus).
    Rectangle {
        anchors.fill: parent
        anchors.margins: -3
        radius: height / 2
        color: "transparent"
        border.width: 2
        border.color: Theme.primary
        visible: root.activeFocus
    }
}
