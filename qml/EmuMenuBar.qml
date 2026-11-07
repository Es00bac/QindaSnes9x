// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QindaTK as Tk

// In-window fallback menu bar: renders the ApplicationCoordinator's menu model
// with QindaTK menus. This is the fail-closed twin of the exported global menu
// — main.cpp keeps it visible exactly while the desktop export is not live.
// Shortcut strings are display-only here; keys are handled by Main.qml's
// Shortcut items, which activate the same action ids.
Tk.MenuBar {
    id: bar

    // ApplicationCoordinator.menus: [{id, label, actions: [{id, label,
    // shortcut, enabled, checkable, checked, destructive, ...}]}]
    property var menusModel: []

    signal activated(string actionId)

    Instantiator {
        model: bar.menusModel

        delegate: Tk.Menu {
            id: menuDelegate
            required property var modelData
            title: modelData.label

            Instantiator {
                model: menuDelegate.modelData.actions

                delegate: Tk.MenuItem {
                    required property var modelData
                    text: modelData.label
                    shortcut: modelData.shortcut
                    checkable: modelData.checkable
                    checked: modelData.checked
                    enabled: modelData.enabled
                    danger: modelData.destructive
                    onTriggered: bar.activated(modelData.id)
                }

                onObjectAdded: function(index, object) {
                    menuDelegate.insertItem(index, object);
                }
                onObjectRemoved: function(index, object) {
                    menuDelegate.removeItem(object);
                }
            }
        }

        onObjectAdded: function(index, object) {
            bar.insertMenu(index, object);
        }
        onObjectRemoved: function(index, object) {
            bar.removeMenu(object);
        }
    }
}
