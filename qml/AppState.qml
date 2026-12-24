pragma Singleton
import QtQuick

// Shared UI state (current page) accessible from every QML component.
QtObject {
    property int currentPage: 0
    // A device is shown in the pop-out window (Devices page sets it).
    property bool popOutOpen: false
    // Asks Main.qml to show the Starter Pack (e.g. from the Dashboard).
    signal openStarterPack()

    // Ask before an action that changes things. opts: { title, text,
    // details: [items], confirmText, danger, glyph, onAccepted: function }.
    // Main.qml shows the dialog and runs onAccepted on confirm.
    signal confirmRequested(var opts)
    function confirm(opts) { confirmRequested(opts) }
    signal updateRequested(string version)
    function confirmUpdate(version) { updateRequested(version) }
}
