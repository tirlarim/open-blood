import QtQuick

// A TintButton that opens a ChoiceMenu below itself.
TintButton {
    id: drop

    property var choices: []
    signal chosen(var value)

    trailingIcon: "chevronUpDown"
    onClicked: menu.toggle(drop, 0, drop.height + 4)

    ChoiceMenu {
        id: menu
        choices: drop.choices
        onChosen: value => drop.chosen(value)
    }
}
