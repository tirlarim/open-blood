import QtQuick

// An indeterminate progress arc.
Item {
    id: spinner

    implicitWidth: 18
    implicitHeight: 18
    Accessible.role: Accessible.Animation
    Accessible.name: "Working with the mouse"

    Image {
        anchors.fill: parent
        sourceSize: Qt.size(Math.ceil(spinner.width * Screen.devicePixelRatio), Math.ceil(spinner.height * Screen.devicePixelRatio))
        source: "data:image/svg+xml;base64," + Qt.btoa(
            `<svg xmlns="http://www.w3.org/2000/svg" width="18" height="18" viewBox="0 0 18 18">`
            + `<circle cx="9" cy="9" r="7" fill="none" stroke="${Theme.track}" stroke-width="2.5"/>`
            + `<path d="M9 2 A7 7 0 0 1 15.9 7.8" fill="none" stroke="${Theme.accent}" stroke-width="2.5" stroke-linecap="round"/></svg>`)
        // `spinner.visible` is false while any ancestor is hidden. A hidden spinner that kept
        // turning would repaint the window on every frame.
        RotationAnimation on rotation {
            from: 0
            to: 360
            duration: 900
            loops: Animation.Infinite
            running: spinner.visible
        }
    }
}
