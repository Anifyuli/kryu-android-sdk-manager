import QtQuick
import QtQuick.Layouts
import Kryu

// Single-line list item: optional leading glyph, title + subtitle, trailing slot.
Rectangle {
    id: root

    property string title: ""
    property string subtitle: ""
    property string glyph: ""
    property bool selected: false
    property bool showDivider: true
    signal clicked()

    // Children declared inside <MListItem> go to the trailing slot.
    default property alias trailingContent: slot.data

    implicitHeight: row.implicitHeight + 20
    width: ListView.view ? ListView.view.width : implicitWidth
    color: hovered ? Theme.surfaceContainerHigh : (selected ? Theme.secondaryContainer : "transparent")
    radius: Theme.radiusMedium

    property bool hovered: hoverHandler.hovered
    HoverHandler { id: hoverHandler }
    TapHandler { onTapped: root.clicked() }

    RowLayout {
        id: row
        anchors.fill: parent
        anchors.leftMargin: 16
        anchors.rightMargin: 16
        spacing: 14

        Text {
            visible: root.glyph !== ""
            text: root.glyph
            color: Theme.primary
            font.family: Theme.iconFontFamily
            font.pixelSize: 22
            Layout.alignment: Qt.AlignVCenter
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2
            Text {
                text: root.title
                color: Theme.onSurface
                font.pixelSize: Theme.fontSizeBody
                font.weight: Font.Medium
                elide: Text.ElideRight
                Layout.fillWidth: true
            }
            Text {
                visible: root.subtitle !== ""
                text: root.subtitle
                color: Theme.onSurfaceVariant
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
