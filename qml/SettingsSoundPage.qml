// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk

// Settings → Sound.
Tk.Flex {
    id: page
    direction: Tk.Flex.Column
    gap: Tk.Theme.space.xs

    Tk.Notice {
        visible: !emulator.audioAvailable
        variant: "warning"
        title: qsTr("Sound is unavailable")
        text: emulator.audioError.length > 0 ? emulator.audioError
                                             : qsTr("No audio device could be opened.")
    }

    Tk.PropertyGroup {
        title: qsTr("Output")
        collapsible: false

        SettingSwitch { label: qsTr("Mute"); key: "mute_audio" }
        SettingSwitch {
            label: qsTr("Mute while fast-forwarding or rewinding")
            key: "mute_audio_during_alternate_speed"
        }
        SettingChoice {
            label: qsTr("Output rate")
            key: "playback_rate"
            choices: [
                { text: qsTr("32 000 Hz"), value: 32000 },
                { text: qsTr("44 100 Hz"), value: 44100 },
                { text: qsTr("48 000 Hz"), value: 48000 },
                { text: qsTr("96 000 Hz"), value: 96000 },
            ]
        }
        SettingChoice {
            label: qsTr("Buffer")
            key: "audio_buffer_size_ms"
            choices: [
                { text: qsTr("32 ms — lowest latency"), value: 32 },
                { text: qsTr("48 ms"), value: 48 },
                { text: qsTr("64 ms"), value: 64 },
                { text: qsTr("96 ms"), value: 96 },
                { text: qsTr("128 ms — safest"), value: 128 },
            ]
        }
    }

    Tk.PropertyGroup {
        title: qsTr("Quality")
        collapsible: false

        SettingSwitch {
            label: qsTr("Dynamic rate control")
            key: "dynamic_rate_control"
            hint: qsTr("Bends the pitch imperceptibly so the buffer never runs dry")
        }
        SettingChoice {
            label: qsTr("Interpolation")
            key: "sound_filter"
            choices: [
                { text: qsTr("Gaussian (like the console)"), value: 2 },
                { text: qsTr("Cubic"), value: 3 },
                { text: qsTr("Sinc"), value: 4 },
                { text: qsTr("Linear"), value: 1 },
                { text: qsTr("Nearest"), value: 0 },
            ]
        }
    }
}
