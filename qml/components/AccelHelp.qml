import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Kryu

// Emulator acceleration: what the emulator's own check says, and the setup
// steps for this computer's OS (Linux KVM, Windows WHPX/AEHD, macOS HVF).
Dialog {
    id: dlg

    readonly property var accel: systemInfo.info.accel || ({})
    readonly property string os: Qt.platform.os
    readonly property string sdk: appSettings.sdkPath
    readonly property string checkCmd: os === "windows"
        ? "& \"" + sdk.replace(/\//g, "\\") + "\\emulator\\emulator.exe\" -accel-check"
        : "\"" + sdk + "/emulator/emulator\" -accel-check"

    // { title, text, cmd }
    readonly property var steps: os === "windows" ? [
        { title: qsTr("Turn on virtualization in the firmware"),
          text: qsTr("Restart into the BIOS/UEFI settings and enable Intel Virtualization Technology (VT-x) or AMD SVM Mode. Task Manager › Performance › CPU shows “Virtualization: Enabled” when it is on.") },
        { title: qsTr("Turn on Windows Hypervisor Platform"),
          text: qsTr("In PowerShell as administrator (or Turn Windows features on or off), then restart:"),
          cmd: "Enable-WindowsOptionalFeature -Online -FeatureName HypervisorPlatform -All" },
        { title: qsTr("Or: the Android Emulator hypervisor driver"),
          text: qsTr("Without Hyper-V, install “Android Emulator hypervisor driver” from SDK Packages › SDK Tools, then run this as administrator:"),
          cmd: "\"" + sdk.replace(/\//g, "\\") + "\\extras\\google\\Android_Emulator_Hypervisor_Driver\\silent_install.bat\"" },
        { title: qsTr("Check"), text: qsTr("The emulator's own test (Check again runs it too):"), cmd: checkCmd }
    ] : os === "osx" ? [
        { title: qsTr("Nothing to install"),
          text: qsTr("The emulator uses Apple's Hypervisor.framework, built into macOS 11 and newer.") },
        { title: qsTr("Pick the right system image"),
          text: qsTr("Apple silicon runs arm64-v8a images; Intel Macs run x86_64 images. Other ABIs are slow or don't start.") },
        { title: qsTr("Check"), text: qsTr("The emulator's own test (Check again runs it too):"), cmd: checkCmd }
    ] : [
        { title: qsTr("Turn on virtualization in the firmware"),
          text: qsTr("Restart into the BIOS/UEFI settings and enable Intel VT-x or AMD-V (SVM Mode). This prints a number above 0 when it is on:"),
          cmd: "grep -cE 'vmx|svm' /proc/cpuinfo" },
        { title: qsTr("Load KVM"),
          text: qsTr("Most distributions load it by themselves. If /dev/kvm is missing (kvm_intel on Intel):"),
          cmd: "sudo modprobe kvm_amd" },
        { title: qsTr("Allow your user to use it"),
          text: qsTr("Then log out and back in:"),
          cmd: "sudo usermod -aG kvm $USER" },
        { title: qsTr("Check"), text: qsTr("The emulator's own test (Check again runs it too):"), cmd: checkCmd }
    ]

    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(620, (parent ? parent.width : 620) - 40)
    height: Math.min(implicitHeight, (parent ? parent.height : 700) - 40)
    padding: 24
    header: null
    background: Rectangle { color: Theme.surfaceContainerHigh; radius: Theme.radiusLarge }
    Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, 0.5) }

    TextEdit { id: clip; visible: false }
    function copy(s) { clip.text = s; clip.selectAll(); clip.copy() }

    contentItem: ColumnLayout {
        spacing: 14

        RowLayout {
            spacing: 14
            Rectangle {
                Layout.preferredWidth: 44; Layout.preferredHeight: 44; radius: 14
                color: Theme.primaryContainer
                Text {
                    anchors.centerIn: parent
                    text: Theme.iconCodes.gpu
                    color: Theme.textOnPrimaryContainer
                    font.family: Theme.iconFontFamily; font.pixelSize: 24
                }
            }
            ColumnLayout {
                spacing: 2
                Layout.fillWidth: true
                Text {
                    text: qsTr("Emulator acceleration")
                    color: Theme.textOnSurface; font.pixelSize: 20; font.weight: Font.Medium
                }
                Text {
                    text: qsTr("The emulator runs Android in a virtual machine; without the CPU's virtualization it is very slow or won't start.")
                    color: Theme.textOnSurfaceVariant; font.pixelSize: Theme.fontSizeSmall
                    wrapMode: Text.Wrap; Layout.fillWidth: true
                }
            }
            MChip {
                Layout.alignment: Qt.AlignTop
                text: dlg.accel.label || ""
                tone: dlg.accel.ok ? "success" : "warning"
            }
        }

        // What the check found.
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: found.implicitHeight + 20
            radius: 12
            color: dlg.accel.ok ? Theme.successContainer : Theme.tertiaryContainer
            Text {
                id: found
                anchors.fill: parent; anchors.margins: 10
                text: dlg.accel.checked
                      ? qsTr("Emulator check: %1").arg(dlg.accel.detail)
                      : (dlg.accel.hint || qsTr("Install the Android Emulator (SDK Packages) for a full check."))
                color: Theme.textOnSurface; font.pixelSize: Theme.fontSizeSmall
                wrapMode: Text.Wrap
            }
        }

        ScrollView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredHeight: stepCol.implicitHeight
            contentWidth: availableWidth
            rightPadding: ScrollBar.vertical.visible ? ScrollBar.vertical.width : 0 // Material bars overlay the content
            clip: true
            ColumnLayout {
                id: stepCol
                width: parent.width
                spacing: 12
                Repeater {
                    model: dlg.steps
                    delegate: RowLayout {
                        required property var modelData
                        required property int index
                        Layout.fillWidth: true
                        spacing: 12
                        Rectangle {
                            Layout.alignment: Qt.AlignTop
                            Layout.preferredWidth: 24; Layout.preferredHeight: 24; radius: 12
                            color: Theme.secondaryContainer
                            Text {
                                anchors.centerIn: parent
                                text: index + 1
                                color: Theme.textOnSecondaryContainer; font.pixelSize: Theme.fontSizeSmall
                            }
                        }
                        ColumnLayout {
                            spacing: 4
                            Layout.fillWidth: true
                            Text {
                                text: modelData.title
                                color: Theme.textOnSurface; font.pixelSize: Theme.fontSizeBody; font.weight: Font.Medium
                                wrapMode: Text.Wrap; Layout.fillWidth: true
                            }
                            Text {
                                text: modelData.text
                                color: Theme.textOnSurfaceVariant; font.pixelSize: Theme.fontSizeSmall
                                wrapMode: Text.Wrap; Layout.fillWidth: true
                            }
                            RowLayout {
                                visible: !!modelData.cmd
                                Layout.fillWidth: true
                                spacing: 6
                                Rectangle {
                                    Layout.fillWidth: true
                                    implicitHeight: cmdText.implicitHeight + 12
                                    radius: 8
                                    color: Theme.surfaceVariant
                                    TextEdit {
                                        id: cmdText
                                        anchors.fill: parent; anchors.margins: 6
                                        text: modelData.cmd || ""
                                        readOnly: true; selectByMouse: true
                                        wrapMode: Text.WrapAnywhere
                                        color: Theme.textOnSurface
                                        font.family: Theme.monoFamily; font.pixelSize: Theme.fontSizeSmall
                                    }
                                }
                                MButton {
                                    glyph: Theme.iconCodes.copy
                                    variant: "text"
                                    onClicked: dlg.copy(modelData.cmd)
                                    ToolTip.visible: hovered
                                    ToolTip.delay: 400
                                    ToolTip.text: qsTr("Copy")
                                }
                            }
                        }
                    }
                }
            }
        }

        RowLayout {
            spacing: 8
            Layout.fillWidth: true
            MButton {
                text: qsTr("Android's guide")
                variant: "text"
                onClicked: Qt.openUrlExternally("https://developer.android.com/studio/run/emulator-acceleration")
            }
            Item { Layout.fillWidth: true }
            MButton {
                text: qsTr("Check again")
                glyph: Theme.iconCodes.refresh
                variant: "tonal"
                onClicked: systemInfo.refresh()
            }
            MButton {
                text: qsTr("Close")
                variant: "filled"
                onClicked: dlg.close()
            }
        }
    }
}
