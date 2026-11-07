// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk

// Settings → Display: scaling and picture shape.
Tk.Flex {
    id: page
    direction: Tk.Flex.Column
    gap: Tk.Theme.space.xs

    readonly property var aspectChoices: [
        { text: qsTr("4:3 — as on a TV"), numerator: 4, denominator: 3 },
        { text: qsTr("8:7 — square pixels"), numerator: 8, denominator: 7 },
        { text: qsTr("16:9 — widescreen stretch"), numerator: 16, denominator: 9 },
    ]

    function aspectIndex(revision) {
        const n = settings.value("aspect_ratio_numerator");
        const d = settings.value("aspect_ratio_denominator");
        for (let i = 0; i < aspectChoices.length; ++i) {
            if (aspectChoices[i].numerator * d === aspectChoices[i].denominator * n) {
                return i;
            }
        }
        return -1;
    }

    Tk.PropertyGroup {
        title: qsTr("Scaling")
        collapsible: false

        SettingSwitch { label: qsTr("Smooth scaling"); key: "bilinear_filter" }
        SettingSwitch {
            label: qsTr("Integer scaling")
            key: "use_integer_scaling"
            hint: qsTr("Whole-number zoom for even pixels")
        }
    }

    Tk.PropertyGroup {
        title: qsTr("Picture shape")
        collapsible: false

        SettingSwitch { label: qsTr("Keep aspect ratio"); key: "maintain_aspect_ratio" }

        Tk.PropertyRow {
            label: qsTr("Aspect ratio")
            labelWidth: 230
            enabled: settings.revision >= 0 && settings.value("maintain_aspect_ratio") === true

            Tk.ComboBox {
                id: aspectCombo
                width: 220
                model: page.aspectChoices
                textRole: "text"
                tooltip: qsTr("Aspect ratio")
                onActivated: function(index) {
                    settings.setValue("aspect_ratio_numerator", page.aspectChoices[index].numerator);
                    settings.setValue("aspect_ratio_denominator", page.aspectChoices[index].denominator);
                }

                Binding {
                    target: aspectCombo
                    property: "currentIndex"
                    value: page.aspectIndex(settings.revision)
                }
            }
        }

        SettingSwitch {
            label: qsTr("Show overscan lines")
            key: "show_overscan"
            hint: qsTr("The extra lines some games draw at the edges")
        }
        SettingChoice {
            label: qsTr("High-resolution modes")
            key: "high_resolution_effect"
            choices: [
                { text: qsTr("Show as the game draws them"), value: 0 },
                { text: qsTr("Blend down to 256 wide"), value: 1 },
                { text: qsTr("Always 512 wide"), value: 2 },
            ]
        }
    }
}
