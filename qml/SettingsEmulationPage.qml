// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk

// Settings → Emulation: speed, rewind, saving and accuracy hacks.
Tk.Flex {
    id: page
    direction: Tk.Flex.Column
    gap: Tk.Theme.space.xs

    Tk.PropertyGroup {
        title: qsTr("Speed")
        collapsible: false

        SettingChoice {
            label: qsTr("Speed control")
            key: "speed_sync_method"
            choices: [
                { text: qsTr("Timer (console rate)"), value: 0 },
                { text: qsTr("Follow the sound card"), value: 2 },
                { text: qsTr("Unlimited"), value: 3 },
            ]
        }
        SettingChoice {
            label: qsTr("Fast-forward speed")
            key: "fast_forward_skip_frames"
            choices: [
                { text: qsTr("About 2× (draw every 2nd frame)"), value: 1 },
                { text: qsTr("About 4×"), value: 3 },
                { text: qsTr("About 6×"), value: 5 },
                { text: qsTr("Up to 10× (draw every 10th frame)"), value: 9 },
                { text: qsTr("As fast as possible"), value: 29 },
            ]
        }
    }

    Tk.PropertyGroup {
        title: qsTr("Rewind and saving")
        collapsible: false

        SettingChoice {
            label: qsTr("Rewind memory")
            key: "rewind_buffer_size"
            choices: [
                { text: qsTr("Off"), value: 0 },
                { text: qsTr("16 MB"), value: 16 },
                { text: qsTr("32 MB"), value: 32 },
                { text: qsTr("64 MB"), value: 64 },
                { text: qsTr("128 MB"), value: 128 },
                { text: qsTr("256 MB"), value: 256 },
            ]
        }
        SettingChoice {
            label: qsTr("Rewind steps")
            key: "rewind_frame_interval"
            enabled: settings.revision >= 0 && settings.value("rewind_buffer_size") > 0
            choices: [
                { text: qsTr("Every frame (smoothest)"), value: 1 },
                { text: qsTr("Every 2 frames"), value: 2 },
                { text: qsTr("Every 5 frames"), value: 5 },
                { text: qsTr("Every 10 frames (longest)"), value: 10 },
            ]
        }
        SettingChoice {
            label: qsTr("Write cartridge saves")
            key: "sram_save_interval"
            choices: [
                { text: qsTr("When the game closes"), value: 0 },
                { text: qsTr("5 s after the game saves"), value: 5 },
                { text: qsTr("30 s after the game saves"), value: 30 },
                { text: qsTr("60 s after the game saves"), value: 60 },
            ]
        }
    }

    Tk.PropertyGroup {
        title: qsTr("Hacks")
        collapsible: false

        SettingChoice {
            label: qsTr("Overclock the CPU")
            key: "overclock"
            choices: [
                { text: qsTr("Off"), value: 0 },
                { text: qsTr("FastROM timing"), value: 1 },
                { text: qsTr("Low"), value: 2 },
                { text: qsTr("High"), value: 3 },
            ]
        }
        SettingChoice {
            label: qsTr("SuperFX clock")
            key: "superfx_clock_multiplier"
            choices: [
                { text: qsTr("100% (console)"), value: 100 },
                { text: qsTr("150%"), value: 150 },
                { text: qsTr("200%"), value: 200 },
                { text: qsTr("300%"), value: 300 },
            ]
        }
        SettingSwitch {
            label: qsTr("Remove the sprite limit")
            key: "remove_sprite_limit"
            hint: qsTr("Stops flicker; some games rely on the limit")
        }
        SettingSwitch { label: qsTr("Allow invalid VRAM access"); key: "allow_invalid_vram_access" }
        SettingSwitch { label: qsTr("Allow opposite d-pad directions"); key: "allow_opposing_dpad_directions" }
    }
}
