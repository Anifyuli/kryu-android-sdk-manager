import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Kryu

// What Kryu is doing now (download, install, update, tool install, emulator
// work), with progress when it is known. Sits in a corner of the window;
// hidden when idle. A "Loading the package list" alone stays quiet: it runs
// on every start and is short.
Rectangle {
    id: panel

    readonly property bool sdkTask: sdkManager.taskTitle !== ""
                                    && sdkManager.taskTitle !== qsTr("Loading the package list")
    readonly property string title: sdkTask ? sdkManager.taskTitle
        : toolDetector.installing !== "" ? qsTr("Installing %1").arg(toolDetector.installing)
        : avdManager.busy ? qsTr("Working on emulators")
        : ""
    readonly property string detail: sdkTask ? sdkManager.taskDetail
        : toolDetector.installing !== "" ? qsTr("See Logs for the installer's output")
        : ""
    readonly property int progress: sdkTask ? sdkManager.taskProgress : -1
    readonly property int queued: sdkTask ? sdkManager.queuedTasks
                                  : toolDetector.installing !== "" ? toolDetector.queuedInstalls : 0
    readonly property bool active: title !== ""

    width: 360
    height: col.implicitHeight + 28
    radius: Theme.radiusLarge
    color: Theme.surfaceContainerHigh
    border.width: 1
    border.color: Theme.outlineVariant
    opacity: active ? 1 : 0
    visible: opacity > 0
    Behavior on opacity { NumberAnimation { duration: 160 } }

    ColumnLayout {
        id: col
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 14
        spacing: 8

        RowLayout {
            spacing: 10
            Layout.fillWidth: true
            BusyIndicator {
                running: panel.active
                Layout.preferredWidth: 22
                Layout.preferredHeight: 22
                padding: 0
            }
            Text {
                text: panel.title
                color: Theme.textOnSurface
                font.pixelSize: Theme.fontSizeBody; font.weight: Font.Medium
                elide: Text.ElideMiddle
                Layout.fillWidth: true
            }
            Text {
                visible: panel.progress >= 0
                text: panel.progress + "%"
                color: Theme.primaryText
                font.pixelSize: Theme.fontSizeBody; font.weight: Font.Medium
            }
        }

        // Determinate when sdkmanager prints a percentage, sweeping otherwise.
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 4
            radius: 2
            color: Theme.surfaceVariant
            clip: true
            Rectangle {
                visible: panel.progress >= 0
                height: parent.height
                radius: 2
                width: parent.width * Math.max(0, panel.progress) / 100
                color: Theme.primary
                Behavior on width { NumberAnimation { duration: 200 } }
            }
            Rectangle {
                id: sweep
                visible: panel.progress < 0
                height: parent.height
                radius: 2
                width: parent.width * 0.3
                color: Theme.primary
                NumberAnimation on x {
                    running: sweep.visible && panel.active
                    loops: Animation.Infinite
                    from: -sweep.width; to: sweep.parent.width
                    duration: 1200
                }
            }
        }

        Text {
            visible: text !== ""
            text: panel.detail
                  + (panel.queued > 0 ? (panel.detail ? " · " : "") + qsTr("%1 more queued").arg(panel.queued) : "")
            color: Theme.textOnSurfaceVariant
            font.pixelSize: Theme.fontSizeSmall
            elide: Text.ElideMiddle
            Layout.fillWidth: true
        }
    }
}
