import QtQuick
import QtQuick.Layouts
import QtQuick.Dialogs
import Kryu

Item {
    id: page

    function refreshAll() {
        sdkManager.refresh()
        avdManager.refresh()
        toolDetector.refresh()
    }

    Component.onCompleted: refreshAll()

    Flickable {
        anchors.fill: parent
        contentHeight: grid.implicitHeight + 32
        clip: true

        GridLayout {
            id: grid
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: 16
            columns: width > 1000 ? 2 : 1
            columnSpacing: 16
            rowSpacing: 16

            // --- SDK status card ---
            MCard {
                Layout.fillWidth: true
                ColumnLayout {
                    spacing: 10
                    RowLayout {
                        spacing: 10
                        Rectangle {
                            width: 12; height: 12; radius: 6
                            color: sdkManager.cmdlineToolsInstalled ? Theme.success : Theme.error
                            Layout.alignment: Qt.AlignVCenter
                        }
                        Text {
                            text: sdkManager.cmdlineToolsInstalled
                                  ? qsTr("Command-line tools installed")
                                  : qsTr("Command-line tools not installed")
                            color: Theme.onSurface
                            font.pixelSize: Theme.fontSizeTitle
                            font.weight: Font.DemiBold
                        }
                    }
                    Text {
                        text: qsTr("Android SDK: %1").arg(sdkManager.sdkPath)
                        color: Theme.onSurfaceVariant
                        font.family: Theme.monoFamily
                        font.pixelSize: Theme.fontSizeSmall
                        elide: Text.ElideMiddle
                        Layout.fillWidth: true
                    }
                    MTextField {
                        visible: sdkManager.downloadProgress >= 0
                        label: qsTr("Downloading command-line tools… %1%").arg(sdkManager.downloadProgress)
                        text: ""
                        readOnly: true
                        Layout.fillWidth: true
                    }
                    Rectangle {
                        visible: sdkManager.downloadProgress >= 0
                        Layout.fillWidth: true
                        height: 6
                        radius: 3
                        color: Theme.surfaceVariant
                        Rectangle {
                            width: parent.width * Math.max(0, sdkManager.downloadProgress) / 100
                            height: parent.height
                            radius: 3
                            color: Theme.primary
                        }
                    }
                    RowLayout {
                        spacing: 10
                        MButton {
                            text: qsTr("Refresh")
                            variant: "tonal"
                            enabled: !sdkManager.busy && sdkManager.cmdlineToolsInstalled
                            onClicked: sdkManager.refresh()
                        }
                        MButton {
                            text: sdkManager.cmdlineToolsInstalled ? qsTr("Reinstall") : qsTr("Install Command-line Tools")
                            variant: "outlined"
                            enabled: !sdkManager.busy && sdkManager.downloadProgress < 0
                            onClicked: sdkManager.installCmdlineTools()
                        }
                        MButton {
                            text: qsTr("Choose Location")
                            variant: "text"
                            onClicked: sdkPickDialog.open()
                        }
                    }
                }
            }

            // --- Java card ---
            MCard {
                Layout.fillWidth: true
                ColumnLayout {
                    spacing: 10
                    Text {
                        text: "Java (JAVA_HOME)"
                        color: Theme.onSurface
                        font.pixelSize: Theme.fontSizeTitle
                        font.weight: Font.DemiBold
                    }
                    Text {
                        text: appSettings.javaHome !== "" ? appSettings.javaHome : qsTr("Not configured")
                        color: appSettings.javaHome !== "" ? Theme.onSurfaceVariant : Theme.warning
                        font.family: Theme.monoFamily
                        font.pixelSize: Theme.fontSizeSmall
                        elide: Text.ElideMiddle
                        Layout.fillWidth: true
                    }
                    RowLayout {
                        spacing: 10
                        MButton {
                            text: qsTr("Detect Java")
                            variant: "tonal"
                            onClicked: {
                                const home = envManager.detectJavaHome()
                                if (home !== "") appSettings.javaHome = home
                            }
                        }
                        MButton {
                            text: qsTr("Set Manually")
                            variant: "text"
                            onClicked: AppState.currentPage = 6
                        }
                    }
                }
            }

            // --- AVD card ---
            MCard {
                Layout.fillWidth: true
                ColumnLayout {
                    spacing: 10
                    RowLayout {
                        spacing: 10
                        Text {
                            text: "Emulator (AVD)"
                            color: Theme.onSurface
                            font.pixelSize: Theme.fontSizeTitle
                            font.weight: Font.DemiBold
                        }
                        MChip { text: qsTr("%1 AVD").arg(avdManager.avds.length) }
                    }
                    Text {
                        text: avdManager.avds.length === 0
                              ? qsTr("No AVD yet. Create an emulator from the Emulators page.")
                              : avdManager.avds.map(a => a.name).join(", ")
                        color: Theme.onSurfaceVariant
                        font.pixelSize: Theme.fontSizeBody
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                    MButton {
                        text: qsTr("Open Emulator Manager")
                        variant: "tonal"
                        onClicked: AppState.currentPage = 2
                    }
                }
            }

            // --- Tools card ---
            MCard {
                Layout.fillWidth: true
                ColumnLayout {
                    spacing: 10
                    RowLayout {
                        spacing: 10
                        Text {
                            text: "Toolchain"
                            color: Theme.onSurface
                            font.pixelSize: Theme.fontSizeTitle
                            font.weight: Font.DemiBold
                        }
                        MChip {
                            text: {
                                let found = 0
                                for (const t of toolDetector.tools)
                                    if (t.installed) found++
                                return found + "/" + toolDetector.tools.length
                            }
                        }
                    }
                    Text {
                        text: qsTr("adb, sdkmanager, avdmanager, emulator, java, gradle, flutter, dart, node")
                        color: Theme.onSurfaceVariant
                        font.pixelSize: Theme.fontSizeSmall
                        Layout.fillWidth: true
                    }
                    MButton {
                        text: qsTr("Rescan")
                        variant: "tonal"
                        enabled: !toolDetector.scanning
                        onClicked: toolDetector.refresh()
                    }
                }
            }
        }
    }

    FolderDialog {
        id: sdkPickDialog
        title: qsTr("Select Android SDK Path")
        currentFolder: "file://" + appSettings.sdkPath
        onAccepted: {
            const folder = selectedFolder.toString().replace("file://", "")
            if (folder !== "") appSettings.sdkPath = folder
        }
    }
}
