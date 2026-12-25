import QtQuick
import QtQuick.Controls
import Kryu

// A Dialog's footer for its standardButtons, drawn like Kryu's own buttons:
// the accepting one filled, the others outlined (Material's are bare text).
//   Dialog { standardButtons: Dialog.Save | Dialog.Cancel; footer: MDialogButtons {} }
DialogButtonBox {
    alignment: Qt.AlignRight
    background: null
    padding: 16
    spacing: 8
    delegate: Button {
        id: b
        readonly property bool filled: DialogButtonBox.buttonRole === DialogButtonBox.AcceptRole
                                       || DialogButtonBox.buttonRole === DialogButtonBox.ApplyRole
        // Discard and the like: the error colour, as Kryu's danger buttons.
        readonly property bool danger: DialogButtonBox.buttonRole === DialogButtonBox.DestructiveRole
        readonly property color ink: !enabled ? Theme.textOnSurfaceVariant
                                     : filled ? Theme.textOnPrimary : danger ? Theme.error : Theme.primaryText
        implicitHeight: Theme.controlHeight
        leftPadding: 20
        rightPadding: 20
        scale: down ? 0.96 : 1
        Behavior on scale { NumberAnimation { duration: 90; easing.type: Easing.OutQuad } }
        contentItem: Text {
            text: b.text
            color: b.ink
            font.pixelSize: Theme.fontSizeBody
            font.weight: Font.Medium
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
        background: Rectangle {
            radius: height / 2
            readonly property real wash: b.down ? 0.14 : b.hovered ? 0.08 : 0
            readonly property color base: b.filled ? Theme.primary : Qt.rgba(Theme.primary.r, Theme.primary.g, Theme.primary.b, 0)
            color: Qt.rgba(base.r * (1 - wash) + b.ink.r * wash, base.g * (1 - wash) + b.ink.g * wash,
                           base.b * (1 - wash) + b.ink.b * wash, Math.max(base.a, wash))
            border.width: b.filled ? 0 : 1
            border.color: b.danger ? Qt.rgba(Theme.error.r, Theme.error.g, Theme.error.b, 0.7) : Theme.outline
            Behavior on color { ColorAnimation { duration: 100 } }
        }
    }
}
