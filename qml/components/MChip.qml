import QtQuick
import Kryu

Rectangle {
    id: root

    property string text: ""
    property string glyph: "" // optional leading Material icon
    property color chipColor: Theme.secondaryContainer
    property color textColor: Theme.textOnSecondaryContainer
    property int horizontalPadding: 10

    implicitWidth: row.width + horizontalPadding * 2
    implicitHeight: 24
    radius: height / 2
    color: chipColor

    Row {
        id: row
        anchors.centerIn: parent
        spacing: 4
        Text {
            visible: root.glyph !== ""
            anchors.verticalCenter: parent.verticalCenter
            text: root.glyph
            color: root.textColor
            font.family: Theme.iconFontFamily
            font.pixelSize: 14
        }
        Text {
            id: label
            anchors.verticalCenter: parent.verticalCenter
            text: root.text
            color: root.textColor
            font.pixelSize: Theme.fontSizeSmall
            elide: Text.ElideRight
            width: Math.min(implicitWidth, 240)
        }
    }
}
