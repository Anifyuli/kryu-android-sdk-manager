import QtQuick
import Kryu

Rectangle {
    id: root

    property string text: ""
    property color chipColor: Theme.secondaryContainer
    property color textColor: Theme.onSecondaryContainer
    property int horizontalPadding: 10

    implicitWidth: label.implicitWidth + horizontalPadding * 2
    implicitHeight: label.implicitHeight + 6
    radius: Theme.radiusFull
    color: chipColor

    Text {
        id: label
        anchors.centerIn: parent
        text: root.text
        color: root.textColor
        font.pixelSize: Theme.fontSizeSmall
        elide: Text.ElideRight
        width: Math.min(implicitWidth, 240)
        horizontalAlignment: Text.AlignHCenter
    }
}
