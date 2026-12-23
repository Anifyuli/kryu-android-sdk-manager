import QtQuick
import Kryu

// Small label. A tone gives status chips one look across the app:
//   success  installed / active / configured (green, check)
//   update   an update is available (amber, arrow up)
//   warning  needs attention (amber, warning sign)
//   neutral  not installed / not set (outline only)
// Without a tone, chipColor/textColor/glyph apply as given.
Rectangle {
    id: root

    property string text: ""
    property string glyph: "" // optional leading Material icon
    property string tone: ""
    property color chipColor: Theme.secondaryContainer
    property color textColor: Theme.textOnSecondaryContainer
    property int horizontalPadding: 10

    readonly property color fg: tone === "success" ? Theme.textOnSuccessContainer
        : tone === "update" || tone === "warning" ? Theme.textOnTertiaryContainer
        : tone === "neutral" ? Theme.textOnSurfaceVariant
        : textColor
    readonly property string icon: glyph !== "" ? glyph
        : tone === "success" ? Theme.iconCodes.checkCircle
        : tone === "update" ? Theme.iconCodes.arrowUpward
        : tone === "warning" ? Theme.iconCodes.warningIcon
        : ""

    implicitWidth: row.width + horizontalPadding * 2
    implicitHeight: 24
    radius: height / 2
    color: tone === "success" ? Theme.successContainer
        : tone === "update" || tone === "warning" ? Theme.tertiaryContainer
        : tone === "neutral" ? "transparent"
        : chipColor
    border.width: tone === "neutral" ? 1 : 0
    border.color: Theme.outlineVariant

    Row {
        id: row
        anchors.centerIn: parent
        spacing: 4
        Text {
            visible: root.icon !== ""
            anchors.verticalCenter: parent.verticalCenter
            text: root.icon
            color: root.fg
            font.family: Theme.iconFontFamily
            font.pixelSize: 14
        }
        Text {
            id: label
            anchors.verticalCenter: parent.verticalCenter
            text: root.text
            color: root.fg
            font.pixelSize: Theme.fontSizeSmall
            elide: Text.ElideRight
            width: Math.min(implicitWidth, 240)
        }
    }
}
