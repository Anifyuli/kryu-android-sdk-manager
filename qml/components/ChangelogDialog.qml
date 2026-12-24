import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Kryu

// What changed in a Kryu version (this one by default), from the
// CHANGELOG.md built into Kryu: no network needed.
Dialog {
    id: dlg

    property string version: Qt.application.version
    readonly property string notes: updater.changelog(version)

    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(640, (parent ? parent.width : 640) - 40)
    padding: 24
    header: null
    background: Rectangle { color: Theme.surfaceContainerHigh; radius: Theme.radiusLarge }
    Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, 0.5) }

    contentItem: ColumnLayout {
        spacing: 16
        Text {
            text: qsTr("What's new in Kryu %1").arg(dlg.version)
            color: Theme.textOnSurface
            font.pixelSize: Theme.fontSizeTitle; font.weight: Font.Medium
            wrapMode: Text.Wrap; Layout.fillWidth: true
        }
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(notesText.implicitHeight + 24, 420)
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
                    text: dlg.notes !== "" ? dlg.notes
                          : qsTr("No notes for this version. See [all releases on GitHub](%1).")
                                .arg("https://github.com/Anifyuli/kryu-android-sdk-manager/releases")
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
        MButton {
            Layout.alignment: Qt.AlignRight
            text: qsTr("Close")
            onClicked: dlg.close()
        }
    }
}
