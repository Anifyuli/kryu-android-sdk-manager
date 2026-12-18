import QtQuick
import QtQuick.Layouts
import Kryu

Rectangle {
    id: root

    property int padding: 16
    property color cardColor: Theme.surfaceContainer

    implicitWidth: col.implicitWidth + padding * 2
    implicitHeight: col.implicitHeight + padding * 2
    radius: Theme.radiusLarge
    color: cardColor

    ColumnLayout {
        id: col
        anchors.fill: parent
        anchors.margins: root.padding
        spacing: 8
    }

    default property alias content: col.data
}
