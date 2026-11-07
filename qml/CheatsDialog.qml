// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QindaTK as Tk

// Cheats for the running game. Codes may be Game Genie, Pro Action Replay
// or raw address=value; several codes joined with "+" form one cheat. The
// core keeps the list and saves it with the game's SRAM (.cht).
Tk.Dialog {
    id: dialog

    property var cheatRows: []
    property string errorText: ""

    function refresh() {
        dialog.cheatRows = emulator.cheats();
    }

    title: qsTr("Cheats")
    subtitle: emulator.romTitle
    dialogWidth: 620
    primaryText: qsTr("Done")
    secondaryText: ""
    tertiaryText: qsTr("Import from Database")
    onTertiary: {
        dialog.errorText = emulator.importCheatDatabase();
        dialog.refresh();
        dialog.open(); // the tertiary button would otherwise close the dialog
    }

    onOpened: {
        dialog.errorText = "";
        dialog.refresh();
        emulator.setUiBlocking(true);
        nameField.forceActiveFocus();
    }
    onClosed: emulator.setUiBlocking(false)

    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        width: parent ? parent.width : implicitWidth

        Tk.Flex {
            direction: Tk.Flex.Row
            align: Tk.Flex.Center
            gap: Tk.Theme.space.xs

            Tk.TextField {
                id: nameField
                Tk.Flex.grow: 2
                Tk.Flex.basis: 0
                placeholderText: qsTr("Description")
                tooltip: qsTr("Description")
                onAccepted: codeField.forceActiveFocus()
            }
            Tk.TextField {
                id: codeField
                Tk.Flex.grow: 3
                Tk.Flex.basis: 0
                mono: true
                error: dialog.errorText.length > 0
                placeholderText: qsTr("Code, e.g. DD62-6DAD or 7E0019=FF")
                tooltip: qsTr("Cheat code")
                onAccepted: addButton.clicked()
            }
            Tk.Button {
                id: addButton
                text: qsTr("Add")
                iconName: "plus"
                variant: "accent"
                small: true
                onClicked: {
                    dialog.errorText = emulator.addCheat(nameField.text, codeField.text);
                    if (dialog.errorText.length === 0) {
                        nameField.text = "";
                        codeField.text = "";
                        nameField.forceActiveFocus();
                    }
                    dialog.refresh();
                }
            }
        }

        Tk.Label {
            visible: dialog.errorText.length > 0
            text: dialog.errorText
            color: Tk.Theme.color.danger
            wrapMode: Text.WordWrap
        }

        Tk.SectionHeader {
            title: qsTr("Cheats")
            count: dialog.cheatRows.length

            Tk.Button {
                text: qsTr("Remove All")
                small: true
                variant: "ghost"
                enabled: dialog.cheatRows.length > 0
                onClicked: {
                    emulator.removeAllCheats();
                    dialog.refresh();
                }
            }
        }

        Tk.Label {
            visible: dialog.cheatRows.length === 0
            text: qsTr("No cheats yet. Add a code above or import this game's entries from the bundled database.")
            muted: true
            wrapMode: Text.WordWrap
        }

        Repeater {
            model: dialog.cheatRows

            delegate: Tk.Flex {
                id: cheatRow
                required property var modelData
                required property int index

                direction: Tk.Flex.Row
                align: Tk.Flex.Center
                gap: Tk.Theme.space.sm

                Tk.CheckBox {
                    checked: cheatRow.modelData.enabled
                    tooltip: qsTr("Enable %1").arg(cheatRow.modelData.name)
                    onToggled: {
                        emulator.setCheatEnabled(cheatRow.index, checked);
                        dialog.refresh();
                    }
                }
                Tk.Label {
                    Tk.Flex.grow: 1
                    Tk.Flex.basis: 0
                    text: cheatRow.modelData.name
                }
                Tk.Label {
                    Tk.Flex.grow: 1
                    Tk.Flex.basis: 0
                    text: cheatRow.modelData.code
                    mono: true
                    muted: true
                }
                Tk.IconButton {
                    iconName: "trash-2"
                    small: true
                    danger: true
                    tooltip: qsTr("Remove %1").arg(cheatRow.modelData.name)
                    onClicked: {
                        emulator.removeCheat(cheatRow.index);
                        dialog.refresh();
                    }
                }
            }
        }
    }
}
