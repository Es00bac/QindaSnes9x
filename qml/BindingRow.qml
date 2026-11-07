// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QindaTK as Tk

// One input (a SNES button or a hotkey) with its four binding slots.
// Click a slot to record a key or pad button; right-click it to clear it.
Tk.Flex {
    id: row

    property string name: ""
    property var slots: []       // [{config, label}] ×4
    property int capturingSlot: -1

    signal captureRequested(int slot)
    signal clearRequested(int slot)

    direction: Tk.Flex.Row
    align: Tk.Flex.Center
    gap: Tk.Theme.space.xs

    Tk.Label {
        text: row.name
        // A fixed column so every row's slots line up.
        Tk.Flex.basis: 140
        Tk.Flex.grow: 0
        Tk.Flex.shrink: 0
    }

    Repeater {
        model: row.slots

        delegate: Tk.Button {
            id: slotButton
            required property var modelData
            required property int index

            Tk.Flex.grow: 1
            Tk.Flex.basis: 0
            small: true
            variant: row.capturingSlot === index ? "accent" : "outline"
            text: row.capturingSlot === index ? qsTr("Press…")
                                              : (modelData.label.length > 0 ? modelData.label : "—")
            tooltip: qsTr("%1, binding %2. Click to set, right-click to clear.")
                         .arg(row.name).arg(index + 1)
            onClicked: row.captureRequested(index)

            TapHandler {
                acceptedButtons: Qt.RightButton
                onTapped: row.clearRequested(slotButton.index)
            }
        }
    }
}
