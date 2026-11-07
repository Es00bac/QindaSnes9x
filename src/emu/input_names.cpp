// SPDX-License-Identifier: GPL-3.0-or-later

#include "input_names.h"

#include "EmuBinding.hpp"
#include "EmuConfig.hpp"

#include <QKeySequence>

#include <SDL_joystick.h>

namespace QindaSnes9x::Emu {

QStringList snesButtonNames()
{
    return {
        QStringLiteral("Up"),      QStringLiteral("Down"),    QStringLiteral("Left"),
        QStringLiteral("Right"),   QStringLiteral("A"),       QStringLiteral("B"),
        QStringLiteral("X"),       QStringLiteral("Y"),       QStringLiteral("L"),
        QStringLiteral("R"),       QStringLiteral("Start"),   QStringLiteral("Select"),
        QStringLiteral("Turbo A"), QStringLiteral("Turbo B"), QStringLiteral("Turbo X"),
        QStringLiteral("Turbo Y"), QStringLiteral("Turbo L"), QStringLiteral("Turbo R"),
    };
}

const std::vector<HotkeySpec> &supportedHotkeys()
{
    static const std::vector<HotkeySpec> hotkeys = {
        {EmuConfig::eFastForward, "Fast forward (hold)", true},
        {EmuConfig::eToggleFastForward, "Fast forward (toggle)", false},
        {EmuConfig::eRewind, "Rewind (hold)", true},
        {EmuConfig::ePauseContinue, "Pause / continue", false},
        {EmuConfig::eSaveState, "Save state", false},
        {EmuConfig::eLoadState, "Load state", false},
        {EmuConfig::eIncreaseSlot, "Next state slot", false},
        {EmuConfig::eDecreaseSlot, "Previous state slot", false},
    };
    return hotkeys;
}

namespace {

QString hatName(int direction)
{
    switch (direction) {
    case SDL_HAT_UP: return QStringLiteral("D-pad Up");
    case SDL_HAT_DOWN: return QStringLiteral("D-pad Down");
    case SDL_HAT_LEFT: return QStringLiteral("D-pad Left");
    case SDL_HAT_RIGHT: return QStringLiteral("D-pad Right");
    default: return QStringLiteral("D-pad");
    }
}

} // namespace

QString bindingLabel(const EmuBinding &binding)
{
    if (binding.type == EmuBinding::Keyboard) {
        int combined = binding.keycode;
        if (binding.shift) combined |= Qt::ShiftModifier;
        if (binding.ctrl) combined |= Qt::ControlModifier;
        if (binding.alt) combined |= Qt::AltModifier;
        if (binding.super) combined |= Qt::MetaModifier;
        const QString text = QKeySequence(combined).toString(QKeySequence::NativeText);
        return text.isEmpty() ? QStringLiteral("Key %1").arg(binding.keycode) : text;
    }
    if (binding.type == EmuBinding::Joystick) {
        const QString pad = QStringLiteral("Pad %1").arg(binding.guid + 1);
        switch (binding.input_type) {
        case EmuBinding::Button:
            return QStringLiteral("%1 · Button %2").arg(pad).arg(binding.button);
        case EmuBinding::Hat:
            return QStringLiteral("%1 · %2").arg(pad, hatName(binding.direction));
        case EmuBinding::Axis:
            return QStringLiteral("%1 · Axis %2 %3")
                .arg(pad)
                .arg(binding.axis)
                .arg(binding.threshold < 0 ? QStringLiteral("−") : QStringLiteral("+"));
        }
    }
    return {};
}

QString bindingLabel(const std::string &configString)
{
    if (configString.empty()) {
        return {};
    }
    return bindingLabel(EmuBinding::from_config_string(configString));
}

EmuBinding keyboardBinding(int qtKey)
{
    return EmuBinding::keyboard(qtKey, false, false, false, false);
}

bool sameInput(const EmuBinding &stored, const EmuBinding &live)
{
    if (stored.type == EmuBinding::None || stored.type != live.type) {
        return false;
    }
    if (stored.type == EmuBinding::Keyboard) {
        return stored.keycode == live.keycode;
    }
    return stored.hash() == live.hash();
}

} // namespace QindaSnes9x::Emu
