import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import Kryu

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
            anchors.margins: 20
            spacing: 16
            Layout.maximumWidth: 720

            MCard {
                Layout.fillWidth: true
                ColumnLayout {
                    spacing: 14
                    Text {
                        text: qsTr("SDK & Location")
                        color: Theme.textOnSurface
                        font.pixelSize: Theme.fontSizeTitle
                        font.weight: Font.DemiBold
                    }

                    RowLayout {
                        spacing: 10
                        MTextField {
                            id: sdkPathField
                            label: qsTr("Android SDK Path")
                            text: appSettings.sdkPath
                            onTextEdited: appSettings.sdkPath = text
                            Layout.fillWidth: true
                        }
                        MButton {
                            text: qsTr("Browse")
                            variant: "tonal"
                            onClicked: sdkDialog.open()
                        }
                    }

                    RowLayout {
                        spacing: 10
                        MTextField {
                            id: javaHomeField
                            label: qsTr("Java Home (JAVA_HOME)")
                            placeholderText: qsTr("Leave empty to use system Java")
                            text: appSettings.javaHome
                            onTextEdited: appSettings.javaHome = text
                            Layout.fillWidth: true
                        }
                        MButton {
                            text: qsTr("Browse")
                            variant: "tonal"
                            onClicked: javaDialog.open()
                        }
                        MButton {
                            text: qsTr("Detect")
                            variant: "outlined"
                            onClicked: {
                                const home = envManager.detectJavaHome()
                                if (home !== "") appSettings.javaHome = home
                            }
                        }
                    }

                    ComboBox {
                        id: jdkCombo
                        property var jdks: envManager.detectJdks()
                        visible: jdks.length > 0
                        Layout.fillWidth: true
                        model: jdks
                        displayText: qsTr("Select a detected JDK… (%1 found)").arg(jdks.length)
                        onActivated: function(index) {
                            appSettings.javaHome = jdks[index].path
                        }
                        delegate: ItemDelegate {
                            required property var modelData
                            width: jdkCombo.width
                            text: modelData.name + " — " + modelData.path
                        }
                    }

                    RowLayout {
                        spacing: 16
                        Text {
                            text: qsTr("Android tools")
                            color: Theme.textOnSurfaceVariant
                            font.pixelSize: Theme.fontSizeBody
                            Layout.preferredWidth: 120
                        }
                        MSegmented {
                            options: [qsTr("Kryu"), qsTr("System")]
                            currentIndex: appSettings.toolsSource === "system" ? 1 : 0
                            onActivated: function(index) {
                                appSettings.toolsSource = index === 1 ? "system" : "kryu"
                            }
                        }
                        Text {
                            text: appSettings.toolsSource === "system"
                                  ? qsTr("Use sdkmanager/avdmanager/emulator/adb from PATH")
                                  : qsTr("Download and manage tools inside the SDK path")
                            color: Theme.textOnSurfaceVariant
                            font.pixelSize: Theme.fontSizeSmall
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }
                    }
                }
            }

            MCard {
                Layout.fillWidth: true
                ColumnLayout {
                    spacing: 14
                    Text {
                        text: qsTr("Appearance")
                        color: Theme.textOnSurface
                        font.pixelSize: Theme.fontSizeTitle
                        font.weight: Font.DemiBold
                    }
                    RowLayout {
                        spacing: 16
                        Text {
                            text: qsTr("Theme")
                            color: Theme.textOnSurfaceVariant
                            font.pixelSize: Theme.fontSizeBody
                            Layout.preferredWidth: 120
                        }
                        ComboBox {
                            model: [qsTr("System"), qsTr("Light"), qsTr("Dark")]
                            currentIndex: appSettings.theme === "" ? 0
                                          : (appSettings.theme === "light" ? 1 : 2)
                            onActivated: function(index) {
                                appSettings.theme = index === 0 ? "" : (index === 1 ? "light" : "dark")
                            }
                        }
                        Item { Layout.fillWidth: true }
                        MChip { text: qsTr("Accent: system color") }
                    }

                    RowLayout {
                        spacing: 16
                        Text {
                            text: qsTr("Font")
                            color: Theme.textOnSurfaceVariant
                            font.pixelSize: Theme.fontSizeBody
                            Layout.preferredWidth: 120
                        }
                        ComboBox {
                            id: fontCombo
                            Layout.fillWidth: true
                            textRole: "label"
                            model: {
                                const opts = [{ label: qsTr("System default"), family: "" }]
                                for (const f of appSettings.fontFamilies())
                                    opts.push({ label: f, family: f })
                                return opts
                            }
                            currentIndex: {
                                const opts = fontCombo.model
                                for (let i = 0; i < opts.length; i++)
                                    if (opts[i].family === appSettings.fontFamily) return i
                                return 0
                            }
                            onActivated: function(index) {
                                appSettings.fontFamily = fontCombo.model[index].family
                            }
                            displayText: currentText
                        }
                    }

                    RowLayout {
                        spacing: 16
                        Text {
                            text: qsTr("File chooser")
                            color: Theme.textOnSurfaceVariant
                            font.pixelSize: Theme.fontSizeBody
                            Layout.preferredWidth: 120
                        }
                        MSegmented {
                            options: [qsTr("System"), qsTr("Kryu")]
                            currentIndex: appSettings.fileChooser === "kryu" ? 1 : 0
                            onActivated: index => appSettings.fileChooser = index === 1 ? "kryu" : "system"
                        }
                        Text {
                            text: appSettings.fileChooser === "kryu"
                                  ? qsTr("Kryu's own dialog, matching the app's look")
                                  : qsTr("Your desktop's native dialog")
                            color: Theme.textOnSurfaceVariant
                            font.pixelSize: Theme.fontSizeSmall
                            Layout.fillWidth: true
                        }
                    }
                }
            }

            MCard {
                Layout.fillWidth: true
                ColumnLayout {
                    spacing: 14
                    Text {
                        text: qsTr("Command-line Tools")
                        color: Theme.textOnSurface
                        font.pixelSize: Theme.fontSizeTitle
                        font.weight: Font.DemiBold
                    }
                    MTextField {
                        label: qsTr("cmdline-tools download URL")
                        text: appSettings.cmdlineToolsUrl
                        onTextEdited: appSettings.cmdlineToolsUrl = text
                        Layout.fillWidth: true
                    }
                    Text {
                        text: qsTr("Downloaded from dl.google.com when Command-line Tools are not installed yet.")
                        color: Theme.textOnSurfaceVariant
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
                        text: qsTr("About")
                        color: Theme.textOnSurface
                        font.pixelSize: Theme.fontSizeTitle
                        font.weight: Font.DemiBold
                    }
                    RowLayout {
                        spacing: 16
                        Layout.fillWidth: true
                        Image {
                            Layout.preferredWidth: 64
                            Layout.preferredHeight: 64
                            source: "qrc:/icons/png/kryu-128.png"
                            sourceSize: Qt.size(128, 128)
                            fillMode: Image.PreserveAspectFit
                            smooth: true
                        }
                        ColumnLayout {
                            spacing: 2
                            Layout.fillWidth: true
                            Text {
                                text: "Kryu: SDK Manager for Android"
                                color: Theme.textOnSurface
                                font.pixelSize: 16
                                font.weight: Font.DemiBold
                            }
                            Text {
                                text: qsTr("Version %1").arg(Qt.application.version)
                                color: Theme.textOnSurfaceVariant
                                font.pixelSize: Theme.fontSizeBody
                            }
                        }
                    }
                    Text {
                        text: qsTr("Manage the Android SDK & emulators without Android Studio.\nBackend: sdkmanager · avdmanager · emulator · JAVA_HOME · ANDROID_HOME")
                        color: Theme.textOnSurfaceVariant
                        font.pixelSize: Theme.fontSizeSmall
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }
                }
            }
        }
    }

    MFolderDialog {
        id: sdkDialog
        title: qsTr("Select Android SDK Path")
        currentFolder: appSettings.toUrl(appSettings.sdkPath)
        onAccepted: {
            const folder = appSettings.toLocalPath(selectedFolder)
            if (folder !== "") appSettings.sdkPath = folder
        }
    }

    MFolderDialog {
        id: javaDialog
        title: qsTr("Select Java Home")
        currentFolder: appSettings.toUrl(appSettings.javaHome !== "" ? appSettings.javaHome : "/usr/lib/jvm")
        onAccepted: {
            const folder = appSettings.toLocalPath(selectedFolder)
            if (folder !== "") appSettings.javaHome = folder
        }
    }
}
