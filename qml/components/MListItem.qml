import QtQuick
import QtQuick.Layouts
import Kryu

// Single-line list item: optional leading glyph, title + subtitle, trailing slot.
// The selection pill is inset and uses the accent container color.
Rectangle {
    id: root

    property string title: ""
    property string subtitle: ""
    property string glyph: ""
    property bool selected: false
    // Selected in the full accent colour instead of its pale container.
    property bool accentSelected: false
    readonly property color selectedText: accentSelected ? Theme.textOnPrimary : Theme.textOnPrimaryContainer
    property bool showDivider: true
    signal clicked()

    // Children declared inside <MListItem> go to the trailing slot.
    default property alias trailingContent: slot.data

    property int minimumHeight: 44
    implicitHeight: Math.max(minimumHeight, row.implicitHeight + 20)
    width: ListView.view ? ListView.view.width : implicitWidth
    color: "transparent"
    radius: Theme.radiusMedium

    property bool hovered: hoverHandler.hovered

    // Keyboard and screen readers: Tab reaches it, Space/Enter open it.
    activeFocusOnTab: true
    Accessible.role: Accessible.ListItem
    Accessible.name: subtitle !== "" ? title + ", " + subtitle : title
    Accessible.selectable: true
    Accessible.selected: selected
    Accessible.onPressAction: clicked()
    Keys.onPressed: e => {
        if (e.key === Qt.Key_Space || e.key === Qt.Key_Return || e.key === Qt.Key_Enter) {
            if (!e.isAutoRepeat) clicked()
            e.accepted = true
        }
    }
    border.width: activeFocus ? 2 : 0
    border.color: Theme.primary

    // Inset state layer: selection pill + hover wash share the same margins.
    Rectangle {
        anchors.fill: parent
        radius: height / 2
        // "No wash" is the hover colour at alpha 0, not "transparent": that
        // is black at alpha 0, and fading from it passed through a dark grey
        // (a flicker on every hover in and out).
        readonly property color wash: Theme.surfaceContainerHigh
        color: root.selected ? (root.accentSelected ? Theme.primary : Theme.primaryContainer)
                             : (root.hovered ? wash : Qt.rgba(wash.r, wash.g, wash.b, 0))
        Behavior on color { ColorAnimation { duration: 120 } }
    }

    HoverHandler { id: hoverHandler; cursorShape: Qt.PointingHandCursor }
    TapHandler { onTapped: root.clicked() }

    RowLayout {
        id: row
        anchors.fill: parent
        // Icon only (e.g. the folded sidebar): centre the glyph.
        readonly property bool iconOnly: root.title === "" && root.subtitle === "" && root.glyph !== ""
        anchors.leftMargin: iconOnly ? Math.max(0, (root.width - 22) / 2) : 16
        anchors.rightMargin: iconOnly ? 0 : 16
        spacing: 14

        Text {
            visible: root.glyph !== ""
            text: root.glyph
            color: root.selected ? root.selectedText : Theme.textOnSurfaceVariant
            font.family: Theme.iconFontFamily
            font.pixelSize: 22
            Layout.alignment: Qt.AlignVCenter
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2
            Text {
                text: root.title
                color: root.selected ? root.selectedText : Theme.textOnSurface
                font.pixelSize: Theme.fontSizeBody
                font.weight: root.selected ? Font.DemiBold : Font.Medium
                elide: Text.ElideRight
                Layout.fillWidth: true
            }
            Text {
                visible: root.subtitle !== ""
                text: root.subtitle
                color: root.selected ? root.selectedText : Theme.textOnSurfaceVariant
                font.pixelSize: Theme.fontSizeSmall
                elide: Text.ElideMiddle
                Layout.fillWidth: true
            }
        }
        RowLayout {
            id: slot
            Layout.alignment: Qt.AlignVCenter
            spacing: 8
        }
    }

    Rectangle {
        visible: root.showDivider
        anchors.bottom: parent.bottom
        anchors.leftMargin: 16
        anchors.rightMargin: 16
        height: 1
        color: Theme.outlineVariant
        opacity: 0.5
    }
}
