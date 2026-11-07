// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QindaTK as Tk

// Settings → Controls: controller ports, the five pads' bindings and the
// emulator hotkeys. Recording listens to the keyboard here and to gamepads on
// the emulation thread (EmuSession::beginGamepadCapture); whichever input
// arrives first wins.
Tk.Flex {
    id: page
    direction: Tk.Flex.Column
    gap: Tk.Theme.space.sm

    property int port: 0
    // {kind: "pad" | "hotkey", id, slot, name} while recording, else null.
    property var target: null

    readonly property var padRows: settings.revision >= 0 ? settings.padBindings(page.port) : []
    readonly property var hotkeyRows: settings.revision >= 0 ? settings.hotkeyBindings() : []

    function begin(kind, id, slot, name) {
        page.target = { kind: kind, id: id, slot: slot, name: name };
        emulator.beginGamepadCapture();
        captureSink.forceActiveFocus();
    }

    function cancel() {
        emulator.cancelGamepadCapture();
        page.target = null;
    }

    function apply(configString) {
        const t = page.target;
        if (t === null) {
            return;
        }
        page.target = null;
        emulator.cancelGamepadCapture();
        if (t.kind === "pad") {
            settings.setPadBinding(page.port, t.id, t.slot, configString);
        } else {
            settings.setHotkeyBinding(t.id, t.slot, configString);
        }
    }

    function clear(kind, id, slot) {
        if (kind === "pad") {
            settings.setPadBinding(page.port, id, slot, "");
        } else {
            settings.setHotkeyBinding(id, slot, "");
        }
    }

    Connections {
        target: emulator
        function onGamepadCaptured(configString) { page.apply(configString); }
    }

    // Invisible keyboard sink that owns focus while recording.
    Item {
        id: captureSink
        width: 0
        height: 0
        Keys.onPressed: function(event) {
            event.accepted = true;
            if (event.isAutoRepeat || page.target === null) {
                return;
            }
            if (event.key === Qt.Key_Escape) {
                page.cancel();
                return;
            }
            page.apply(settings.keyBindingConfig(event.key));
        }
        onActiveFocusChanged: {
            if (!activeFocus && page.target !== null) {
                page.cancel();
            }
        }
    }

    Tk.PropertyGroup {
        title: qsTr("Ports")
        collapsible: false

        SettingChoice {
            label: qsTr("Plugged in")
            key: "port_configuration"
            choices: [
                { text: qsTr("One controller"), value: 0 },
                { text: qsTr("Two controllers"), value: 1 },
                { text: qsTr("Mouse + controller"), value: 2 },
                { text: qsTr("Super Scope + controller"), value: 3 },
                { text: qsTr("Controller + multitap (5 players)"), value: 4 },
            ]
        }
        Tk.PropertyRow {
            label: qsTr("Gamepads")
            labelWidth: 230

            Tk.Label {
                width: 320
                wrapMode: Text.WordWrap
                muted: emulator.gamepads.length === 0
                text: emulator.gamepads.length > 0 ? emulator.gamepads.join("\n")
                                                   : qsTr("None connected — the keyboard drives Pad 1")
            }
        }
    }

    Tk.Flex {
        direction: Tk.Flex.Row
        align: Tk.Flex.Center
        gap: Tk.Theme.space.sm

        Tk.Segmented {
            model: [qsTr("Pad 1"), qsTr("Pad 2"), qsTr("Pad 3"), qsTr("Pad 4"), qsTr("Pad 5")]
            currentIndex: page.port
            tooltip: qsTr("Pad to edit")
            onActivated: function(index) {
                page.cancel();
                page.port = index;
            }
        }
        Tk.Spacer {}
        Tk.Button {
            text: qsTr("Map Gamepads")
            iconName: "gamepad-2"
            small: true
            tooltip: qsTr("Give each connected gamepad the SNES layout on the matching pad")
            onClicked: emulator.mapGamepads()
        }
        Tk.Button {
            text: page.port === 0 ? qsTr("Reset Pad") : qsTr("Clear Pad")
            iconName: "rotate-ccw"
            small: true
            variant: "ghost"
            tooltip: page.port === 0 ? qsTr("Restore the keyboard layout for Pad 1")
                                     : qsTr("Remove every binding of this pad")
            onClicked: settings.resetPadBindings(page.port)
        }
    }

    Tk.Notice {
        visible: page.target !== null
        variant: "info"
        title: page.target !== null ? qsTr("Recording %1").arg(page.target.name) : ""
        text: qsTr("Press a key or a gamepad button. Esc cancels.")

        Tk.Button {
            text: qsTr("Cancel")
            small: true
            onClicked: page.cancel()
        }
    }

    Tk.SectionHeader { title: qsTr("Buttons — Pad %1").arg(page.port + 1) }

    Repeater {
        model: page.padRows

        delegate: BindingRow {
            required property var modelData
            name: modelData.name
            slots: modelData.slots
            capturingSlot: page.target !== null && page.target.kind === "pad"
                           && page.target.id === modelData.button ? page.target.slot : -1
            onCaptureRequested: function(slot) { page.begin("pad", modelData.button, slot, modelData.name); }
            onClearRequested: function(slot) { page.clear("pad", modelData.button, slot); }
        }
    }

    Tk.SectionHeader { title: qsTr("Hotkeys") }

    Repeater {
        model: page.hotkeyRows

        delegate: BindingRow {
            required property var modelData
            name: modelData.name
            slots: modelData.slots
            capturingSlot: page.target !== null && page.target.kind === "hotkey"
                           && page.target.id === modelData.shortcut ? page.target.slot : -1
            onCaptureRequested: function(slot) { page.begin("hotkey", modelData.shortcut, slot, modelData.name); }
            onClearRequested: function(slot) { page.clear("hotkey", modelData.shortcut, slot); }
        }
    }

    Tk.Label {
        text: qsTr("Menu shortcuts (Ctrl+O, F2, F11 …) are listed in the menus and are always available.")
        muted: true
        wrapMode: Text.WordWrap
    }
}
