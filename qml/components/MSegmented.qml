import QtQuick
import QtQuick.Layouts
import Kryu

// Segmented single-choice control (Material 3 style).
Rectangle {
    id: root

    property var options: []
    property int currentIndex: 0
    signal activated(int index)

    implicitHeight: Theme.controlHeight
    implicitWidth: segRow.implicitWidth + 8
    radius: height / 2
    color: Theme.surfaceVariant
    opacity: enabled ? 1 : 0.5

    // Keyboard: Tab reaches it, Left/Right pick the neighbouring option.
    activeFocusOnTab: enabled
    Accessible.role: Accessible.PageTabList
    Keys.onPressed: e => {
        const step = e.key === Qt.Key_Left ? -1 : e.key === Qt.Key_Right ? 1 : 0
        if (step === 0)
            return
        e.accepted = true
        const i = currentIndex + step
        if (i >= 0 && i < options.length)
            activated(i)
    }
    border.width: activeFocus ? 2 : 0
    border.color: Theme.primary

    RowLayout {
        id: segRow
        anchors.fill: parent
        anchors.margins: 4
        spacing: 4

        Repeater {
            model: root.options
            delegate: Rectangle {
                property var option: modelData
                property int optionIndex: index

                Layout.fillHeight: true
                Layout.preferredWidth: Math.min(segmentLabel.implicitWidth + 32, 180)
                Layout.maximumWidth: 180
                radius: height / 2
                color: optionIndex === root.currentIndex ? Theme.primary : "transparent"

                // Option: a string, or { label, unavailable } where unavailable
                // shows a red ✕ before the label.
                readonly property bool unavailable: typeof option === "object" && option.unavailable === true
                readonly property string label: typeof option === "string" ? option
                                                : (option.label !== undefined ? option.label : option)
                Accessible.role: Accessible.PageTab
                Accessible.name: label
                Accessible.selectable: true
                Accessible.selected: optionIndex === root.currentIndex
                Accessible.onPressAction: if (root.enabled) root.activated(optionIndex)
                Row {
                    id: segmentLabel
                    anchors.centerIn: parent
                    spacing: 4
                    Text {
                        visible: parent.parent.unavailable
                        text: "✕"
                        color: Theme.redOn(parent.parent.color.a > 0 ? parent.parent.color : root.color)
                        font.pixelSize: Theme.fontSizeBody
                        font.weight: Font.DemiBold
                    }
                    Text {
                        width: Math.min(implicitWidth, 172 - x)
                        text: parent.parent.label
                        color: optionIndex === root.currentIndex ? Theme.textOnPrimary : Theme.textOnSurfaceVariant
                        font.pixelSize: Theme.fontSizeBody
                        font.weight: optionIndex === root.currentIndex ? Font.Medium : Font.Normal
                        elide: Text.ElideRight
                    }
                }

                HoverHandler { cursorShape: Qt.PointingHandCursor }
                TapHandler {
                    onTapped: {
                        if (!root.enabled)
                            return
                        // Only tell: the page's currentIndex binding shows the
                        // choice (assigning it here would break that binding).
                        root.activated(optionIndex)
                    }
                }
            }
        }
    }
}
