import QtQuick
import QtQuick.Dialogs
import Kryu

// File or folder picker honoring Settings › File chooser: the desktop's
// native dialog ("system") or Kryu's own (KryuFileChooser).
Item {
    id: root

    property string title: ""
    property var nameFilters: []
    property url currentFolder
    property bool selectFolder: false
    property url selectedFile
    readonly property url selectedFolder: selectedFile
    signal accepted()

    function open() {
        if (appSettings.fileChooser === "kryu")
            own.openAt(currentFolder)
        else if (selectFolder)
            nativeFolder.open()
        else
            nativeFile.open()
    }

    FileDialog {
        id: nativeFile
        title: root.title
        nameFilters: root.nameFilters
        currentFolder: root.currentFolder
        onAccepted: { root.selectedFile = selectedFile; root.accepted() }
    }
    FolderDialog {
        id: nativeFolder
        title: root.title
        currentFolder: root.currentFolder
        onAccepted: { root.selectedFile = selectedFolder; root.accepted() }
    }
    KryuFileChooser {
        id: own
        title: root.title
        selectFolder: root.selectFolder
        nameFilters: root.nameFilters
        onChosen: url => { root.selectedFile = url; root.accepted() }
    }
}
