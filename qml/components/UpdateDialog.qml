import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Kryu

// A new Kryu is out: what's new, then the update for this system.
// Windows/macOS download and install it (progress here); Linux packages
// update through the package manager (pkexec asks for the password), or
// show the command when Kryu can't run it.
Dialog {
    id: dlg

    readonly property string st: updater.state
    readonly property bool busy: st === "downloading" || st === "installing" || st === "upgrading"

    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(640, (parent ? parent.width : 640) - 40)
    padding: 24
    header: null
    closePolicy: busy ? Popup.NoAutoClose : Popup.CloseOnEscape
    background: Rectangle { color: Theme.surfaceContainerHigh; radius: Theme.radiusLarge }
    Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, 0.5) }

    contentItem: ColumnLayout {
        spacing: 16

        RowLayout {
            spacing: 14
            Rectangle {
                Layout.alignment: Qt.AlignTop
                Layout.preferredWidth: 44; Layout.preferredHeight: 44; radius: 14
                color: Theme.secondaryContainer
                Text {
                    anchors.centerIn: parent
                    text: Theme.iconCodes.download
                    color: Theme.textOnSecondaryContainer
                    font.family: Theme.iconFontFamily; font.pixelSize: 24
                }
            }
            ColumnLayout {
                spacing: 4
                Layout.fillWidth: true
                Text {
                    text: qsTr("Kryu %1 is out").arg(updater.latestVersion)
                    color: Theme.textOnSurface
                    font.pixelSize: Theme.fontSizeTitle; font.weight: Font.Medium
                    wrapMode: Text.Wrap; Layout.fillWidth: true
                }
                Text {
                    text: qsTr("You have %1 on %2.").arg(Qt.application.version).arg(updater.system)
                    color: Theme.textOnSurfaceVariant
                    font.pixelSize: Theme.fontSizeBody
                    wrapMode: Text.Wrap; Layout.fillWidth: true
                }
            }
        }

        // What's new: the release notes from GitHub.
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 240
            radius: Theme.radiusMedium
            color: Theme.surfaceContainer
            Flickable {
                id: notesView
                anchors.fill: parent
                anchors.margins: 12
                clip: true
                contentHeight: notesText.implicitHeight
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar { policy: notesView.contentHeight > notesView.height ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff }
                Text {
                    id: notesText
                    width: notesView.width - 8
                    text: updater.notes !== "" ? updater.notes
                          : qsTr("Loading what's new… or read it on [GitHub](%1).").arg(updater.releaseUrl)
                    textFormat: Text.MarkdownText
                    color: Theme.textOnSurface
                    linkColor: Theme.primaryText
                    font.pixelSize: Theme.fontSizeBody
                    wrapMode: Text.Wrap
                    onLinkActivated: link => Qt.openUrlExternally(link)
                    HoverHandler { cursorShape: parent.hoveredLink ? Qt.PointingHandCursor : Qt.ArrowCursor }
                }
            }
        }

        // Linux without a way to run it: the command for this system.
        ColumnLayout {
            visible: !updater.canInstall && !updater.canUpgrade
            spacing: 6
            Layout.fillWidth: true
            Text {
                text: updater.updateCommand !== "" ? qsTr("Update it with your package manager:")
                                                   : qsTr("Update it the way you installed it.")
                color: Theme.textOnSurfaceVariant
                font.pixelSize: Theme.fontSizeBody
                wrapMode: Text.Wrap; Layout.fillWidth: true
            }
            RowLayout {
                visible: updater.updateCommand !== ""
                spacing: 8
                Layout.fillWidth: true
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 36
                    radius: Theme.radiusSmall
                    color: Theme.surfaceContainer
                    TextEdit {
                        id: commandText
                        anchors.fill: parent
                        anchors.leftMargin: 10; anchors.rightMargin: 10
                        verticalAlignment: TextEdit.AlignVCenter
                        text: updater.updateCommand
                        readOnly: true
                        selectByMouse: true
                        color: Theme.textOnSurface
                        font.family: Theme.monoFamily; font.pixelSize: Theme.fontSizeSmall
                    }
                }
                MButton {
                    text: qsTr("Copy")
                    glyph: Theme.iconCodes.copy
                    variant: "tonal"
                    onClicked: { commandText.selectAll(); commandText.copy(); commandText.deselect() }
                }
            }
        }

        // Progress: the download (Windows/macOS) or the package manager.
        ColumnLayout {
            visible: dlg.busy || dlg.st === "upgraded" || dlg.st === "error"
            spacing: 8
            Layout.fillWidth: true
            RowLayout {
                spacing: 10
                Layout.fillWidth: true
                RingSpinner {
                    visible: dlg.st === "upgrading" || dlg.st === "installing"
                    running: visible
                    Layout.preferredWidth: 20; Layout.preferredHeight: 20
                }
                Text {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    font.pixelSize: Theme.fontSizeBody
                    color: dlg.st === "error" ? Theme.error : Theme.textOnSurface
                    text: {
                        switch (dlg.st) {
                        case "downloading": return qsTr("Downloading Kryu %1… %2%").arg(updater.latestVersion).arg(Math.max(0, updater.progress))
                        case "installing": return qsTr("Installing; Kryu restarts when done.")
                        case "upgrading": return qsTr("Updating with the package manager…")
                        case "upgraded": return qsTr("Kryu %1 is installed. Restart Kryu to use it.").arg(updater.latestVersion)
                        case "error": return updater.error
                        }
                        return ""
                    }
                }
            }
            ProgressBar {
                visible: dlg.st === "downloading"
                Layout.fillWidth: true
                from: 0; to: 100
                value: Math.max(0, updater.progress)
                indeterminate: updater.progress < 0
            }
            // The package manager's output, last lines in view.
            Rectangle {
                visible: updater.canUpgrade && updater.log !== ""
                Layout.fillWidth: true
                Layout.preferredHeight: 110
                radius: Theme.radiusMedium
                color: Theme.surfaceContainer
                Flickable {
                    id: logView
                    anchors.fill: parent
                    anchors.margins: 8
                    clip: true
                    contentHeight: logText.implicitHeight
                    contentY: Math.max(0, contentHeight - height)
                    Text {
                        id: logText
                        width: logView.width
                        text: updater.log
                        color: Theme.textOnSurfaceVariant
                        font.family: Theme.monoFamily; font.pixelSize: Theme.fontSizeSmall
                        wrapMode: Text.WrapAnywhere
                    }
                }
            }
        }

        RowLayout {
            spacing: 10
            Layout.fillWidth: true
            MCheckbox {
                checked: updater.remind
                onToggled: updater.remind = !updater.remind
            }
            Text {
                text: qsTr("Tell me when a new version is out")
                color: Theme.textOnSurface
                font.pixelSize: Theme.fontSizeBody
                Layout.fillWidth: true
                TapHandler { onTapped: updater.remind = !updater.remind }
            }
        }

        RowLayout {
            spacing: 8
            Layout.fillWidth: true
            MButton {
                text: qsTr("Skip this version")
                variant: "text"
                visible: dlg.st === "available" || dlg.st === "error"
                onClicked: { updater.skip(updater.latestVersion); dlg.close() }
            }
            Item { Layout.fillWidth: true }
            MButton {
                text: dlg.busy ? qsTr("Hide") : qsTr("Later")
                variant: "text"
                enabled: dlg.st !== "installing"
                onClicked: dlg.close()
            }
            MButton {
                visible: updater.canInstall || updater.canUpgrade
                text: dlg.st === "upgraded" ? qsTr("Restart Kryu")
                      : dlg.st === "error" ? qsTr("Try again") : qsTr("Update now")
                glyph: dlg.st === "upgraded" ? Theme.iconCodes.refresh : Theme.iconCodes.download
                busy: dlg.busy
                enabled: !dlg.busy
                onClicked: {
                    if (dlg.st === "upgraded") updater.restart()
                    else if (updater.canInstall) updater.install()
                    else updater.upgrade()
                }
            }
        }
    }
}
