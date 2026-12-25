import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Kryu

// The emulator's extended controls, as in its own panel: location (a point or
// a GPX/KML route), cellular, battery, phone, virtual sensors, fingerprint and
// snapshots. Everything goes through the emulator console (adb emu).
Dialog {
    id: dlg

    property string serial: ""
    property string status: ""
    property bool statusOk: true
    property int section: 0

    // Read back from the console when the dialog opens.
    property var sensorOn: ({}) // name -> enabled
    property var snapshots: []
    property string selectedSnapshot: ""
    property string routePath: ""
    property bool routePlaying: false
    property string routeText: ""

    readonly property var envSensors: [
        { name: "temperature", label: qsTr("Ambient temperature"), unit: "°C" },
        { name: "light", label: qsTr("Light"), unit: "lx" },
        { name: "pressure", label: qsTr("Pressure"), unit: "hPa" },
        { name: "humidity", label: qsTr("Relative humidity"), unit: "%" },
        { name: "proximity", label: qsTr("Proximity"), unit: "cm" },
        { name: "magnetic-field", label: qsTr("Magnetic field (x:y:z)"), unit: "µT" }
    ]

    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(780, (Overlay.overlay ? Overlay.overlay.width : 800) - 40)
    height: Math.min(700, (Overlay.overlay ? Overlay.overlay.height : 740) - 40)
    title: qsTr("Extended controls")
    standardButtons: Dialog.Close
    footer: MDialogButtons {}

    onOpened: {
        status = ""
        for (const c of [["power", "display"], ["gsm", "status"], ["sensor", "status"], ["avd", "snapshot", "list"]])
            adbManager.emulatorQuery(serial, c)
        for (const s of envSensors)
            adbManager.emulatorQuery(serial, ["sensor", "get", s.name])
    }

    function run(commands, done) {
        status = ""
        adbManager.emulatorCommands(serial, commands, done)
    }
    function fail(text) {
        status = text
        statusOk = false
    }
    // Every match of a /g regex (the QML engine has no String.matchAll).
    function matches(re, text) {
        const all = []
        for (let m = re.exec(text); m !== null; m = re.exec(text))
            all.push(m)
        re.lastIndex = 0
        return all
    }

    Connections {
        target: adbManager
        function onEmulatorControlResult(serial, text, ok) {
            if (serial !== dlg.serial || !dlg.opened || text === "") return
            dlg.status = text
            dlg.statusOk = ok
            if (ok && dlg.section === 6)
                adbManager.emulatorQuery(dlg.serial, ["avd", "snapshot", "list"])
        }
        function onEmulatorQueryResult(serial, command, out) {
            if (serial !== dlg.serial) return
            if (command === "power display") {
                const field = k => (out.match(new RegExp("^" + k + ":\\s*(.+)$", "mi")) || [])[1] || ""
                batLevel.value = Number(field("capacity")) || 0
                charger.currentIndex = /online/i.test(field("AC")) ? 1 : 0
                batStatus.currentIndex = Math.max(0, batStatus.values.indexOf(field("status").trim().toLowerCase().replace(" ", "-")))
                const health = field("health").trim().toLowerCase()
                batHealth.currentIndex = Math.max(0, batHealth.values.findIndex(v => health.startsWith(v.slice(0, 5))))
            } else if (command === "gsm status") {
                const state = k => ((out.match(new RegExp("gsm " + k + " state:\\s*(\\S+)", "i")) || [])[1] || "").toLowerCase()
                voiceBox.currentIndex = Math.max(0, voiceBox.values.indexOf(state("voice")))
                dataBox.currentIndex = Math.max(0, dataBox.values.indexOf(state("data")))
            } else if (command === "sensor status") {
                const on = {}
                for (const m of dlg.matches(/^([\w-]+): (enabled|disabled)/gm, out))
                    on[m[1]] = m[2] === "enabled"
                dlg.sensorOn = on
            } else if (command.startsWith("sensor get ")) {
                const m = out.match(/=\s*(\S+)/)
                if (m) sensorValues.set(command.slice(11), m[1])
            } else if (command === "avd snapshot list") {
                // "ID  TAG  VM SIZE  DATE  VM CLOCK" rows: the tag is the second column.
                const names = []
                for (const m of dlg.matches(/^\S+\s+(\S+)\s+\S+\s+\d{4}-\d\d-\d\d/gm, out))
                    names.push(m[1])
                dlg.snapshots = names
                if (!names.includes(dlg.selectedSnapshot))
                    dlg.selectedSnapshot = ""
            }
        }
        function onRouteProgress(serial, point, count, playing) {
            if (serial !== dlg.serial) return
            dlg.routePlaying = playing
            dlg.routeText = playing ? qsTr("Point %1 of %2").arg(point).arg(count)
                                    : point >= count ? qsTr("Route finished (%1 points)").arg(count)
                                    : qsTr("Stopped at point %1 of %2").arg(point).arg(count)
        }
    }
    // Sensor values as read, for the fields to show.
    QtObject {
        id: sensorValues
        property var values: ({})
        function set(name, v) { const o = Object.assign({}, values); o[name] = v; values = o }
    }

    component Title: Text {
        color: Theme.textOnSurface
        font.pixelSize: Theme.fontSizeBody
        font.weight: Font.Medium
    }
    component Hint: Text {
        color: Theme.textOnSurfaceVariant
        font.pixelSize: Theme.fontSizeSmall
        wrapMode: Text.WordWrap
        Layout.fillWidth: true
    }
    component Label2: Text {
        color: Theme.textOnSurfaceVariant
        font.pixelSize: Theme.fontSizeSmall
    }
    // A combo box of {label, value} with the values at hand.
    component ValueBox: MComboBox {
        property var options: []
        readonly property var values: options.map(o => o.value)
        readonly property string value: options.length ? options[currentIndex].value : ""
        model: options
        textRole: "label"
        Layout.fillWidth: true
    }

    MFileDialog {
        id: routeDialog
        title: qsTr("Choose a GPX or KML route")
        nameFilters: [qsTr("Routes (*.gpx *.kml)")]
        onAccepted: dlg.routePath = appSettings.toLocalPath(selectedFile)
    }

    contentItem: ColumnLayout {
        spacing: 10
        RowLayout {
            spacing: 16
            Layout.fillWidth: true
            Layout.fillHeight: true

            // ---- Sections ----
            ListView {
                Layout.preferredWidth: 190
                Layout.fillHeight: true
                // Icons line up with the title's left edge: the pill reaches past it.
                Layout.leftMargin: -16
                interactive: false
                spacing: 4
                model: [
                    { t: qsTr("Location"), g: Theme.iconCodes.location },
                    { t: qsTr("Cellular"), g: Theme.iconCodes.cellular },
                    { t: qsTr("Battery"), g: Theme.iconCodes.battery },
                    { t: qsTr("Phone"), g: Theme.iconCodes.call },
                    { t: qsTr("Virtual sensors"), g: Theme.iconCodes.sensors },
                    { t: qsTr("Fingerprint"), g: Theme.iconCodes.fingerprint },
                    { t: qsTr("Snapshots"), g: Theme.iconCodes.history }
                ]
                delegate: MListItem {
                    required property var modelData
                    required property int index
                    width: ListView.view.width
                    title: modelData.t
                    glyph: modelData.g
                    selected: dlg.section === index
                    accentSelected: true
                    showDivider: false
                    onClicked: { dlg.section = index; dlg.status = "" }
                }
            }

            StackLayout {
                currentIndex: dlg.section
                Layout.fillWidth: true
                Layout.fillHeight: true

                // ---- Location ----
                ColumnLayout {
                    spacing: 8
                    Title { text: qsTr("Single point") }
                    Hint { text: qsTr("Click the map, or type the latitude and longitude in degrees as a map app copies them, then Set. Apps that ask for the location get this one.") }
                    RowLayout {
                        spacing: 8
                        MTextField { id: locField; placeholderText: "-6.175392, 106.827153"; Layout.fillWidth: true; onAccepted: setPoint.clicked() }
                        MTextField { id: altField; placeholderText: qsTr("Altitude (m)"); Layout.fillWidth: false; Layout.preferredWidth: 120; onAccepted: setPoint.clicked() }
                        MButton {
                            id: setPoint
                            text: qsTr("Set")
                            variant: "tonal"
                            onClicked: {
                                const m = locField.text.match(/^\s*(-?\d+(?:\.\d+)?)\s*[,\s]\s*(-?\d+(?:\.\d+)?)\s*$/)
                                const lat = m ? Number(m[1]) : NaN, lon = m ? Number(m[2]) : NaN
                                const alt = altField.text.trim() === "" ? 0 : Number(altField.text)
                                if (!m || Math.abs(lat) > 90 || Math.abs(lon) > 180)
                                    return dlg.fail(qsTr("Enter the latitude (-90 to 90) and longitude (-180 to 180), e.g. -6.175392, 106.827153"))
                                if (isNaN(alt))
                                    return dlg.fail(qsTr("The altitude is a number of meters."))
                                // geo fix takes the longitude first.
                                dlg.run([["geo", "fix", String(lon), String(lat), String(alt)]],
                                        qsTr("Location set to %1, %2").arg(lat).arg(lon))
                                osm.markerLat = lat
                                osm.markerLon = lon
                                osm.centerOn(lat, lon)
                            }
                        }
                    }
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.minimumHeight: 180
                        radius: Theme.radiusSmall
                        color: "transparent"
                        border.color: Theme.outlineVariant
                        OsmMap {
                            id: osm
                            anchors.fill: parent
                            anchors.margins: 1
                            // Tiles come from the internet: only while this section shows.
                            active: dlg.opened && dlg.section === 0
                            onPicked: (lat, lon) => {
                                locField.text = lat.toFixed(6) + ", " + lon.toFixed(6)
                                markerLat = lat
                                markerLon = lon
                            }
                        }
                    }
                    Title { text: qsTr("Route"); Layout.topMargin: 10 }
                    Hint { text: qsTr("Plays a GPX or KML file point by point: at the pace its GPX times give, otherwise one point a second.") }
                    RowLayout {
                        spacing: 8
                        MButton { text: qsTr("Choose file…"); glyph: Theme.iconCodes.folder; variant: "tonal"; onClicked: routeDialog.open() }
                        Text {
                            text: dlg.routePath === "" ? qsTr("No route chosen") : dlg.routePath.split(/[\\/]/).pop()
                            color: Theme.textOnSurface
                            font.pixelSize: Theme.fontSizeBody
                            elide: Text.ElideMiddle
                            Layout.fillWidth: true
                            Layout.minimumWidth: 120
                        }
                        ValueBox {
                            id: routeSpeed
                            options: [1, 2, 4, 8, 16].map(n => ({ label: n + "×", value: String(n) }))
                            Layout.fillWidth: false
                            Layout.preferredWidth: 90
                            ToolTip.visible: hovered
                            ToolTip.text: qsTr("Speed")
                        }
                        MButton {
                            text: dlg.routePlaying ? qsTr("Stop") : qsTr("Play route")
                            glyph: dlg.routePlaying ? Theme.iconCodes.stop : Theme.iconCodes.play
                            variant: "filled"
                            enabled: dlg.routePath !== ""
                            onClicked: {
                                if (dlg.routePlaying)
                                    return adbManager.stopRoute()
                                const error = adbManager.playRoute(dlg.serial, dlg.routePath, Number(routeSpeed.value))
                                if (error !== "") dlg.fail(error)
                            }
                        }
                    }
                    Hint { visible: dlg.routeText !== ""; text: dlg.routeText }
                }

                // ---- Cellular ----
                ColumnLayout {
                    spacing: 8
                    GridLayout {
                        columns: 2
                        columnSpacing: 12
                        rowSpacing: 8
                        Layout.fillWidth: true
                        Label2 { text: qsTr("Network type") }
                        ValueBox {
                            id: speedBox
                            options: [
                                { label: qsTr("Full (no limit)"), value: "full" }, { label: "5G", value: "5g" },
                                { label: "LTE", value: "lte" }, { label: "HSDPA", value: "hsdpa" },
                                { label: "UMTS (3G)", value: "umts" }, { label: "EDGE", value: "edge" },
                                { label: "GPRS", value: "gprs" }, { label: "GSM", value: "gsm" }
                            ]
                            onActivated: dlg.run([["network", "speed", value], ["network", "delay", delayBox.value]],
                                                 qsTr("Network type: %1").arg(currentText))
                        }
                        Label2 { text: qsTr("Latency") }
                        ValueBox {
                            id: delayBox
                            options: [
                                { label: qsTr("None"), value: "none" }, { label: "UMTS (3G)", value: "umts" },
                                { label: "EDGE", value: "edge" }, { label: "GPRS", value: "gprs" }
                            ]
                            onActivated: dlg.run([["network", "delay", value]], qsTr("Latency: %1").arg(currentText))
                        }
                        Label2 { text: qsTr("Signal strength") }
                        ValueBox {
                            options: [
                                { label: qsTr("Great"), value: "4" }, { label: qsTr("Good"), value: "3" },
                                { label: qsTr("Moderate"), value: "2" }, { label: qsTr("Poor"), value: "1" },
                                { label: qsTr("None"), value: "0" }
                            ]
                            onActivated: dlg.run([["gsm", "signal-profile", value]],
                                                 qsTr("Signal strength: %1 (the device shows it within 15 s)").arg(currentText))
                        }
                        Label2 { text: qsTr("Voice status") }
                        ValueBox {
                            id: voiceBox
                            options: dlg.registration
                            onActivated: dlg.run([["gsm", "voice", value]], qsTr("Voice: %1").arg(currentText))
                        }
                        Label2 { text: qsTr("Data status") }
                        ValueBox {
                            id: dataBox
                            options: dlg.registration
                            onActivated: dlg.run([["gsm", "data", value]], qsTr("Data: %1").arg(currentText))
                        }
                    }
                    RowLayout {
                        spacing: 8
                        MCheckbox {
                            id: meterCheck
                            onToggled: {
                                checked = !checked
                                dlg.run([["gsm", "meter", checked ? "on" : "off"]],
                                        checked ? qsTr("Mobile data is metered") : qsTr("Mobile data is unmetered"))
                            }
                        }
                        Text { text: qsTr("Metered mobile data"); color: Theme.textOnSurface; font.pixelSize: Theme.fontSizeBody }
                    }
                    Item { Layout.fillHeight: true }
                }

                // ---- Battery ----
                ColumnLayout {
                    spacing: 8
                    Label2 { text: qsTr("Charge level") }
                    RowLayout {
                        spacing: 8
                        Slider {
                            id: batLevel
                            from: 0; to: 100; stepSize: 1; value: 100
                            Layout.fillWidth: true
                            onPressedChanged: if (!pressed) dlg.applyBattery()
                        }
                        Text { text: batLevel.value + "%"; color: Theme.textOnSurface; font.pixelSize: Theme.fontSizeBody; Layout.preferredWidth: 44 }
                    }
                    GridLayout {
                        columns: 2
                        columnSpacing: 12
                        rowSpacing: 8
                        Layout.fillWidth: true
                        Label2 { text: qsTr("Charger connection") }
                        ValueBox {
                            id: charger
                            options: [{ label: qsTr("None"), value: "off" }, { label: qsTr("AC charger"), value: "on" }]
                            onActivated: dlg.applyBattery()
                        }
                        Label2 { text: qsTr("Battery health") }
                        ValueBox {
                            id: batHealth
                            options: [
                                { label: qsTr("Good"), value: "good" }, { label: qsTr("Failed"), value: "failure" },
                                { label: qsTr("Dead"), value: "dead" }, { label: qsTr("Overvoltage"), value: "overvoltage" },
                                { label: qsTr("Overheated"), value: "overheat" }, { label: qsTr("Unknown"), value: "unknown" }
                            ]
                            onActivated: dlg.applyBattery()
                        }
                        Label2 { text: qsTr("Battery status") }
                        ValueBox {
                            id: batStatus
                            options: [
                                { label: qsTr("Unknown"), value: "unknown" }, { label: qsTr("Charging"), value: "charging" },
                                { label: qsTr("Discharging"), value: "discharging" }, { label: qsTr("Not charging"), value: "not-charging" },
                                { label: qsTr("Full"), value: "full" }
                            ]
                            onActivated: dlg.applyBattery()
                        }
                    }
                    Item { Layout.fillHeight: true }
                }

                // ---- Phone ----
                ColumnLayout {
                    spacing: 8
                    Hint { text: qsTr("Calls and messages arrive on the emulator as if from this number.") }
                    MTextField { id: phoneNumber; label: qsTr("From"); placeholderText: "+1 650 555 0100"; Layout.fillWidth: true }
                    RowLayout {
                        spacing: 8
                        MButton {
                            text: qsTr("Call device")
                            glyph: Theme.iconCodes.call
                            variant: "tonal"
                            onClicked: { const n = dlg.number(); if (n) dlg.run([["gsm", "call", n]], qsTr("Calling from %1").arg(n)) }
                        }
                        MButton {
                            text: qsTr("End call")
                            glyph: Theme.iconCodes.callEnd
                            variant: "outlined"
                            danger: true
                            onClicked: { const n = dlg.number(); if (n) dlg.run([["gsm", "cancel", n]], qsTr("Call ended")) }
                        }
                    }
                    MTextField { id: smsText; label: qsTr("Message"); placeholderText: qsTr("Hello from Kryu"); Layout.fillWidth: true; Layout.topMargin: 8 }
                    MButton {
                        text: qsTr("Send message")
                        glyph: Theme.iconCodes.sms
                        variant: "tonal"
                        onClicked: {
                            const n = dlg.number()
                            if (!n) return
                            if (smsText.text.trim() === "") return dlg.fail(qsTr("Write a message first."))
                            dlg.run([["sms", "send", n, smsText.text.trim()]], qsTr("Message sent from %1").arg(n))
                        }
                    }
                    Item { Layout.fillHeight: true }
                }

                // ---- Virtual sensors ----
                ColumnLayout {
                    spacing: 8
                    Hint { text: qsTr("Values the device's sensors report. Press Enter in a field to send it.") }
                    GridLayout {
                        columns: 3
                        columnSpacing: 10
                        rowSpacing: 6
                        Layout.fillWidth: true
                        Repeater {
                            model: dlg.envSensors
                            delegate: Label2 {
                                required property var modelData
                                required property int index
                                Layout.row: index
                                Layout.column: 0
                                text: modelData.label
                                opacity: dlg.sensorOn[modelData.name] === false ? 0.5 : 1
                            }
                        }
                        Repeater {
                            model: dlg.envSensors
                            delegate: MTextField {
                                required property var modelData
                                required property int index
                                Layout.row: index
                                Layout.column: 1
                                Layout.fillWidth: true
                                readonly property bool missing: dlg.sensorOn[modelData.name] === false
                                enabled: !missing
                                placeholderText: missing ? qsTr("Not on this device") : modelData.name === "magnetic-field" ? "22:5:-40" : "0"
                                text: missing ? "" : (sensorValues.values[modelData.name] || "")
                                onAccepted: {
                                    const v = text.trim()
                                    if (!/^-?\d+(\.\d+)?(:-?\d+(\.\d+)?)*$/.test(v))
                                        return dlg.fail(qsTr("Numbers only (x:y:z for the magnetic field)."))
                                    dlg.run([["sensor", "set", modelData.name, v]],
                                            qsTr("%1: %2 %3").arg(modelData.label).arg(v).arg(modelData.unit))
                                }
                            }
                        }
                        Repeater {
                            model: dlg.envSensors
                            delegate: Label2 {
                                required property var modelData
                                required property int index
                                Layout.row: index
                                Layout.column: 2
                                text: modelData.unit
                            }
                        }
                    }
                    Title { text: qsTr("Rotation"); Layout.topMargin: 8 }
                    RowLayout {
                        spacing: 8
                        MButton { text: qsTr("Rotate left"); glyph: Theme.iconCodes.rotateLeft; variant: "tonal"; onClicked: adbManager.rotate(dlg.serial, 1) }
                        MButton { text: qsTr("Rotate right"); glyph: Theme.iconCodes.rotateRight; variant: "tonal"; onClicked: adbManager.rotate(dlg.serial, -1) }
                    }
                    Item { Layout.fillHeight: true }
                }

                // ---- Fingerprint ----
                ColumnLayout {
                    spacing: 8
                    Hint { text: qsTr("Touches the emulator's fingerprint sensor with one of the fingers enrolled in its settings (Security › Fingerprint): Finger 1 is the first one enrolled.") }
                    RowLayout {
                        spacing: 8
                        ValueBox {
                            id: fingerBox
                            options: [1, 2, 3, 4, 5, 6, 7, 8, 9, 10].map(n => ({ label: qsTr("Finger %1").arg(n), value: String(n) }))
                            Layout.fillWidth: false
                            Layout.preferredWidth: 160
                        }
                        MButton {
                            text: qsTr("Touch the sensor")
                            glyph: Theme.iconCodes.fingerprint
                            variant: "filled"
                            onClicked: {
                                dlg.run([["finger", "touch", fingerBox.value]], qsTr("Touched with %1").arg(fingerBox.currentText))
                                fingerLift.restart()
                            }
                        }
                    }
                    // Lift the finger again, as a real touch does.
                    Timer { id: fingerLift; interval: 600; onTriggered: adbManager.emulatorCommands(dlg.serial, [["finger", "remove"]], "") }
                    Item { Layout.fillHeight: true }
                }

                // ---- Snapshots ----
                ColumnLayout {
                    spacing: 8
                    Hint { text: qsTr("Save the emulator's state now and go back to it later. Quick boot starts from default_boot.") }
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        radius: Theme.radiusSmall
                        color: Theme.surfaceContainer
                        border.color: Theme.outlineVariant
                        ListView {
                            anchors.fill: parent
                            anchors.margins: 4
                            clip: true
                            model: dlg.snapshots
                            delegate: MListItem {
                                required property string modelData
                                width: ListView.view.width
                                title: modelData
                                glyph: Theme.iconCodes.history
                                selected: dlg.selectedSnapshot === modelData
                                showDivider: false
                                onClicked: dlg.selectedSnapshot = modelData
                            }
                            Label2 {
                                anchors.centerIn: parent
                                visible: dlg.snapshots.length === 0
                                text: qsTr("No snapshots")
                            }
                        }
                    }
                    RowLayout {
                        spacing: 8
                        MButton {
                            text: qsTr("Load")
                            variant: "tonal"
                            enabled: dlg.selectedSnapshot !== ""
                            onClicked: dlg.run([["avd", "snapshot", "load", dlg.selectedSnapshot]],
                                               qsTr("Loaded %1").arg(dlg.selectedSnapshot))
                        }
                        MButton {
                            text: qsTr("Delete")
                            glyph: Theme.iconCodes.delete
                            variant: "outlined"
                            danger: true
                            enabled: dlg.selectedSnapshot !== ""
                            onClicked: {
                                const name = dlg.selectedSnapshot
                                AppState.confirm({
                                    title: qsTr("Delete the snapshot %1?").arg(name),
                                    text: name === "default_boot"
                                          ? qsTr("Quick boot starts from this one: the next start is a cold boot, and the emulator saves a new one when it closes.")
                                          : qsTr("The saved state is gone for good."),
                                    confirmText: qsTr("Delete"),
                                    danger: true,
                                    onAccepted: () => dlg.run([["avd", "snapshot", "delete", name]], qsTr("Deleted %1").arg(name))
                                })
                            }
                        }
                        Item { Layout.fillWidth: true }
                        MTextField { id: snapName; placeholderText: qsTr("New snapshot name"); Layout.fillWidth: false; Layout.preferredWidth: 200; onAccepted: saveSnap.clicked() }
                        MButton {
                            id: saveSnap
                            text: qsTr("Save now")
                            variant: "filled"
                            onClicked: {
                                const name = snapName.text.trim()
                                if (!/^[A-Za-z0-9_.-]{1,64}$/.test(name))
                                    return dlg.fail(qsTr("Snapshot names use letters, digits, dot, dash and underscore."))
                                dlg.status = qsTr("Saving %1 …").arg(name)
                                dlg.statusOk = true
                                adbManager.emulatorCommands(dlg.serial, [["avd", "snapshot", "save", name]], qsTr("Saved %1").arg(name))
                            }
                        }
                    }
                }
            }
        }

        Text {
            text: dlg.status
            visible: dlg.status !== ""
            color: dlg.statusOk ? Theme.textOnSurfaceVariant : Theme.error
            font.pixelSize: Theme.fontSizeSmall
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }
    }

    readonly property var registration: [
        { label: qsTr("Home"), value: "home" }, { label: qsTr("Roaming"), value: "roaming" },
        { label: qsTr("Searching"), value: "searching" }, { label: qsTr("Denied (emergency calls only)"), value: "denied" },
        { label: qsTr("Unregistered (off)"), value: "unregistered" }
    ]

    function applyBattery() {
        run([["power", "ac", charger.value], ["power", "status", batStatus.value],
             ["power", "health", batHealth.value], ["power", "capacity", String(batLevel.value)]],
            qsTr("Battery: %1%, %2, %3").arg(batLevel.value).arg(batStatus.currentText).arg(batHealth.currentText))
    }
    function number() {
        const n = phoneNumber.text.replace(/[\s()-]/g, "")
        if (!/^\+?[0-9#*]{1,20}$/.test(n)) {
            fail(qsTr("Enter a phone number (digits, + at the start)."))
            return ""
        }
        return n
    }
}
