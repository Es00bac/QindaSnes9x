// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk

// Settings → General: window behaviour and on-screen messages.
Tk.Flex {
    id: page
    direction: Tk.Flex.Column
    gap: Tk.Theme.space.xs

    // The core draws its frame-rate, clock and button extras only when it
    // also draws the messages (EmuConfig::eInscreen).
    readonly property bool corePainted: settings.revision >= 0 && settings.value("display_messages") === 1

    Tk.PropertyGroup {
        title: qsTr("Window")
        collapsible: false

        SettingSwitch { label: qsTr("Pause when the window loses focus"); key: "pause_emulation_when_unfocused" }
        SettingSwitch { label: qsTr("Go fullscreen when a ROM opens"); key: "fullscreen_on_open" }
    }

    Tk.PropertyGroup {
        title: qsTr("Messages")
        collapsible: false

        SettingChoice {
            label: qsTr("On-screen messages")
            key: "display_messages"
            choices: [
                { text: qsTr("QindaTK overlay"), value: 0 },
                { text: qsTr("Drawn into the picture"), value: 1 },
                { text: qsTr("Off"), value: 2 },
            ]
        }
        SettingSwitch {
            label: qsTr("Frame rate in the picture")
            key: "show_frame_rate"
            enabled: page.corePainted
            hint: page.corePainted ? "" : qsTr("Needs “Drawn into the picture”")
        }
        SettingSwitch {
            label: qsTr("Clock in the picture")
            key: "show_time"
            enabled: page.corePainted
        }
        SettingSwitch {
            label: qsTr("Pressed buttons in the picture")
            key: "show_pressed_keys"
            enabled: page.corePainted
        }
        SettingSwitch {
            label: qsTr("Speed indicators in the picture")
            key: "show_indicators"
            enabled: page.corePainted
        }
    }
}
