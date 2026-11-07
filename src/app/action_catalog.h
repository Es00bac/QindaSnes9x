// SPDX-License-Identifier: GPL-3.0-or-later
//
// The emulator's complete menu catalog. One list is the single source of
// truth for the exported global menu, the in-window fallback menu and the
// shortcut hints shown in both — the panel, Tk.MenuBar and Shortcut items all
// dispatch through ApplicationCoordinator by these ids.
//
// AGENT-CONTRACT: ActionRegistry rejects any entry without a shortcut, so
// every action carries an accelerator. Dispatch lives in
// EmuSession::dispatchMenuAction and the Shortcut items in qml/Main.qml;
// keep the ids and key sequences of all three in sync.
//
// AGENT-GUARD: app shortcuts use Ctrl or function keys only. Plain keys belong
// to the user-rebindable SNES pad (defaults: arrows, Z X A S D C, Return,
// Space, Tab, Backspace); a plain-key Shortcut would swallow them.

#pragma once

#include <qindaqt/app_shell/app_shell_types.h>

#include <QList>

namespace QindaSnes9x::App {

[[nodiscard]] QList<QindaQt::AppShell::ActionSpec> buildEmulatorActions();

} // namespace QindaSnes9x::App
