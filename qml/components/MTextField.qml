import QtQuick
import QtQuick.Layouts
import Kryu

// Labelled text field with an outlined Material-style box.
ColumnLayout {
    id: root

    property string label: ""
    property alias text: input.text
    property alias placeholderText: input.placeholderText
    property alias readOnly: input.readOnly
    property alias echoMode: input.echoMode
    property alias color: input.color
    property alias font: input.font
    property alias selectByMouse: input.selectByMouse
    property int contentHeight: 44
    signal textEdited()
    signal accepted()

    spacing: 6
    implicitWidth: 220

    Text {
        visible: root.label !== ""
        text: root.label
        color: Theme.onSurfaceVariant
        font.pixelSize: Theme.fontSizeSmall
    }

    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: root.contentHeight
        radius: Theme.radiusSmall
        color: input.activeFocus ? Theme.surfaceContainerHigh : Theme.surface
        border.color: input.activeFocus ? Theme.primary : Theme.outlineVariant
        border.width: input.activeFocus ? 2 : 1

        TextInput {
            id: input
            anchors.fill: parent
            anchors.leftMargin: 14
            anchors.rightMargin: 14
            verticalAlignment: TextInput.AlignVCenter
            color: Theme.onSurface
            font.pixelSize: Theme.fontSizeBody
            clip: true
            onTextEdited: root.textEdited()
            onAccepted: root.accepted()
        }
    }
}
