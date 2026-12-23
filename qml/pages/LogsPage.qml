import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import Kryu

Item {
    id: page

    property int levelFilter: -1 // -1 = all
    property bool autoScroll: true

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

    function filteredRows() {
        const out = []
        for (let i = 0; i < logModel.rowCount(); i++) {
            const idx = logModel.index(i, 0)
            if (levelFilter >= 0 && logModel.data(idx, roleLevel) !== levelFilter)
                continue
            out.push({
                time: logModel.data(idx, roleTime),
                level: logModel.data(idx, roleLevel),
                message: logModel.data(idx, roleMessage),
            })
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
                text: qsTr("No logs yet.")
                color: Theme.textOnSurfaceVariant
            }
        }
    }
}
