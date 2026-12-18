pragma Singleton
import QtQuick

// Shared UI state (current page) accessible from every QML component.
QtObject {
    property int currentPage: 0
}
