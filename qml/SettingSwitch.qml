// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk

// One boolean EmuConfig field as a labelled switch. Edits apply at once.
//
// AGENT-NOTE: the Binding element (not a plain `checked:` binding) keeps the
// switch following the setting after the user toggles it, so "Restore
// defaults" and the menu's checkable items move it too.
Tk.PropertyRow {
    id: row

    property string key: ""
    labelWidth: 230

    Tk.Switch {
        id: toggle
        tooltip: row.label
        onToggled: settings.setValue(row.key, toggle.checked)

        Binding {
            target: toggle
            property: "checked"
            value: settings.revision >= 0 && settings.value(row.key) === true
        }
    }
}
