import QtQuick

// A line icon drawn on a 24-point grid, so it takes any color and size.
Item {
    id: icon

    property string name
    property color color: "white"
    property real lineWidth: 1.8

    implicitWidth: 18
    implicitHeight: 18

    readonly property var paths: ({
        mouse: "M12 3 C8.7 3 6 5.7 6 9 L6 15 C6 18.3 8.7 21 12 21 C15.3 21 18 18.3 18 15 L18 9 C18 5.7 15.3 3 12 3 Z M12 7 L12 10.5",
        crosshair: "M20 12 A8 8 0 1 1 4 12 A8 8 0 1 1 20 12 M12 2 L12 7 M12 17 L12 22 M2 12 L7 12 M17 12 L22 12",
        buttons: "M7 8 L17 8 A4.5 4.5 0 0 1 21.5 12.5 L21.5 14 A3.5 3.5 0 0 1 15.2 16.1 L14.5 15 L9.5 15 L8.8 16.1 A3.5 3.5 0 0 1 2.5 14 L2.5 12.5 A4.5 4.5 0 0 1 7 8 Z M7.5 10.5 L7.5 13.5 M6 12 L9 12 M15.5 11 L15.5 11.01 M17.5 13 L17.5 13.01",
        gauge: "M4.2 17.5 A9 9 0 1 1 19.8 17.5 M12 14 L16 9.5 M13 14 A1 1 0 1 1 11 14 A1 1 0 1 1 13 14",
        bulb: "M9.5 18 L14.5 18 M10.5 21 L13.5 21 M12 3 A6 6 0 0 0 8.4 13.8 C9.1 14.4 9.5 15.1 9.5 16 L9.5 18 M14.5 18 L14.5 16 C14.5 15.1 14.9 14.4 15.6 13.8 A6 6 0 0 0 12 3",
        keyboard: "M3.5 6.5 L20.5 6.5 L20.5 17.5 L3.5 17.5 Z M7 10 L7 10.01 M10.3 10 L10.3 10.01 M13.6 10 L13.6 10.01 M17 10 L17 10.01 M7.5 14 L16.5 14",
        chip: "M7 7 L17 7 L17 17 L7 17 Z M10 10 L14 10 L14 14 L10 14 Z M10 3 L10 7 M14 3 L14 7 M10 17 L10 21 M14 17 L14 21 M3 10 L7 10 M3 14 L7 14 M17 10 L21 10 M17 14 L21 14",
        device: "M3 13 L5.5 6 L18.5 6 L21 13 L21 18 L3 18 Z M3 13 L21 13 M17 15.5 L17 15.51",
        pencil: "M5 19 L8.5 18.2 L18.6 8.1 A2 2 0 0 0 15.9 5.4 L5.8 15.5 Z",
        check: "M5 12.5 L10 17 L19 7",
        chevronDown: "M7 10 L12 15 L17 10",
        chevronUpDown: "M8 9.5 L12 5.5 L16 9.5 M8 14.5 L12 18.5 L16 14.5",
        chevronRight: "M10 7 L15 12 L10 17",
        warning: "M12 4 L21 19.5 L3 19.5 Z M12 10 L12 14 M12 16.8 L12 16.81",
        refresh: "M19.5 11 A7.5 7.5 0 1 0 17.3 17.3 M19.5 5 L19.5 11 L13.5 11",
        speaker: "M4 9.5 L7.5 9.5 L12 5.5 L12 18.5 L7.5 14.5 L4 14.5 Z M15.5 9.5 A3.5 3.5 0 0 1 15.5 14.5 M18 7 A7 7 0 0 1 18 17",
        target: "M20 12 A8 8 0 1 1 4 12 A8 8 0 1 1 20 12 M16 12 A4 4 0 1 1 8 12 A4 4 0 1 1 16 12 M12.5 12 A0.5 0.5 0 1 1 11.5 12 A0.5 0.5 0 1 1 12.5 12",
        minusCircle: "M20 12 A8 8 0 1 1 4 12 A8 8 0 1 1 20 12 M8.5 12 L15.5 12",
        plusCircle: "M20 12 A8 8 0 1 1 4 12 A8 8 0 1 1 20 12 M8.5 12 L15.5 12 M12 8.5 L12 15.5",
        copy: "M9 9 L19 9 L19 19 L9 19 Z M5 15 L5 5 L15 5",
        menu: "M5 7 L19 7 M5 12 L19 12 M5 17 L19 17",
        close: "M7 7 L17 17 M17 7 L7 17",
        sidebar: "M4 5 L20 5 L20 19 L4 19 Z M10 5 L10 19",
        arrowLeft: "M19 12 L5 12 M11 6 L5 12 L11 18",
        arrowRight: "M5 12 L19 12 M13 6 L19 12 L13 18",
        arrowUp: "M12 19 L12 5 M6 11 L12 5 L18 11",
        arrowDown: "M12 5 L12 19 M6 13 L12 19 L18 13",
        lock: "M6 11 L18 11 L18 20 L6 20 Z M8.5 11 L8.5 8 A3.5 3.5 0 0 1 15.5 8 L15.5 11",
        plug: "M9 3 L9 8 M15 3 L15 8 M6 8 L18 8 L18 11 A6 6 0 0 1 6 11 Z M12 17 L12 21",
        sliders: "M4 7 L20 7 M4 17 L20 17 M15 7 A2 2 0 1 1 15 7.01 M9 17 A2 2 0 1 1 9 17.01",
        undo: "M9 14 L4 9 L9 4 M4 9 L14 9 A6 6 0 0 1 14 21 L11 21",
        windowMinimize: "M7 12 L17 12",
        windowMaximize: "M7 7 L17 7 L17 17 L7 17 Z",
        windowRestore: "M9 9 L17 9 L17 17 L9 17 Z M7 15 L7 7 L15 7",
        external: "M14 5 L19 5 L19 10 M19 5 L11 13 M17 14 L17 19 L5 19 L5 7 L10 7"
    })

    // Rasterized from SVG at the screen's density, so every GPU draws the same antialiased
    // strokes.
    Image {
        anchors.fill: parent
        visible: icon.name !== ""
        sourceSize: Qt.size(Math.ceil(icon.width * Screen.devicePixelRatio), Math.ceil(icon.height * Screen.devicePixelRatio))
        source: {
            const path = icon.paths[icon.name]
            if (!path)
                return ""
            const c = icon.color
            const stroke = `rgb(${Math.round(c.r * 255)},${Math.round(c.g * 255)},${Math.round(c.b * 255)})`
            const svg = `<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" viewBox="0 0 24 24">`
                + `<path d="${path}" fill="none" stroke="${stroke}" stroke-opacity="${c.a}" stroke-width="${icon.lineWidth}"`
                + ` stroke-linecap="round" stroke-linejoin="round"/></svg>`
            return "data:image/svg+xml;base64," + Qt.btoa(svg)
        }
    }
}
