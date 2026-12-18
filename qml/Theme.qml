pragma Singleton
import QtQuick

// Material 3-inspired theme tokens.
//
// - `darkMode` follows the system color scheme unless overridden by the user.
// - `accent` is the system accent color (palette highlight), applied to the
//   primary color role so the app matches the OS accent.
QtObject {
    property bool darkMode: Qt.styleHints.colorScheme === Qt.Dark

    // System accent color, injected from the application palette.
    property color accent: "#6750A4"
    property bool useSystemAccent: true

    function luminance(c) {
        return 0.2126 * c.r + 0.7152 * c.g + 0.0722 * c.b
    }

    readonly property color accentColor: useSystemAccent ? accent
        : (darkMode ? "#D0BCFF" : "#6750A4")

    readonly property color primary: accentColor
    readonly property color onPrimary: luminance(accentColor) > 0.45 ? "#1D1B20" : "#FFFFFF"
    readonly property color primaryContainer: darkMode
        ? Qt.darker(accentColor, 1.35) : Qt.lighter(accentColor, 1.45)
    readonly property color onPrimaryContainer: luminance(accentColor) > 0.45
        ? "#1D1B20" : "#FFFFFF"
    readonly property color secondaryContainer: darkMode ? "#4A4458" : "#E8DEF8"
    readonly property color onSecondaryContainer: darkMode ? "#E8DEF8" : "#1D192B"
    readonly property color tertiaryContainer: darkMode ? "#633B48" : "#FFD8E4"
    readonly property color onTertiaryContainer: darkMode ? "#FFD8E4" : "#31111D"

    readonly property color surface: darkMode ? "#141218" : "#FEF7FF"
    readonly property color surfaceVariant: darkMode ? "#49454F" : "#E7E0EC"
    readonly property color surfaceContainer: darkMode ? "#211F26" : "#F3EDF7"
    readonly property color surfaceContainerHigh: darkMode ? "#2B2930" : "#ECE6F0"
    readonly property color background: darkMode ? "#141218" : "#FEF7FF"

    readonly property color onSurface: darkMode ? "#E6E0E9" : "#1D1B20"
    readonly property color onSurfaceVariant: darkMode ? "#CAC4D0" : "#49454F"
    readonly property color outline: darkMode ? "#938F99" : "#79747E"
    readonly property color outlineVariant: darkMode ? "#49454F" : "#CAC4D0"

    readonly property color error: darkMode ? "#F2B8B5" : "#B3261E"
    readonly property color errorContainer: darkMode ? "#8C1D18" : "#F9DEDC"
    readonly property color onErrorContainer: darkMode ? "#F9DEDC" : "#410E0B"
    readonly property color success: darkMode ? "#81C784" : "#146C2E"
    readonly property color successContainer: darkMode ? "#1B5E20" : "#C8E6C9"
    readonly property color warning: darkMode ? "#FFB74D" : "#8D4E00"
    readonly property color warningContainer: darkMode ? "#5D3A00" : "#FFE0B2"

    // Shape
    readonly property int radiusSmall: 8
    readonly property int radiusMedium: 12
    readonly property int radiusLarge: 16
    readonly property int radiusFull: 999

    // Typography sizes
    readonly property int fontSizeSmall: 12
    readonly property int fontSizeBody: 14
    readonly property int fontSizeTitle: 20
    readonly property int fontSizeHeadline: 28

    // Mono font for paths / package ids
    readonly property string monoFamily: "monospace"

    // Material Icons font — loaded from resources in main.cpp via
    // QFontDatabase::addApplicationFont(). Use Theme.iconCodes.<name> for
    // the code points (private-use-area glyphs).
    readonly property string iconFontFamily: "Material Icons"
    readonly property var iconCodes: ({
        "dashboard": "\uE5C9",
        "home": "\uE88A",
        "inventory": "\uE431",
        "android": "\uE859",
        "code": "\uE86F",
        "build": "\uE869",
        "dataObject": "\uEAF0",
        "terminal": "\uE1A5",
        "listAlt": "\uE152",
        "settings": "\uE8B8",
        "refresh": "\uE5D5",
        "download": "\uE2C4",
        "delete": "\uE872",
        "add": "\uE145",
        "search": "\uE8B6",
        "check": "\uE5CA",
        "close": "\uE5CD",
        "folder": "\uE2C7",
        "expandMore": "\uE5CF",
        "play": "\uE037",
        "stop": "\uE047"
    })
}
