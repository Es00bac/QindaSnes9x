// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QindaTK as Tk

// Overlay drawn over the game picture: short-lived messages (state saved,
// pad connected, core notices) at the picture's top-left, and the speed state
// (paused, fast-forward, rewind) at its top-right.
Item {
    id: layer

    property rect videoRect: Qt.rect(0, 0, width, height)
    readonly property real inset: Tk.Theme.space.md

    function post(text, variant) {
        messages.append({ text: text, variant: variant, born: Date.now() });
        while (messages.count > 3) {
            messages.remove(0);
        }
        expiry.restart();
    }

    ListModel { id: messages }

    Timer {
        id: expiry
        interval: 400
        repeat: true
        onTriggered: {
            const now = Date.now();
            while (messages.count > 0 && now - messages.get(0).born > 2600) {
                messages.remove(0);
            }
            if (messages.count === 0) {
                stop();
            }
        }
    }

    Tk.Flex {
        x: layer.videoRect.x + layer.inset
        y: layer.videoRect.y + layer.inset
        width: Math.max(0, layer.videoRect.width - layer.inset * 2 - speedBadges.width)
        direction: Tk.Flex.Column
        align: Tk.Flex.Start
        gap: Tk.Theme.space.xs

        Repeater {
            model: messages

            delegate: Tk.Island {
                id: pill
                required property string text
                required property string variant
                paddingH: Tk.Theme.space.md
                paddingV: Tk.Theme.space.xs

                Tk.Icon {
                    name: pill.variant === "danger" ? "circle-x"
                          : pill.variant === "warning" ? "triangle-alert"
                          : pill.variant === "success" ? "circle-check" : "info"
                    color: pill.variant === "danger" ? Tk.Theme.color.danger
                           : pill.variant === "warning" ? Tk.Theme.color.warning
                           : pill.variant === "success" ? Tk.Theme.color.success : Tk.Theme.color.accent
                }
                Tk.Label { text: pill.text }
            }
        }
    }

    Tk.Flex {
        id: speedBadges
        x: layer.videoRect.x + layer.videoRect.width - width - layer.inset
        y: layer.videoRect.y + layer.inset
        direction: Tk.Flex.Row
        gap: Tk.Theme.space.xs

        Tk.Island {
            visible: emulator.loaded && !emulator.running
            Tk.Icon { name: "pause" }
            Tk.Label { text: qsTr("Paused") }
        }
        Tk.Island {
            visible: emulator.running && emulator.fastForward
            Tk.Icon { name: "fast-forward"; color: Tk.Theme.color.accent }
            Tk.Label { text: qsTr("%1 fps").arg(Math.round(emulator.fps)) }
        }
        Tk.Island {
            visible: emulator.running && emulator.rewinding
            Tk.Icon { name: "rewind"; color: Tk.Theme.color.accent }
            Tk.Label { text: qsTr("Rewind") }
        }
    }
}
