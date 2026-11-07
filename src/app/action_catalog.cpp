// SPDX-License-Identifier: GPL-3.0-or-later

#include "action_catalog.h"

namespace QindaSnes9x::App {

namespace {

using QindaQt::AppShell::ActionSpec;

ActionSpec action(const char *id, const char *menuId, const char *menuLabel,
                  int menuOrder, const char *label, const char *shortcut, int order,
                  bool checkable = false, bool destructive = false)
{
    ActionSpec spec;
    // AGENT-GUARD: labels contain non-ASCII ("Open ROM…"); fromLatin1 would
    // double-encode the UTF-8 source bytes on the exported dbusmenu.
    spec.id = QString::fromUtf8(id);
    spec.menuId = QString::fromUtf8(menuId);
    spec.menuLabel = QString::fromUtf8(menuLabel);
    spec.menuOrder = menuOrder;
    spec.label = QString::fromUtf8(label);
    spec.shortcut = QKeySequence(QString::fromUtf8(shortcut));
    spec.order = order;
    spec.checkable = checkable;
    spec.destructive = destructive;
    return spec;
}

} // namespace

QList<ActionSpec> buildEmulatorActions()
{
    return {
        // File
        action("file.open", "file", "File", 0, "Open ROM…", "Ctrl+O", 0),
        action("file.close", "file", "File", 0, "Close ROM", "Ctrl+W", 1),
        action("file.quit", "file", "File", 0, "Quit", "Ctrl+Q", 2),

        // Emulation
        action("emu.pause", "emulation", "Emulation", 10, "Pause", "Ctrl+P", 0, true),
        action("emu.frame-advance", "emulation", "Emulation", 10, "Advance One Frame", "Ctrl+.", 1),
        action("emu.fast-forward", "emulation", "Emulation", 10, "Fast Forward", "Ctrl+F", 2, true),
        action("emu.reset", "emulation", "Emulation", 10, "Reset", "Ctrl+R", 3),
        action("emu.power-cycle", "emulation", "Emulation", 10, "Power Cycle", "Ctrl+Shift+R", 4, false, true),

        // Save states
        action("state.save", "state", "State", 20, "Save State", "F2", 0),
        action("state.load", "state", "State", 20, "Load State", "F4", 1),
        action("state.slot-prev", "state", "State", 20, "Previous Slot", "F5", 2),
        action("state.slot-next", "state", "State", 20, "Next Slot", "F6", 3),
        action("state.undo-load", "state", "State", 20, "Undo Load State", "Ctrl+Z", 4),
        action("state.save-file", "state", "State", 20, "Save State to File…", "Ctrl+Shift+S", 5),
        action("state.load-file", "state", "State", 20, "Load State from File…", "Ctrl+Shift+O", 6),

        // Video
        action("video.fullscreen", "video", "Video", 30, "Fullscreen", "F11", 0, true),
        action("video.smooth", "video", "Video", 30, "Smooth Scaling", "Ctrl+Shift+B", 1, true),
        action("video.integer", "video", "Video", 30, "Integer Scaling", "Ctrl+Shift+I", 2, true),
        action("video.pixel-aspect", "video", "Video", 30, "Square Pixels (8:7)", "Ctrl+Shift+A", 3, true),
        action("video.screenshot", "video", "Video", 30, "Save Screenshot", "F12", 4),

        // Audio
        action("audio.mute", "audio", "Audio", 40, "Mute", "Ctrl+M", 0, true),

        // Tools
        action("tools.controls", "tools", "Tools", 50, "Controls…", "Ctrl+K", 0),
        action("tools.cheats", "tools", "Tools", 50, "Cheats…", "Ctrl+Shift+C", 1),
        action("tools.settings", "tools", "Tools", 50, "Settings…", "Ctrl+,", 2),

        // Help
        action("help.about", "help", "Help", 60, "About QindaSnes9x", "F1", 0),
    };
}

} // namespace QindaSnes9x::App
