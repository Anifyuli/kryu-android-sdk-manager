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

    // Role values mirror LogModel::Roles (Qt::UserRole = 256).
    readonly property int roleLevel: 257
    readonly property int roleMessage: 258
    readonly property int roleTime: 259
    readonly property int roleSource: 260

    function filteredRows() {
        const out = []
        const needle = search.trim().toLowerCase()
        for (let i = 0; i < logModel.rowCount(); i++) {
            const idx = logModel.index(i, 0)
            if (levelFilter >= 0 && logModel.data(idx, roleLevel) !== levelFilter)
                continue
            const source = logModel.data(idx, roleSource)
            if (sourceFilter !== "" && source !== sourceFilter)
                continue
            const message = logModel.data(idx, roleMessage)
            if (needle !== "" && message.toLowerCase().indexOf(needle) < 0)
                continue
            out.push({ time: logModel.data(idx, roleTime), level: logModel.data(idx, roleLevel),
                       source: source, message: message })
        }
        return out
    }

    property var rows: []

    function rebuild() {
        rows = filteredRows()
        if (autoScroll)
            listView.positionViewAtEnd()
    }

    Component.onCompleted: rebuild()
    onLevelFilterChanged: rebuild()
    onSourceFilterChanged: rebuild()
    onSearchChanged: rebuild()

    Connections {
        target: logModel
        function onRowsInserted() { page.rebuild() }
        function onRowsRemoved() { page.rebuild() }
        function onModelReset() { page.rebuild() }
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
                variant: "tonal"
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
                model: page.rows
                ScrollBar.vertical: ScrollBar {}

                delegate: Rectangle {
                    required property var modelData
                    width: ListView.view.width
                    height: logCol.implicitHeight + 8
                    color: "transparent"
                    radius: 4

                    RowLayout {
                        id: logCol
                        anchors.fill: parent
                        spacing: 12

                        Text {
                            text: modelData.time
                            color: Theme.textOnSurfaceVariant
                            font.family: Theme.monoFamily
                            font.pixelSize: Theme.fontSizeSmall
                            Layout.preferredWidth: 70
                        }
                        Rectangle {
                            width: 8; height: 8; radius: 4
                            color: page.levelColor(modelData.level)
                            Layout.alignment: Qt.AlignVCenter
                        }
                        Text {
                            text: page.levelName(modelData.level)
                            color: page.levelColor(modelData.level)
                            font.pixelSize: Theme.fontSizeSmall
                            font.weight: Font.DemiBold
                            Layout.preferredWidth: 56
                        }
                        Text {
                            text: page.sourceName(modelData.source)
                            color: Theme.textOnSurfaceVariant
                            font.pixelSize: Theme.fontSizeSmall
                            elide: Text.ElideRight
                            Layout.preferredWidth: 84
                        }
                        Text {
                            text: modelData.message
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
                visible: page.rows.length === 0
                text: logModel.rowCount() > 0 ? qsTr("Nothing matches the filters.") : qsTr("No logs yet.")
                color: Theme.textOnSurfaceVariant
            }
        }
    }
}
