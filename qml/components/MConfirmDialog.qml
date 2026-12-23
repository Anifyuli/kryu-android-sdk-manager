import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Kryu

// One confirmation for every action that changes things: what will happen,
// the items it touches, and a clearly named button. Opened through
// AppState.confirm({ ... }) (see Main.qml).
Dialog {
    id: dlg

    property string heading: ""
    property string text: ""
    property var details: []          // items the action touches (paths, files)
    property string confirmText: qsTr("Continue")
    property string glyph: Theme.iconCodes.warningIcon
    property bool danger: false
    property var onConfirm: null

    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(520, (parent ? parent.width : 520) - 40)
    padding: 24
    header: null
    background: Rectangle { color: Theme.surfaceContainerHigh; radius: Theme.radiusLarge }
    // Material 3 scrim: dark in both themes, so the dialog stands out.
    Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, 0.5) }

    function run() {
        const f = onConfirm
        onConfirm = null
        close()
        if (f) f()
    }

    contentItem: ColumnLayout {
        spacing: 16

        RowLayout {
            spacing: 14
            Rectangle {
                Layout.alignment: Qt.AlignTop
                Layout.preferredWidth: 44; Layout.preferredHeight: 44; radius: 14
                color: dlg.danger ? Theme.errorContainer : Theme.secondaryContainer
                Text {
                    anchors.centerIn: parent
                    text: dlg.glyph
                    color: dlg.danger ? Theme.textOnErrorContainer : Theme.textOnSecondaryContainer
                    font.family: Theme.iconFontFamily; font.pixelSize: 24
                }
            }
            ColumnLayout {
                spacing: 6
                Layout.fillWidth: true
                Text {
                    text: dlg.heading
                    color: Theme.textOnSurface
                    font.pixelSize: Theme.fontSizeTitle; font.weight: Font.Medium
                    wrapMode: Text.Wrap; Layout.fillWidth: true
                }
                Text {
                    visible: text !== ""
                    text: dlg.text
                    color: Theme.textOnSurfaceVariant
                    font.pixelSize: Theme.fontSizeBody
                    wrapMode: Text.Wrap; Layout.fillWidth: true
                }
            }
        }

        // The items, so nothing happens to something the user didn't expect.
        Rectangle {
            visible: dlg.details.length > 0
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(detailList.contentHeight + 16, 180)
            radius: Theme.radiusMedium
            color: Theme.surfaceContainer
            ListView {
                id: detailList
                anchors.fill: parent
                anchors.margins: 8
                clip: true
                model: dlg.details
                interactive: contentHeight > height
                ScrollBar.vertical: ScrollBar { policy: detailList.interactive ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff }
                delegate: Text {
                    required property var modelData
                    width: ListView.view.width
                    text: modelData
                    color: Theme.textOnSurface
                    font.family: Theme.monoFamily; font.pixelSize: Theme.fontSizeSmall
                    elide: Text.ElideMiddle
                    topPadding: 2; bottomPadding: 2
                }
            }
        }

        RowLayout {
            Layout.alignment: Qt.AlignRight
            spacing: 8
            MButton {
                text: qsTr("Cancel")
                variant: "text"
                onClicked: dlg.close()
            }
            MButton {
                id: confirmButton
                text: dlg.confirmText
                danger: dlg.danger
                onClicked: dlg.run()
            }
        }
    }
    onClosed: onConfirm = null
}
