// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QindaTK as Tk

// What the window shows with no game running: open/drop prompt, the recent
// ROM list and the input situation.
Tk.Flex {
    id: panel

    signal openRequested()

    direction: Tk.Flex.Column
    align: Tk.Flex.Center
    gap: Tk.Theme.space.lg
    width: Math.min(460, parent ? parent.width - Tk.Theme.space.xl * 2 : 460)

    Tk.EmptyState {
        Tk.Flex.alignSelf: Tk.Flex.Center
        iconName: "gamepad-2"
        title: qsTr("No game running")
        text: qsTr("Open a SNES ROM or drop one onto this window.")

        Tk.Button {
            text: qsTr("Open ROM…")
            iconName: "folder-open"
            variant: "accent"
            onClicked: panel.openRequested()
        }
    }

    Tk.Flex {
        visible: settings.recentRoms.length > 0
        Tk.Flex.alignSelf: Tk.Flex.Stretch
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.xs

        Tk.SectionHeader {
            title: qsTr("Recent")

            Tk.Button {
                text: qsTr("Clear")
                small: true
                variant: "ghost"
                onClicked: settings.clearRecentRoms()
            }
        }

        Repeater {
            model: settings.recentRoms.slice(0, 8)

            delegate: Tk.ListRow {
                required property string modelData
                width: parent ? parent.width : implicitWidth
                iconName: "file"
                text: modelData.substring(modelData.lastIndexOf("/") + 1)
                secondaryText: modelData.substring(0, modelData.lastIndexOf("/"))
                tooltip: modelData
                onClicked: emulator.openRom(modelData)
            }
        }
    }

    Tk.Label {
        Tk.Flex.alignSelf: Tk.Flex.Center
        muted: true
        text: emulator.gamepads.length > 0
              ? qsTr("%1 ready").arg(emulator.gamepads.join(", "))
              : qsTr("Keyboard: arrows, Z X A S D C, Enter = Start, Space = Select")
    }
}
