import QtQuick
import QtQuick.Layouts
import Kryu

// Labelled text field with an outlined Material-style box.
ColumnLayout {
    id: root

    property string label: ""
    property string placeholderText: ""
    property alias text: input.text
    property alias readOnly: input.readOnly
    property alias echoMode: input.echoMode
    property alias color: input.color
    property alias font: input.font
    property alias selectByMouse: input.selectByMouse
    property int contentHeight: Theme.controlHeight
    signal textEdited()
    signal accepted()
    signal editingFinished() // Enter, or the field lost focus

    spacing: 6
    implicitWidth: 220

    Text {
        visible: root.label !== ""
        text: root.label
        color: Theme.textOnSurfaceVariant
        font.pixelSize: Theme.fontSizeSmall
        elide: Text.ElideRight
        Layout.fillWidth: true
    }

    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: root.contentHeight
        radius: Theme.radiusSmall
        color: Theme.surface
        border.color: input.activeFocus ? Theme.primary : Theme.outline
        border.width: input.activeFocus ? 2 : 1
        opacity: root.enabled ? 1 : 0.5

        Text {
            anchors.left: parent.left
            anchors.leftMargin: 14
            anchors.right: parent.right
            anchors.rightMargin: 14
            anchors.verticalCenter: parent.verticalCenter
            visible: input.text === "" && root.placeholderText !== ""
            text: root.placeholderText
            color: Theme.textOnSurfaceVariant
            opacity: 0.7
            font.pixelSize: Theme.fontSizeBody
            elide: Text.ElideRight
        }

        TextInput {
            id: input
            anchors.fill: parent
            anchors.leftMargin: 14
            anchors.rightMargin: 14
            enabled: root.enabled
            verticalAlignment: TextInput.AlignVCenter
            color: Theme.textOnSurface
            selectionColor: Theme.primary
            selectedTextColor: Theme.textOnPrimary
            font.pixelSize: Theme.fontSizeBody
            clip: true
            onTextEdited: root.textEdited()
            onAccepted: root.accepted()
            onEditingFinished: root.editingFinished()
        }
    }
}
