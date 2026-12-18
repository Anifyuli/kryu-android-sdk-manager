import QtQuick
import QtQuick.Layouts
import Kryu
import Kryu.components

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
                                  ? "Command-line tools terpasang"
                                  : "Command-line tools belum terpasang"
                            color: Theme.onSurface
                            font.pixelSize: Theme.fontSizeTitle
                            font.weight: Font.DemiBold
                        }
                    }
                    Text {
                        text: "Android SDK: " + sdkManager.sdkPath
                        color: Theme.onSurfaceVariant
                        font.family: Theme.monoFamily
                        font.pixelSize: Theme.fontSizeSmall
                        elide: Text.ElideMiddle
                        Layout.fillWidth: true
                    }
                    MTextField {
                        visible: sdkManager.downloadProgress >= 0
                        label: "Mengunduh command-line tools… " + sdkManager.downloadProgress + "%"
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
                            text: "Refresh"
                            variant: "tonal"
                            enabled: !sdkManager.busy && sdkManager.cmdlineToolsInstalled
                            onClicked: sdkManager.refresh()
                        }
                        MButton {
                            text: sdkManager.cmdlineToolsInstalled ? "Install Ulang" : "Install Command-line Tools"
                            variant: "outlined"
                            enabled: !sdkManager.busy && sdkManager.downloadProgress < 0
                            onClicked: sdkManager.installCmdlineTools()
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
                        text: appSettings.javaHome !== "" ? appSettings.javaHome : "Belum dikonfigurasi"
                        color: appSettings.javaHome !== "" ? Theme.onSurfaceVariant : Theme.warning
                        font.family: Theme.monoFamily
                        font.pixelSize: Theme.fontSizeSmall
                        elide: Text.ElideMiddle
                        Layout.fillWidth: true
                    }
                    RowLayout {
                        spacing: 10
                        MButton {
                            text: "Deteksi Java"
                            variant: "tonal"
                            onClicked: {
                                const home = envManager.detectJavaHome()
                                if (home !== "") appSettings.javaHome = home
                            }
                        }
                        MButton {
                            text: "Atur Manual"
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
                        MChip { text: avdManager.avds.length + " AVD" }
                    }
                    Text {
                        text: avdManager.avds.length === 0
                              ? "Belum ada AVD. Buat emulator dari menu Emulators."
                              : avdManager.avds.map(a => a.name).join(", ")
                        color: Theme.onSurfaceVariant
                        font.pixelSize: Theme.fontSizeBody
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                    MButton {
                        text: "Buka Emulator Manager"
                        variant: "tonal"
                        onClicked: window.currentPage = 2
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
                        text: "adb, sdkmanager, avdmanager, emulator, java, gradle, flutter, dart, node"
                        color: Theme.onSurfaceVariant
                        font.pixelSize: Theme.fontSizeSmall
                        Layout.fillWidth: true
                    }
                    MButton {
                        text: "Pindai Ulang"
                        variant: "tonal"
                        enabled: !toolDetector.scanning
                        onClicked: toolDetector.refresh()
                    }
                }
            }
        }
    }
}
