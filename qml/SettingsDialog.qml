// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk

// The Settings dialog. Every edit applies and saves immediately (see
// EmuSettings); the game pauses while the dialog is open.
//
// AGENT-NOTE: Tk.Dialog marks most Popup properties FINAL (controls.md
// "Dialog property names"); this component's own state is prefixed
// (`pageIndex`, not `currentIndex`) to stay clear of them.
Tk.Dialog {
    id: dialog

    property int pageIndex: 0
    readonly property var pageKeys: ["general", "display", "sound", "emulation", "controls", "folders"]

    function openPage(key) {
        const index = dialog.pageKeys.indexOf(key);
        dialog.pageIndex = index >= 0 ? index : dialog.pageIndex;
        dialog.open();
    }

    title: qsTr("Settings")
    subtitle: qsTr("Changes apply right away")
    dialogWidth: 680
    primaryText: qsTr("Done")
    secondaryText: ""
    tertiaryText: qsTr("Restore Defaults")
    onTertiary: settings.restoreDefaults()

    onOpened: emulator.setUiBlocking(true)
    onClosed: emulator.setUiBlocking(false)

    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.md
        width: parent ? parent.width : implicitWidth

        Tk.TabStrip {
            id: tabs
            model: [
                { text: qsTr("General"), iconName: "settings" },
                { text: qsTr("Display"), iconName: "monitor" },
                { text: qsTr("Sound"), iconName: "volume-2" },
                { text: qsTr("Emulation"), iconName: "cpu" },
                { text: qsTr("Controls"), iconName: "gamepad-2" },
                { text: qsTr("Folders"), iconName: "folder" },
            ]
            currentIndex: dialog.pageIndex
            onTabActivated: function(index) { dialog.pageIndex = index; }
        }

        // Only the chosen page is built; switching rebuilds it from the
        // settings model, which is cheap and keeps every page current.
        Loader {
            id: pageLoader
            Tk.Flex.alignSelf: Tk.Flex.Stretch
            sourceComponent: [generalPage, displayPage, soundPage, emulationPage,
                              controlsPage, foldersPage][dialog.pageIndex]
            onLoaded: item.width = Qt.binding(() => pageLoader.width)
        }
    }

    Component { id: generalPage; SettingsGeneralPage {} }
    Component { id: displayPage; SettingsDisplayPage {} }
    Component { id: soundPage; SettingsSoundPage {} }
    Component { id: emulationPage; SettingsEmulationPage {} }
    Component { id: controlsPage; ControlsPage {} }
    Component { id: foldersPage; SettingsFoldersPage {} }
}
