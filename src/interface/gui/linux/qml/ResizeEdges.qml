import QtQuick

// Grips along the edges of a frameless window that start a system resize.
Item {
    id: edges

    required property Window window
    property int grip: 6

    anchors.fill: parent
    visible: window.visibility === Window.Windowed

    component Grip: MouseArea {
        required property int edges
        acceptedButtons: Qt.LeftButton
        onPressed: Window.window.startSystemResize(edges)
    }

    Grip { edges: Qt.LeftEdge; cursorShape: Qt.SizeHorCursor; x: 0; y: grip; width: grip; height: parent.height - 2 * grip }
    Grip { edges: Qt.RightEdge; cursorShape: Qt.SizeHorCursor; x: parent.width - grip; y: grip; width: grip; height: parent.height - 2 * grip }
    Grip { edges: Qt.TopEdge; cursorShape: Qt.SizeVerCursor; x: grip; y: 0; width: parent.width - 2 * grip; height: grip }
    Grip { edges: Qt.BottomEdge; cursorShape: Qt.SizeVerCursor; x: grip; y: parent.height - grip; width: parent.width - 2 * grip; height: grip }
    Grip { edges: Qt.LeftEdge | Qt.TopEdge; cursorShape: Qt.SizeFDiagCursor; x: 0; y: 0; width: grip * 2; height: grip * 2 }
    Grip { edges: Qt.RightEdge | Qt.TopEdge; cursorShape: Qt.SizeBDiagCursor; x: parent.width - 2 * grip; y: 0; width: grip * 2; height: grip * 2 }
    Grip { edges: Qt.LeftEdge | Qt.BottomEdge; cursorShape: Qt.SizeBDiagCursor; x: 0; y: parent.height - 2 * grip; width: grip * 2; height: grip * 2 }
    Grip { edges: Qt.RightEdge | Qt.BottomEdge; cursorShape: Qt.SizeFDiagCursor; x: parent.width - 2 * grip; y: parent.height - 2 * grip; width: grip * 2; height: grip * 2 }

    // A hairline frame, since the window has no shadow of its own.
    Rectangle {
        anchors.fill: parent
        color: "transparent"
        border.color: Qt.rgba(1, 1, 1, 0.18)
    }
}
