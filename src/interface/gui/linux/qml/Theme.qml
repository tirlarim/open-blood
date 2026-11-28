pragma Singleton
import QtQuick

// The OpenBlood palette, shared with the macOS app: a black canvas, dark panels, and the
// Bloody red.
QtObject {
    readonly property color accent: "#ff0013"
    readonly property color accentTint: Qt.rgba(1, 0, 0.07, 0.16)
    readonly property color accentHover: Qt.rgba(1, 0, 0.07, 0.22)
    readonly property color canvas: "#000000"
    readonly property color panel: "#1a1a1d"
    readonly property color chrome: "#101012"
    readonly property color inset: "#0b0b0c"
    readonly property color popup: "#232326"
    readonly property color button: "#3a3a3d"
    readonly property color text: "#ffffff"
    readonly property color secondaryText: Qt.rgba(1, 1, 1, 0.66)
    readonly property color tertiaryText: Qt.rgba(1, 1, 1, 0.42)
    readonly property color border: Qt.rgba(1, 1, 1, 0.13)
    readonly property color track: "#3a3a3d"

    function number(value) {
        return Number(value).toLocaleString(Qt.locale(), "f", 0)
    }

    // An image://svg URL for SVG markup. The provider draws it with the Qt SVG library, so
    // no SVG image plugin is needed. The markup goes in base64url, which a URL path keeps.
    function svgSource(markup) {
        return "image://svg/data/" + Qt.btoa(markup).replace(/\+/g, "-").replace(/\//g, "_")
    }
}
