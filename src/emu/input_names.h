// SPDX-License-Identifier: GPL-3.0-or-later
//
// Names shown to people for SNES buttons, hotkeys and input bindings.
// Bindings are stored in upstream snes9x-qt's config-string format
// ("Keyboard z", "Joystick 0 Button 1", ...) by EmuConfig; this file only
// turns them into readable labels.
//
// AGENT-CONTRACT: snesButtonNames() follows the binding order of upstream
// Snes9xController::updateBindings (Up … Select, then Turbo A … Turbo R);
// EmuConfig stores them at controller[port].buttons[button * 4 + slot].

#pragma once

#include <QString>
#include <QStringList>

#include <string>
#include <vector>

struct EmuBinding;

namespace QindaSnes9x::Emu {

struct HotkeySpec
{
    int shortcut;       // EmuConfig::Shortcut value
    const char *label;  // UTF-8
    bool hold;          // active while held, not on press
};

[[nodiscard]] QStringList snesButtonNames();
[[nodiscard]] const std::vector<HotkeySpec> &supportedHotkeys();

// Readable label for one binding; empty for an unset binding.
[[nodiscard]] QString bindingLabel(const EmuBinding &binding);
[[nodiscard]] QString bindingLabel(const std::string &configString);

// The keyboard binding the emulator matches for a Qt key, ignoring
// modifiers (see EmuSession::handleKey for why).
[[nodiscard]] EmuBinding keyboardBinding(int qtKey);

// Whether a stored binding names the same physical input as a live one.
// Keyboard bindings compare by key only; pad bindings by identity.
[[nodiscard]] bool sameInput(const EmuBinding &stored, const EmuBinding &live);

} // namespace QindaSnes9x::Emu
