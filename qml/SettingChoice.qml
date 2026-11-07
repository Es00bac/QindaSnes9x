// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk

// One enumerated EmuConfig field as a labelled combo box.
// `choices` is [{text, value}]; the stored value is matched with ==, so ints
// and doubles from the config compare naturally.
Tk.PropertyRow {
    id: row

    property string key: ""
    labelWidth: 230
    property var choices: []

    function indexFor(revision, stored) {
        for (let i = 0; i < row.choices.length; ++i) {
            if (row.choices[i].value == stored) {
                return i;
            }
        }
        return -1;
    }

    Tk.ComboBox {
        id: combo
        width: 220
        model: row.choices
        textRole: "text"
        tooltip: row.label
        onActivated: function(index) {
            settings.setValue(row.key, row.choices[index].value);
        }

        Binding {
            target: combo
            property: "currentIndex"
            value: row.indexFor(settings.revision, settings.value(row.key))
        }
    }
}
