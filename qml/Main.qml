// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Dialogs as Dialogs
import QindaTK as Tk
import QindaSnes9x

// The QindaSnes9x window: QindaTK chrome around the SnesScreen picture.
//
// Menu authority: the ApplicationCoordinator's action catalog
// (src/app/action_catalog.cpp), exported as the desktop's global menu. The
// in-window EmuMenuBar is the fail-closed twin, shown while the export is not
// live (`inWindowMenuVisible`, driven from main.cpp). Every activation path —
// panel, menu, Shortcut, button — calls coordinator.activateAction with the
// same ids, which EmuSession::dispatchMenuAction executes.
Tk.AppWindow {
    id: root

    property bool inWindowMenuVisible: true

    width: settings.value("main_window_width") >= minimumWidth ? settings.value("main_window_width") : 816
    height: settings.value("main_window_height") >= minimumHeight ? settings.value("main_window_height") : 744
    minimumWidth: 420
    minimumHeight: 340
    title: emulator.loaded ? qsTr("%1 — QindaSnes9x").arg(emulator.romTitle) : qsTr("QindaSnes9x")

    menuBar: EmuMenuBar {
        visible: root.inWindowMenuVisible && !emulator.fullscreen
        menusModel: coordinator.menus
        onActivated: function(actionId) { coordinator.activateAction(actionId); }
    }

    statusBar: Tk.StatusBar {
        visible: !emulator.fullscreen

        Tk.StatusField {
            iconName: "gamepad-2"
            text: emulator.loaded ? emulator.romTitle : qsTr("No ROM loaded")
            tooltip: emulator.romDetails.length > 0 ? emulator.romPath + "\n" + emulator.romDetails
                                                    : emulator.romPath
        }
        Tk.Spacer {}
        Tk.StatusField {
            visible: emulator.loaded
            text: emulator.region
            tooltip: qsTr("Video standard")
        }
        Tk.StatusField {
            visible: emulator.loaded
            iconName: "save"
            text: qsTr("Slot %1").arg(emulator.stateSlot)
            tooltip: qsTr("Save-state slot — click for the next one (F5 / F6)")
            onClicked: coordinator.activateAction("state.slot-next")
        }
        Tk.StatusField {
            visible: emulator.loaded
            iconName: emulator.running ? "gauge" : "pause"
            text: emulator.running ? qsTr("%1 fps").arg(emulator.fps.toFixed(1)) : qsTr("Paused")
            tooltip: qsTr("Emulated frames per second")
        }
        Tk.StatusField {
            visible: !emulator.audioAvailable
            iconName: "volume-x"
            text: qsTr("No sound")
            tooltip: emulator.audioError
            onClicked: settingsDialog.openPage("sound")
        }
        Tk.StatusField {
            iconName: emulator.gamepads.length > 0 ? "gamepad" : "keyboard"
            text: emulator.gamepads.length > 0 ? qsTr("%1 pad(s)").arg(emulator.gamepads.length)
                                               : qsTr("Keyboard")
            tooltip: emulator.gamepads.length > 0 ? emulator.gamepads.join("\n")
                                                  : qsTr("No gamepad connected")
            onClicked: coordinator.activateAction("tools.controls")
        }
    }

    Item {
        id: stage

        // Letterbox backdrop: the toolkit's work-surface colour.
        Rectangle {
            anchors.fill: parent
            color: Tk.Theme.color.canvas
        }

        // Under the picture: double-click toggles fullscreen, and the cursor
        // hides after a moment of stillness in fullscreen. SnesScreen passes
        // mouse presses through unless a SNES Mouse or Super Scope is plugged.
        MouseArea {
            id: stageMouse
            anchors.fill: parent
            hoverEnabled: true
            acceptedButtons: Qt.LeftButton
            cursorShape: emulator.fullscreen && cursorTimer.idle ? Qt.BlankCursor : Qt.ArrowCursor
            onPositionChanged: cursorTimer.wake()
            onPressed: screen.forceActiveFocus()
            onDoubleClicked: {
                if (emulator.loaded) {
                    coordinator.activateAction("video.fullscreen");
                }
            }
        }

        Timer {
            id: cursorTimer
            property bool idle: false
            interval: 2000
            onTriggered: idle = true
            function wake() {
                idle = false;
                restart();
            }
        }

        SnesScreen {
            id: screen
            anchors.fill: parent
            session: emulator
            focus: true
            visible: emulator.loaded
            smoothScaling: settings.revision >= 0 && settings.value("bilinear_filter") === true
            keepAspect: settings.revision >= 0 && settings.value("maintain_aspect_ratio") === true
            integerScale: settings.revision >= 0 && settings.value("use_integer_scaling") === true
            aspectRatio: settings.revision >= 0
                         ? settings.value("aspect_ratio_numerator") / Math.max(1, settings.value("aspect_ratio_denominator"))
                         : 4 / 3
        }

        StartPanel {
            anchors.centerIn: parent
            visible: !emulator.loaded
            onOpenRequested: coordinator.activateAction("file.open")
        }

        OsdLayer {
            id: osd
            anchors.fill: parent
            videoRect: emulator.loaded && screen.videoRect.width > 0 ? screen.videoRect
                                                                     : Qt.rect(0, 0, width, height)
        }

        DropArea {
            anchors.fill: parent
            keys: ["text/uri-list"]
            onDropped: function(drop) {
                if (drop.hasUrls && drop.urls.length > 0) {
                    emulator.openRom(drop.urls[0]);
                    drop.acceptProposedAction();
                    screen.forceActiveFocus();
                }
            }
        }
    }

    // ---- Window state follows the session --------------------------------
    Connections {
        target: emulator
        function onFullscreenChanged() {
            root.visibility = emulator.fullscreen ? Window.FullScreen : Window.Windowed;
            cursorTimer.wake();
        }
        function onOsdMessage(text, variant) { osd.post(text, variant); }
        function onOpenRomRequested() { openDialog.open(); }
        function onSaveStateFileRequested() { saveStateDialog.open(); }
        function onLoadStateFileRequested() { loadStateDialog.open(); }
        function onSettingsRequested(page) { settingsDialog.openPage(page.length > 0 ? page : "general"); }
        function onCheatsRequested() { cheatsDialog.open(); }
        function onAboutRequested() { aboutDialog.open(); }
        function onLoadedChanged() { screen.forceActiveFocus(); }
    }

    // ---- Dialogs ---------------------------------------------------------------
    Dialogs.FileDialog {
        id: openDialog
        title: qsTr("Open SNES ROM")
        fileMode: Dialogs.FileDialog.OpenFile
        nameFilters: emulator.romNameFilters
        currentFolder: settings.lastRomFolder.length > 0 ? "file://" + settings.lastRomFolder : ""
        onAccepted: emulator.openRom(selectedFile)
        onVisibleChanged: emulator.setUiBlocking(visible)
    }

    Dialogs.FileDialog {
        id: saveStateDialog
        title: qsTr("Save state to file")
        fileMode: Dialogs.FileDialog.SaveFile
        defaultSuffix: "frz"
        nameFilters: [qsTr("Snes9x save states (*.frz *.00? *.oops)"), qsTr("All files (*)")]
        onAccepted: emulator.saveStateTo(selectedFile)
        onVisibleChanged: emulator.setUiBlocking(visible)
    }

    Dialogs.FileDialog {
        id: loadStateDialog
        title: qsTr("Load state from file")
        fileMode: Dialogs.FileDialog.OpenFile
        nameFilters: [qsTr("Snes9x save states (*.frz *.00? *.oops)"), qsTr("All files (*)")]
        onAccepted: emulator.loadStateFrom(selectedFile)
        onVisibleChanged: emulator.setUiBlocking(visible)
    }

    SettingsDialog {
        id: settingsDialog
        onClosed: screen.forceActiveFocus()
    }

    CheatsDialog {
        id: cheatsDialog
        onClosed: screen.forceActiveFocus()
    }

    Tk.MessageDialog {
        id: aboutDialog
        title: qsTr("About QindaSnes9x")
        variant: "info"
        iconName: "info"
        primaryText: qsTr("Close")
        secondaryText: ""
        text: qsTr("QindaSnes9x %1 — the Snes9x %2 emulator core with a QindaTK interface for the QindaQt desktop.\n\n"
                   + "Snes9x is © its authors and is free for non-commercial use under the Snes9x License; "
                   + "the QindaTK frontend is GPL-3.0-or-later.")
              .arg(emulator.appVersion).arg(emulator.coreVersion)
        onClosed: screen.forceActiveFocus()
    }

    // ---- Shortcuts: the sole key authority for menu actions ---------------------
    // Each mirrors an id and key sequence in src/app/action_catalog.cpp.
    Shortcut { sequence: "Ctrl+O"; onActivated: coordinator.activateAction("file.open") }
    Shortcut { sequence: "Ctrl+W"; onActivated: coordinator.activateAction("file.close") }
    Shortcut { sequence: "Ctrl+Q"; onActivated: coordinator.activateAction("file.quit") }
    Shortcut { sequence: "Ctrl+P"; onActivated: coordinator.activateAction("emu.pause") }
    Shortcut { sequence: "Ctrl+."; onActivated: coordinator.activateAction("emu.frame-advance") }
    Shortcut { sequence: "Ctrl+F"; onActivated: coordinator.activateAction("emu.fast-forward") }
    Shortcut { sequence: "Ctrl+R"; onActivated: coordinator.activateAction("emu.reset") }
    Shortcut { sequence: "Ctrl+Shift+R"; onActivated: coordinator.activateAction("emu.power-cycle") }
    Shortcut { sequence: "F2"; onActivated: coordinator.activateAction("state.save") }
    Shortcut { sequence: "F4"; onActivated: coordinator.activateAction("state.load") }
    Shortcut { sequence: "F5"; onActivated: coordinator.activateAction("state.slot-prev") }
    Shortcut { sequence: "F6"; onActivated: coordinator.activateAction("state.slot-next") }
    Shortcut { sequence: "Ctrl+Z"; onActivated: coordinator.activateAction("state.undo-load") }
    Shortcut { sequence: "Ctrl+Shift+S"; onActivated: coordinator.activateAction("state.save-file") }
    Shortcut { sequence: "Ctrl+Shift+O"; onActivated: coordinator.activateAction("state.load-file") }
    Shortcut { sequence: "F11"; onActivated: coordinator.activateAction("video.fullscreen") }
    Shortcut { sequence: "Ctrl+Shift+B"; onActivated: coordinator.activateAction("video.smooth") }
    Shortcut { sequence: "Ctrl+Shift+I"; onActivated: coordinator.activateAction("video.integer") }
    Shortcut { sequence: "Ctrl+Shift+A"; onActivated: coordinator.activateAction("video.pixel-aspect") }
    Shortcut { sequence: "F12"; onActivated: coordinator.activateAction("video.screenshot") }
    Shortcut { sequence: "Ctrl+M"; onActivated: coordinator.activateAction("audio.mute") }
    Shortcut { sequence: "Ctrl+K"; onActivated: coordinator.activateAction("tools.controls") }
    Shortcut { sequence: "Ctrl+Shift+C"; onActivated: coordinator.activateAction("tools.cheats") }
    Shortcut { sequence: "Ctrl+,"; onActivated: coordinator.activateAction("tools.settings") }
    Shortcut { sequence: "F1"; onActivated: coordinator.activateAction("help.about") }
    Shortcut {
        sequence: "Escape"
        enabled: emulator.fullscreen
        onActivated: coordinator.activateAction("video.fullscreen")
    }

    Component.onCompleted: screen.forceActiveFocus()
}
