import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import Kryu

// File or folder picker honoring Settings › File chooser: the desktop's
// native dialog ("system") or Kryu's own (KryuFileChooser). The dialog is
// made on the first open, and only the kind in use: an unused picker costs
// nothing (a native one loads the desktop's widget libraries, Kryu's own a
// folder model with its own thread).
Item {
    id: root

    property string title: ""
    property var nameFilters: []
    property url currentFolder
    property bool selectFolder: false
    property url selectedFile
    readonly property url selectedFolder: selectedFile
    signal accepted()

    property QtObject dialog: null
    property Component dialogKind: null

    function open() {
        const kind = appSettings.fileChooser === "kryu" ? ownKind
                   : selectFolder ? folderKind : fileKind
        if (dialogKind !== kind) {
            if (dialog)
                dialog.destroy()
            // Kryu's own is a popup over the window; native ones are windows.
            dialog = kind === ownKind ? kind.createObject(root, { parent: Overlay.overlay })
                                      : kind.createObject(root)
            dialogKind = kind
        }
        if (kind === ownKind)
            dialog.openAt(currentFolder)
        else
            dialog.open()
    }

    Component {
        id: fileKind
        FileDialog {
            title: root.title
            nameFilters: root.nameFilters
            currentFolder: root.currentFolder
            onAccepted: { root.selectedFile = selectedFile; root.accepted() }
        }
    }
    Component {
        id: folderKind
        FolderDialog {
            title: root.title
            currentFolder: root.currentFolder
            onAccepted: { root.selectedFile = selectedFolder; root.accepted() }
        }
    }
    Component {
        id: ownKind
        KryuFileChooser {
            title: root.title
            selectFolder: root.selectFolder
            nameFilters: root.nameFilters
            onChosen: url => { root.selectedFile = url; root.accepted() }
        }
    }
}
