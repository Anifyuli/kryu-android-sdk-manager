import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import Kryu

Item {
    id: page

    property int levelFilter: -1 // -1 = all
    property string sourceFilter: "" // "" = all
    property string search: ""
    property bool autoScroll: true

    // LogModel sources, as labels.
    readonly property var sources: ["sdk", "emulator", "devices", "tools", "environment", "app"]
    function sourceName(s) {
        switch (s) {
        case "sdk": return qsTr("SDK")
        case "emulator": return qsTr("Emulator")
        case "devices": return qsTr("Devices")
        case "tools": return qsTr("Tools")
        case "environment": return qsTr("Environment")
        case "app": return qsTr("App")
        }
        return s
    }

    function levelName(level) {
        switch (level) {
        case 0: return qsTr("DEBUG")
        case 1: return qsTr("INFO")
        case 2: return qsTr("WARN")
        case 3: return qsTr("ERROR")
        }
        return "?"
    }

    function levelColor(level) {
        switch (level) {
        case 0: return Theme.textOnSurfaceVariant
        case 1: return Theme.primary
        case 2: return Theme.warning
        case 3: return Theme.error
        }
        return Theme.textOnSurface
    }

    // Filtering happens in C++ (logFilter): new lines add one row instead
    // of rebuilding the list.
    onLevelFilterChanged: logFilter.level = levelFilter
    onSourceFilterChanged: logFilter.source = sourceFilter
    onSearchChanged: logFilter.search = search
    Component.onCompleted: {
        logFilter.level = levelFilter
        logFilter.source = sourceFilter
        logFilter.search = search
        listView.positionViewAtEnd()
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 12

        RowLayout {
            Layout.fillWidth: true
            spacing: 12
            Text {
                text: qsTr("Activity Log")
                color: Theme.textOnSurface
                font.pixelSize: Theme.fontSizeTitle
                font.weight: Font.DemiBold
                Layout.fillWidth: true
            }
            MTextField {
                placeholderText: qsTr("Search the log")
                Layout.preferredWidth: 220
                onTextEdited: page.search = text
            }
            MComboBox {
                Layout.preferredWidth: 170
                model: [qsTr("All Sources")].concat(page.sources.map(s => page.sourceName(s)))
                onActivated: index => page.sourceFilter = index === 0 ? "" : page.sources[index - 1]
                displayText: currentText
            }
            MComboBox {
                model: [qsTr("All Levels"), qsTr("Debug"), qsTr("Info"), qsTr("Warning"), qsTr("Error")]
                currentIndex: 0
                onActivated: function(index) { page.levelFilter = index - 1 }
                displayText: currentText
            }
            MButton {
                text: qsTr("Clear")
                variant: "outlined"
                danger: true
                onClicked: logModel.clear()
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: Theme.radiusLarge
            color: Theme.surface
            border.color: Theme.outlineVariant
            border.width: 1
            clip: true

            ListView {
                id: listView
                anchors.fill: parent
                anchors.margins: 8
                clip: true
                spacing: 2
                model: logFilter
                ScrollBar.vertical: ScrollBar {}
                // Follow new lines while the view is at the end.
                property bool atEnd: true
                onMovementEnded: atEnd = atYEnd
                onCountChanged: if (page.autoScroll && atEnd) Qt.callLater(positionViewAtEnd)

                delegate: Rectangle {
                    required property string time
                    required property int level
                    required property string source
                    required property string message
                    width: ListView.view.width
                    height: logCol.implicitHeight + 8
                    color: "transparent"
                    radius: 4

                    // Width only: the row's height comes from this layout, so
                    // filling the row too made a layout loop that redrew the
                    // page every frame, even with nothing new in the log.
                    RowLayout {
                        id: logCol
                        y: 4
                        width: parent.width
                        spacing: 12

                        Text {
                            text: time
                            color: Theme.textOnSurfaceVariant
                            font.family: Theme.monoFamily
                            font.pixelSize: Theme.fontSizeSmall
                            Layout.preferredWidth: 70
                        }
                        Rectangle {
                            width: 8; height: 8; radius: 4
                            color: page.levelColor(level)
                            Layout.alignment: Qt.AlignVCenter
                        }
                        Text {
                            text: page.levelName(level)
                            color: page.levelColor(level)
                            font.pixelSize: Theme.fontSizeSmall
                            font.weight: Font.DemiBold
                            Layout.preferredWidth: 56
                        }
                        Text {
                            text: page.sourceName(source)
                            color: Theme.textOnSurfaceVariant
                            font.pixelSize: Theme.fontSizeSmall
                            elide: Text.ElideRight
                            Layout.preferredWidth: 84
                        }
                        Text {
                            text: message
                            color: Theme.textOnSurface
                            font.family: Theme.monoFamily
                            font.pixelSize: Theme.fontSizeSmall
                            wrapMode: Text.WrapAnywhere
                            Layout.fillWidth: true
                        }
                    }
                }
            }

            Text {
                anchors.centerIn: parent
                visible: listView.count === 0
                text: logModel.rowCount() > 0 ? qsTr("Nothing matches the filters.") : qsTr("No logs yet.")
                color: Theme.textOnSurfaceVariant
            }
        }
    }
}
