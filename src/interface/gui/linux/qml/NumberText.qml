import QtQuick

// Text whose digits all have the same width, so a changing number does not move the text
// around it. Qt before 6.6 has no font features and keeps the digits of the font.
Text {
    Component.onCompleted: {
        if (font.features !== undefined)
            font.features = { "tnum": 1 }
    }
}
