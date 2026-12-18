import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import Kryu

Item {
    id: page

    property int category: 0 // 0 installed, 1 available, 2 updates
    property string searchText: ""
    property var rows: []

    readonly property var categories: [qsTr("Installed"), qsTr("Available"), qsTr("Updates")]

    function sourceList() {
        if (category === 0) return sdkManager.installed
        if (category === 1) return sdkManager.available
        return sdkManager.updates
    }

    function rebuild() {
        const needle = searchText.toLowerCase()
        const out = []
        for (const item of sourceList()) {
            if (needle !== "") {
                const hay = (item.path + " " + item.description).toLowerCase()
                if (hay.indexOf(needle) < 0)
                    continue
            }
            out.push(item)
        }
        rows = out
    }

    Component.onCompleted: rebuild()
    onCategoryChanged: rebuild()
    onSearchTextChanged: rebuild()

    Connections {
        target: sdkManager
        function onPackagesChanged() { page.rebuild() }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 12

        // Header
        RowLayout {
            Layout.fillWidth: true
            spacing: 12
            MSegmented {
                options: page.categories
                currentIndex: page.category
                onActivated: function(index) { page.category = index }
            }
            Item { Layout.fillWidth: true }
            MButton {
                text: qsTr("Accept Licenses")
                variant: "tonal"
                enabled: !sdkManager.busy && sdkManager.cmdlineToolsInstalled
                onClicked: sdkManager.acceptLicenses()
            }
            MButton {
                text: qsTr("Update All")
                variant: "tonal"
                enabled: !sdkManager.busy && sdkManager.cmdlineToolsInstalled
                onClicked: sdkManager.update()
            }
            MButton {
                text: qsTr("Refresh")
                variant: "outlined"
                enabled: !sdkManager.busy
                onClicked: sdkManager.refresh()
            }
        }

        // Search
        MTextField {
            Layout.fillWidth: true
            Layout.maximumWidth: 480
            placeholderText: qsTr("Search packages… (e.g. platform-tools, system-images)")
            text: page.searchText
            onTextEdited: page.searchText = text
            enabled: sdkManager.cmdlineToolsInstalled
        }

        // Empty state
        Text {
            visible: !sdkManager.cmdlineToolsInstalled
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignHCenter
            topPadding: 40
            text: qsTr("Command-line tools are not installed.\nOpen the Dashboard to download them.")
            color: Theme.onSurfaceVariant
            horizontalAlignment: Text.AlignHCenter
        }
        Text {
            visible: sdkManager.cmdlineToolsInstalled && page.rows.length === 0 && !sdkManager.busy
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignHCenter
            topPadding: 40
            text: qsTr("No packages match the filter.")
            color: Theme.onSurfaceVariant
            horizontalAlignment: Text.AlignHCenter
        }

        // Package list
        ListView {
            id: listView
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 8
            model: page.rows
            visible: sdkManager.cmdlineToolsInstalled

            delegate: Rectangle {
                required property var modelData
                required property int index

                width: ListView.view.width
                height: 76
                radius: Theme.radiusMedium
                color: Theme.surfaceContainer

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 16
                    anchors.rightMargin: 12
                    spacing: 14

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 4
                        Text {
                            text: modelData.path
                            color: Theme.primary
                            font.family: Theme.monoFamily
                            font.pixelSize: Theme.fontSizeBody
                            elide: Text.ElideMiddle
                            Layout.fillWidth: true
                        }
                        Text {
                            text: modelData.description
                            color: Theme.onSurfaceVariant
                            font.pixelSize: Theme.fontSizeSmall
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                    }
                    MChip {
                        visible: modelData.version !== ""
                        text: modelData.version
                    }
                    MButton {
                        text: page.category === 0 ? qsTr("Uninstall") : qsTr("Install")
                        variant: page.category === 0 ? "outlined" : "filled"
                        enabled: !sdkManager.busy
                        onClicked: {
                            if (page.category === 0)
                                page.confirmUninstall(modelData.path)
                            else
                                sdkManager.install(modelData.path)
                        }
                    }
                }
            }
        }
    }

    // Busy indicator
    Rectangle {
        anchors.bottom: parent.bottom
        width: parent.width
        height: sdkManager.busy ? 3 : 0
        color: Theme.primary
        Behavior on height { NumberAnimation { duration: 150 } }
    }

    function confirmUninstall(path) {
        uninstallDialog.path = path
        uninstallDialog.open()
    }

    Dialog {
        id: uninstallDialog
        property string path: ""
        modal: true
        title: qsTr("Uninstall Package")
        width: 440
        height: 190
        standardButtons: Dialog.Yes | Dialog.No
        onAccepted: sdkManager.uninstall(path)

        contentItem: Text {
            text: qsTr("Remove package %1?").arg(uninstallDialog.path)
            color: Theme.onSurface
            font.pixelSize: Theme.fontSizeBody
            wrapMode: Text.WordWrap
            width: 360
        }
    }
}
