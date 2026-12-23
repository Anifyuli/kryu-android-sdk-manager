import QtQuick
import QtQuick.Controls
import Kryu

// Selector as a pill, the height of MButton. Filled-field colours (neutral
// fill, thin outline, accent only on the arrow) so it never reads as a tonal
// button beside it. The list is the Material popup.
ComboBox {
    id: control

    implicitHeight: Theme.controlHeight
    topInset: 0
    bottomInset: 0
    leftPadding: 16
    rightPadding: 40
    font.pixelSize: Theme.fontSizeBody

    background: Rectangle {
        radius: height / 2
        color: Theme.surfaceContainerHighest
        border.width: 1
        border.color: control.popup.visible ? Theme.primary : Theme.outlineVariant
        opacity: control.enabled ? 1 : 0.5
        Rectangle { // hover / press state layer
            anchors.fill: parent
            radius: parent.radius
            color: Theme.textOnSurface
            opacity: control.pressed || control.popup.visible ? 0.12 : control.hovered ? 0.08 : 0
        }
    }

    contentItem: Text {
        text: control.displayText
        color: Theme.textOnSurface
        font: control.font
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    indicator: Text {
        x: control.width - width - 14
        anchors.verticalCenter: parent.verticalCenter
        text: Theme.iconCodes.expandMore
        rotation: control.popup.visible ? 180 : 0
        color: Theme.primaryText
        font.family: Theme.iconFontFamily
        font.pixelSize: 20
        Behavior on rotation { NumberAnimation { duration: 120 } }
    }
}
