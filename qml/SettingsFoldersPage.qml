// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Dialogs as Dialogs
import QindaTK as Tk

// Settings → Folders: where cartridge saves, states, cheats and patches live.
// Paths resolve the moment a ROM loads. Upstream's defaults keep everything
// next to the ROM; with matching choices, upstream snes9x and this frontend
// read and write the same save files.
Tk.Flex {
    id: page
    direction: Tk.Flex.Column
    gap: Tk.Theme.space.xs

    readonly property var kinds: [
        { title: qsTr("Cartridge saves (SRAM)"), location: "sram_location", folder: "sram_folder" },
        { title: qsTr("Save states"), location: "state_location", folder: "state_folder" },
        { title: qsTr("Cheats"), location: "cheat_location", folder: "cheat_folder" },
        { title: qsTr("Patches (IPS / BPS / UPS)"), location: "patch_location", folder: "patch_folder" },
    ]
    property string browsingKey: ""

    Tk.Label {
        text: qsTr("Config folder: %1").arg(settings.configDir)
        muted: true
        selectable: true
        wrapMode: Text.WrapAnywhere
    }

    Repeater {
        model: page.kinds

        delegate: Tk.PropertyGroup {
            id: group
            required property var modelData
            title: modelData.title
            collapsible: false

            readonly property bool custom: settings.revision >= 0 && settings.value(modelData.location) === 2

            SettingChoice {
                label: qsTr("Keep them")
                key: group.modelData.location
                choices: [
                    { text: qsTr("Next to the ROM"), value: 0 },
                    { text: qsTr("In the config folder"), value: 1 },
                    { text: qsTr("In a folder I choose"), value: 2 },
                ]
            }

            Tk.PropertyRow {
                label: qsTr("Folder")
                labelWidth: 230
                visible: group.custom

                Tk.Flex {
                    direction: Tk.Flex.Row
                    gap: Tk.Theme.space.xs
                    width: 320

                    Tk.TextField {
                        id: pathField
                        Tk.Flex.grow: 1
                        mono: true
                        placeholderText: qsTr("/path/to/folder")
                        tooltip: group.modelData.title
                        onEditingFinished: settings.setValue(group.modelData.folder, pathField.text)

                        Binding {
                            target: pathField
                            property: "text"
                            value: settings.revision >= 0 ? settings.value(group.modelData.folder) : ""
                        }
                    }
                    Tk.Button {
                        text: qsTr("Browse…")
                        small: true
                        onClicked: {
                            page.browsingKey = group.modelData.folder;
                            folderDialog.open();
                        }
                    }
                }
            }
        }
    }

    Dialogs.FolderDialog {
        id: folderDialog
        title: qsTr("Choose a folder")
        onAccepted: {
            const url = String(selectedFolder);
            settings.setValue(page.browsingKey, decodeURIComponent(url.replace(/^file:\/\//, "")));
        }
    }
}
