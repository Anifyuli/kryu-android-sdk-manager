import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import QtQuick.Dialogs
import Kryu
import Kryu.components

Item {
    id: page

    property string detectedJava: ""

    Flickable {
        anchors.fill: parent
        contentHeight: contentCol.implicitHeight + 32
        clip: true

        ColumnLayout {
            id: contentCol
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: 16
            spacing: 16
            Layout.maximumWidth: 720

            MCard {
                Layout.fillWidth: true
                ColumnLayout {
                    spacing: 14
                    Text {
                        text: "SDK & Lokasi"
                        color: Theme.onSurface
                        font.pixelSize: Theme.fontSizeTitle
                        font.weight: Font.DemiBold
                    }

                    RowLayout {
                        spacing: 10
                        MTextField {
                            id: sdkPathField
                            label: "Android SDK Path"
                            text: appSettings.sdkPath
                            onTextEdited: appSettings.sdkPath = text
                            Layout.fillWidth: true
                        }
                        MButton {
                            text: "Browse"
                            variant: "tonal"
                            onClicked: sdkDialog.open()
                        }
                    }

                    RowLayout {
                        spacing: 10
                        MTextField {
                            id: javaHomeField
                            label: "Java Home (JAVA_HOME)"
                            placeholderText: "Kosongkan untuk pakai Java sistem"
                            text: appSettings.javaHome
                            onTextEdited: appSettings.javaHome = text
                            Layout.fillWidth: true
                        }
                        MButton {
                            text: "Browse"
                            variant: "tonal"
                            onClicked: javaDialog.open()
                        }
                        MButton {
                            text: "Deteksi"
                            variant: "outlined"
                            onClicked: {
                                const home = envManager.detectJavaHome()
                                if (home !== "") appSettings.javaHome = home
                            }
                        }
                    }

                    ComboBox {
                        visible: envManager.detectJdks().length > 0
                        model: envManager.detectJdks()
                        displayText: "Pilih JDK terdeteksi…"
                        onActivated: function(index) {
                            appSettings.javaHome = envManager.detectJdks()[index].path
                        }
                        delegate: ItemDelegate {
                            required property var modelData
                            width: parent ? parent.width : 300
                            text: modelData.name + " — " + modelData.path
                        }
                    }
                }
            }

            MCard {
                Layout.fillWidth: true
                ColumnLayout {
                    spacing: 14
                    Text {
                        text: "Tampilan"
                        color: Theme.onSurface
                        font.pixelSize: Theme.fontSizeTitle
                        font.weight: Font.DemiBold
                    }
                    RowLayout {
                        spacing: 16
                        Text {
                            text: "Tema"
                            color: Theme.onSurfaceVariant
                            font.pixelSize: Theme.fontSizeBody
                            Layout.preferredWidth: 120
                        }
                        ComboBox {
                            model: ["Sistem", "Terang", "Gelap"]
                            currentIndex: appSettings.theme === "" ? 0
                                          : (appSettings.theme === "light" ? 1 : 2)
                            onActivated: function(index) {
                                appSettings.theme = index === 0 ? "" : (index === 1 ? "light" : "dark")
                            }
                        }
                        Item { Layout.fillWidth: true }
                        MChip { text: "Aksen: warna sistem" }
                    }
                }
            }

            MCard {
                Layout.fillWidth: true
                ColumnLayout {
                    spacing: 14
                    Text {
                        text: "Command-line Tools"
                        color: Theme.onSurface
                        font.pixelSize: Theme.fontSizeTitle
                        font.weight: Font.DemiBold
                    }
                    MTextField {
                        label: "URL Unduhan cmdline-tools (Linux)"
                        text: appSettings.cmdlineToolsUrl
                        onTextEdited: appSettings.cmdlineToolsUrl = text
                        Layout.fillWidth: true
                    }
                    Text {
                        text: "Diunduh dari dl.google.com saat Command-line Tools belum terpasang."
                        color: Theme.onSurfaceVariant
                        font.pixelSize: Theme.fontSizeSmall
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }
                }
            }

            MCard {
                Layout.fillWidth: true
                ColumnLayout {
                    spacing: 8
                    Text {
                        text: "Tentang"
                        color: Theme.onSurface
                        font.pixelSize: Theme.fontSizeTitle
                        font.weight: Font.DemiBold
                    }
                    Text {
                        text: "Kryu Android SDK Manager v" + Qt.application.version
                        color: Theme.onSurfaceVariant
                        font.pixelSize: Theme.fontSizeBody
                    }
                    Text {
                        text: "Kelola Android SDK & emulator tanpa Android Studio.\nBackend: sdkmanager · avdmanager · emulator · JAVA_HOME · ANDROID_HOME"
                        color: Theme.onSurfaceVariant
                        font.pixelSize: Theme.fontSizeSmall
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }
                }
            }
        }
    }

    FolderDialog {
        id: sdkDialog
        title: "Pilih Android SDK Path"
        currentFolder: "file://" + appSettings.sdkPath
        onAccepted: {
            const folder = selectedFolder.toString().replace("file://", "")
            if (folder !== "") appSettings.sdkPath = folder
        }
    }

    FolderDialog {
        id: javaDialog
        title: "Pilih Java Home"
        currentFolder: "file:///usr/lib/jvm"
        onAccepted: {
            const folder = selectedFolder.toString().replace("file://", "")
            if (folder !== "") appSettings.javaHome = folder
        }
    }
}
