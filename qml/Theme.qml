pragma Singleton
import QtQuick

// Material 3-inspired theme tokens.
//
// - `darkMode` follows the system color scheme unless overridden by the user.
// - `accent` is the system accent color (palette highlight), applied to the
//   primary color role so the app matches the OS accent.
QtObject {
    // Set by Main.qml applyTheme() on startup; default light to avoid flash.
    property bool darkMode: false

    // System accent color, injected from the application palette.
    property color accent: "#6750A4"
    // Settings › Appearance › Accent: the system's, or one of the Material 3
    // seed colors (baseline purple, then the Material palette hues). Names
    // are in SettingsPage (translated). Lowercase, as AppSettings stores them.
    readonly property var accentPresets: ["#6750a4", "#3f51b5", "#2196f3", "#009688", "#4caf50",
                                          "#ffeb3b", "#ff9800", "#ff5722", "#e91e63"]

    function luminance(c) {
        return 0.2126 * c.r + 0.7152 * c.g + 0.0722 * c.b
    }
    // Linear blend: t = 0 -> a, t = 1 -> b.
    function mix(a, b, t) {
        return Qt.rgba(a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t,
                       a.b + (b.b - a.b) * t, 1)
    }
    // Readable text for any fill: accent-tinted near-black or near-white.
    // Red that stays readable on `bg`: dark red on light fills (e.g. a light
    // system accent), brighter red on dark ones.
    function redOn(bg) {
        return luminance(bg) > 0.45 ? "#B3261E" : "#FF6B62"
    }

    function textFor(fill) {
        return luminance(fill) > 0.5 ? mix(accentColor, black, 0.82)
                                     : mix(accentColor, white, 0.9)
    }

    readonly property color white: "#FFFFFF"
    readonly property color black: "#000000"
    readonly property color neutralDark: "#131316"
    readonly property color neutralLight: "#FAFAFC"

    readonly property color accentColor: appSettings.accent !== "" ? appSettings.accent : accent

    // Primary keeps enough contrast against the surface in both modes.
    readonly property color primary: {
        const l = luminance(accentColor)
        if (darkMode && l < 0.35) return mix(accentColor, white, 0.35)
        if (!darkMode && l > 0.55) return mix(accentColor, black, 0.35)
        return accentColor
    }
    // Accent for text and icons (text/outlined buttons, links): the accent's
    // hue at a tone that reads on surfaces and accent-tinted cards alike
    // (Material 3: primary tone 80 in dark, 40 in light). A mid-bright
    // system accent used as is nearly vanishes on its own tint.
    readonly property color primaryText: {
        let c = accentColor
        for (let i = 0; i < 10; ++i) {
            const l = luminance(c)
            if (darkMode ? l >= 0.55 : l <= 0.25) break
            c = mix(c, darkMode ? white : black, 0.1)
        }
        return c
    }
    // NOTE: properties may not start with "on" + uppercase — QML reserves that
    // prefix for signal handlers, and such properties silently resolve wrong.
    readonly property color textOnPrimary: luminance(primary) > 0.5 ? "#111114" : "#FFFFFF"

    // Neutral surfaces, lightly tinted with the accent.
    readonly property color surface: mix(darkMode ? neutralDark : neutralLight, accentColor, 0.03)
    readonly property color background: surface
    readonly property color surfaceContainer: mix(surface, darkMode ? white : black, darkMode ? 0.05 : 0.035)
    readonly property color surfaceContainerHigh: mix(surface, darkMode ? white : black, darkMode ? 0.09 : 0.065)
    // Filled fields and selectors: neutral, so they don't read as buttons.
    readonly property color surfaceContainerHighest: mix(surface, darkMode ? white : black, darkMode ? 0.13 : 0.09)
    readonly property color surfaceVariant: mix(mix(surface, darkMode ? white : black, darkMode ? 0.15 : 0.1), accentColor, 0.06)

    // Accent containers (selection, tonal buttons, chips). Text colors are
    // derived from the container itself, so a selected item never gets
    // darker-on-dark or lighter-on-light text.
    readonly property color primaryContainer: mix(surface, accentColor, darkMode ? 0.32 : 0.2)
    readonly property color textOnPrimaryContainer: textFor(primaryContainer)
    readonly property color secondaryContainer: mix(surfaceContainerHigh, accentColor, darkMode ? 0.2 : 0.14)
    readonly property color textOnSecondaryContainer: textFor(secondaryContainer)
    readonly property color tertiaryContainer: warningContainer
    readonly property color textOnTertiaryContainer: darkMode ? "#FFDDB3" : "#2E1800"

    readonly property color textOnSurface: darkMode ? "#E5E5EA" : "#1B1B1F"
    readonly property color textOnSurfaceVariant: darkMode ? "#C2C2CA" : "#4A4A52"
    readonly property color outline: darkMode ? "#8E8E98" : "#74747E"
    readonly property color outlineVariant: darkMode ? "#45454C" : "#C9C9D1"

    readonly property color error: darkMode ? "#F2B8B5" : "#B3261E"
    readonly property color errorContainer: darkMode ? "#8C1D18" : "#F9DEDC"
    readonly property color textOnErrorContainer: darkMode ? "#F9DEDC" : "#410E0B"
    readonly property color success: darkMode ? "#81C784" : "#146C2E"
    readonly property color successContainer: darkMode ? "#1E4620" : "#C8E6C9"
    readonly property color textOnSuccessContainer: darkMode ? "#C8E6C9" : "#0B3A17"
    readonly property color warning: darkMode ? "#FFB74D" : "#8D4E00"
    readonly property color warningContainer: darkMode ? "#5D3A00" : "#FFE0B2"

    // Spacing / sizing shared by controls so rows line up.
    readonly property int controlHeight: 40

    // API level -> Android version (shared by SDK Packages and the AVD wizard).
    readonly property var androidVersions: ({
        "21": "5.0", "22": "5.1", "23": "6.0", "24": "7.0", "25": "7.1",
        "26": "8.0", "27": "8.1", "28": "9", "29": "10", "30": "11", "31": "12",
        "32": "12L", "33": "13", "34": "14", "35": "15", "36": "16", "37": "17"
    })

    // Material icon for a device type (phone|tablet|fold|tv|wear|car).
    function deviceGlyph(type) {
        return ({ tablet: iconCodes.tablet, tv: iconCodes.tv, wear: iconCodes.watch,
                  car: iconCodes.car, desktop: iconCodes.desktop, xr: iconCodes.aspectRatio })[type] || iconCodes.phone
    }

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
    readonly property string iconFontOutlined: "Material Icons Outlined" // same codes, outline shapes
    readonly property var iconCodes: ({
        "dashboard": "\uE871",
        "home": "\uE88A",
        "inventory": "\uE1A1",
        "android": "\uE859",
        "code": "\uE86F",
        "build": "\uEA3C",
        "dataObject": "\uE8B8",
        "terminal": "\uEB8E",
        "listAlt": "\uE896",
        "settings": "\uE8B8",
        "refresh": "\uE5D5",
        "download": "\uF090",
        "delete": "\uE872",
        "add": "\uE145",
        "search": "\uE8B6",
        "check": "\uE5CA",
        "close": "\uE5CD",
        "folder": "\uE2C7",
        "expandMore": "\uE5CF",
        "play": "\uE037",
        "pause": "\uE034",
        "copy": "\uE14D",
        "star": "\uE838",
        "file": "\uE873",
        "image": "\uE3F4",
        "archive": "\uE149",
        "arrowUpward": "\uE5D8",
        "visibility": "\uE8F4",
        "openInNew": "\uE89E",
        "screenShare": "\uE0E2",
        "stopScreenShare": "\uE0E3",
        "pip": "\uE8AA",
        "brightness": "\uE1AC",
        "mobileOff": "\uE201",
        "zoomIn": "\uE8FF",
        "zoomOut": "\uE900",
        "minimize": "\uE15B", // "remove": centred dash (Material's minimize sits on the baseline)
        "camera": "\uE412",
        "rotateLeft": "\uE419",
        "rotateRight": "\uE41A",
        "moreHoriz": "\uE5D3",
        "headset": "\uE310",
        "triangle": "\uE86B", // change_history; turned -90° for the emulator-style Back
        "stop": "\uE047",
        "tune": "\uE429",
        "location": "\uE0C8",
        "cellular": "\uE202",
        "battery": "\uE1A4",
        "call": "\uE0B0",
        "callEnd": "\uE0B1",
        "sms": "\uE625",
        "sensors": "\uE51E",
        "fingerprint": "\uE90D",
        "history": "\uE889",
        "sdk": "\uE051",
        "chevronRight": "\uE5CC",
        "menu": "\uE5D2",
        "menuOpen": "\uE9BD",
        "edit": "\uE3C9",
        "warningIcon": "\uE002",
        "checkCircle": "\uE86C",
        "computer": "\uE30A",
        "memory": "\uE322",
        "school": "\uE80C",
        "help": "\uE887",
        "copy": "\uE14D",
        "storage": "\uE1DB",
        "developerBoard": "\uE30D",
        "desktop": "\uE30C",
        "gpu": "\uE333",
        "aspectRatio": "\uE85B",
        "coffee": "\uE541",
        "speed": "\uE9E4",
        "bolt": "\uEA0B",
        "layers": "\uE53B",
        "frame": "\uE32C",
        "phone": "\uE32C",
        "tablet": "\uE330",
        "tv": "\uE333",
        "watch": "\uE334",
        "car": "\uE531",
        "devices": "\uE1B1",
        "wifi": "\uE63E",
        "usb": "\uE1E0",
        "screenshot": "\uE3AF",
        "cast": "\uE307",
        "power": "\uE8AC",
        "back": "\uE5C4",
        "circle": "\uE836", // outlined, like the emulator's Home key
        "square": "\uE3C1",
        "volumeUp": "\uE050",
        "volumeDown": "\uE04D",
        "link": "\uE157",
        "linkOff": "\uE16F",
        "palette": "\uE40A",
        "info": "\uE88E"
    })
}
