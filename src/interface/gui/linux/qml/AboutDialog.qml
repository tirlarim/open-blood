import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import QtQuick.Templates as T

Popup {
    id: about

    property string buildNumber
    property date buildDate

    parent: T.Overlay.overlay
    anchors.centerIn: parent
    modal: true
    padding: 24
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    T.Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, 0.6) }
    background: Rectangle { radius: 14; color: "#161618"; border.color: Qt.rgba(1, 1, 1, 0.16) }

    contentItem: RowLayout {
        spacing: 26
        ColumnLayout {
            Layout.preferredWidth: 170
            spacing: 4
            Image {
                Layout.alignment: Qt.AlignHCenter
                source: "image://svg/resource/qt/qml/OpenBlood/AppIcon.svg"
                sourceSize: Qt.size(64, 64)
            }
            Text { Layout.alignment: Qt.AlignHCenter; Layout.topMargin: 6; text: "OpenBlood"; color: Theme.text; font { pixelSize: 22; weight: Font.DemiBold } }
            Text {
                Layout.alignment: Qt.AlignHCenter
                text: "Version " + Qt.application.version + " · Build " + (about.buildNumber || "—")
                color: Theme.secondaryText
                font.pixelSize: 12
            }
            Text {
                Layout.alignment: Qt.AlignHCenter
                text: "Built " + about.buildDate.toLocaleDateString(Qt.locale("en_GB"), "d MMM yyyy")
                color: Theme.secondaryText
                font.pixelSize: 12
            }
        }
        Rectangle { Layout.fillHeight: true; implicitWidth: 1; color: Theme.border }
        ColumnLayout {
            spacing: 7
            Text { text: "Tirlarim"; color: Theme.text; font { pixelSize: 16; weight: Font.DemiBold } }
            Repeater {
                model: [
                    { title: "GitHub", url: "https://github.com/tirlarim/open-blood" },
                    { title: "openblood20k@gmail.com", url: "mailto:openblood20k@gmail.com" }
                ]
                delegate: RowLayout {
                    id: link
                    required property var modelData
                    spacing: 4
                    Text {
                        text: link.modelData.title
                        color: Theme.text
                        font { pixelSize: 13; underline: linkHover.hovered }
                    }
                    Icon { name: "external"; color: Theme.accent; implicitWidth: 13; implicitHeight: 13 }
                    HoverHandler { id: linkHover; cursorShape: Qt.PointingHandCursor }
                    TapHandler { onTapped: Qt.openUrlExternally(link.modelData.url) }
                }
            }
            Text { Layout.topMargin: 6; text: "PolyForm Noncommercial 1.0.0"; color: Theme.secondaryText; font.pixelSize: 12 }
            Text { text: "© 2026 Tirlarim"; color: Theme.secondaryText; font.pixelSize: 12 }
        }
    }
}
