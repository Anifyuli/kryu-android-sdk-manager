pragma Singleton
import QtQuick

// Shared UI state (current page) accessible from every QML component.
QtObject {
    property int currentPage: 0
    // Asks Main.qml to show the Starter Pack (e.g. from the Dashboard).
    signal openStarterPack()
}
