import QtQuick
import QtQuick.Layouts
import Kryu

// Segmented single-choice control (Material 3 style).
Rectangle {
    id: root

    property var options: []
    property int currentIndex: 0
    signal activated(int index)

    implicitHeight: 40
    radius: Theme.radiusFull
    color: Theme.surfaceVariant

    RowLayout {
        anchors.fill: parent
        anchors.margins: 4
        spacing: 4

        Repeater {
            model: root.options
            delegate: Rectangle {
                property var option: modelData
                property int optionIndex: index

                Layout.fillHeight: true
                Layout.preferredWidth: Math.min(segmentLabel.implicitWidth + 28, 160)
                Layout.maximumWidth: 160
                radius: Theme.radiusFull
                color: optionIndex === root.currentIndex ? Theme.primary : "transparent"

                Text {
                    id: segmentLabel
                    anchors.centerIn: parent
                    width: parent.width - 8
                    horizontalAlignment: Text.AlignHCenter
                    text: typeof option === "string" ? option
                         : (option.label !== undefined ? option.label : option)
                    color: optionIndex === root.currentIndex ? Theme.onPrimary : Theme.onSurfaceVariant
                    font.pixelSize: Theme.fontSizeBody
                    font.weight: optionIndex === root.currentIndex ? Font.Medium : Font.Normal
                    elide: Text.ElideRight
                }

                HoverHandler {}
                TapHandler {
                    onTapped: {
                        root.currentIndex = optionIndex
                        root.activated(optionIndex)
                    }
                }
            }
        }
    }
}
