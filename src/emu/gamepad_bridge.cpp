// SPDX-License-Identifier: GPL-3.0-or-later

#include "gamepad_bridge.h"

#include "SDLInputManager.hpp"

#include <algorithm>

namespace QindaSnes9x::Emu {

GamepadBridge::GamepadBridge()
    : manager_(std::make_unique<SDLInputManager>())
{
    // Devices present at start-up arrive as SDL_JOYDEVICEADDED events on the
    // first poll; SDLInputManager opens them there.
}

GamepadBridge::~GamepadBridge() = default;

std::vector<GamepadBridge::Input> GamepadBridge::poll(bool &devicesChanged)
{
    std::vector<Input> inputs;
    auto &devices = manager_->devices;

    while (auto event = manager_->ProcessEvent()) {
        switch (event->type) {
        case SDL_JOYDEVICEADDED:
        case SDL_JOYDEVICEREMOVED:
            devicesChanged = true;
            break;
        case SDL_JOYBUTTONDOWN:
        case SDL_JOYBUTTONUP: {
            const auto device = devices.find(event->jbutton.which);
            if (device == devices.end()) {
                break;
            }
            inputs.push_back({EmuBinding::joystick_button(device->second.index, event->jbutton.button),
                              event->jbutton.state == SDL_PRESSED});
            break;
        }
        case SDL_JOYAXISMOTION: {
            if (!devices.contains(event->jaxis.which)) {
                break;
            }
            if (const auto axis = manager_->DiscretizeJoyAxisEvent(*event)) {
                inputs.push_back({EmuBinding::joystick_axis(axis->joystick_num, axis->axis, axis->direction),
                                  axis->pressed != 0});
            }
            break;
        }
        case SDL_JOYHATMOTION: {
            if (!devices.contains(event->jhat.which)) {
                break;
            }
            if (const auto hat = manager_->DiscretizeHatEvent(*event)) {
                inputs.push_back({EmuBinding::joystick_hat(hat->joystick_num, hat->hat, hat->direction),
                                  hat->pressed});
            }
            break;
        }
        default:
            break;
        }
    }
    return inputs;
}

QStringList GamepadBridge::deviceNames() const
{
    std::vector<std::pair<int, QString>> rows;
    for (const auto &[instance, device] : manager_->devices) {
        const char *name = device.is_controller ? SDL_GameControllerName(device.controller)
                                                : SDL_JoystickName(device.joystick);
        rows.emplace_back(device.index, QStringLiteral("Pad %1 — %2")
                                            .arg(device.index + 1)
                                            .arg(QString::fromUtf8(name != nullptr ? name : "Unknown pad")));
    }
    std::sort(rows.begin(), rows.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
    QStringList names;
    for (const auto &row : rows) {
        names.append(row.second);
    }
    return names;
}

int GamepadBridge::deviceCount() const
{
    return int(manager_->devices.size());
}

std::vector<GamepadBridge::AutoBinding> GamepadBridge::standardBindings(int padIndex) const
{
    std::vector<AutoBinding> bindings;
    const SDLInputDevice *pad = nullptr;
    for (const auto &[instance, device] : manager_->devices) {
        if (device.index == padIndex && device.is_controller) {
            pad = &device;
        }
    }
    if (pad == nullptr) {
        return bindings;
    }

    // SNES button index -> SDL standard button (positional layout).
    const std::pair<int, SDL_GameControllerButton> buttons[] = {
        {0, SDL_CONTROLLER_BUTTON_DPAD_UP},     {1, SDL_CONTROLLER_BUTTON_DPAD_DOWN},
        {2, SDL_CONTROLLER_BUTTON_DPAD_LEFT},   {3, SDL_CONTROLLER_BUTTON_DPAD_RIGHT},
        {4, SDL_CONTROLLER_BUTTON_B},           {5, SDL_CONTROLLER_BUTTON_A},
        {6, SDL_CONTROLLER_BUTTON_Y},           {7, SDL_CONTROLLER_BUTTON_X},
        {8, SDL_CONTROLLER_BUTTON_LEFTSHOULDER}, {9, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER},
        {10, SDL_CONTROLLER_BUTTON_START},      {11, SDL_CONTROLLER_BUTTON_BACK},
    };
    for (const auto &[snesButton, sdlButton] : buttons) {
        const SDL_GameControllerButtonBind bind = SDL_GameControllerGetBindForButton(pad->controller, sdlButton);
        if (bind.bindType == SDL_CONTROLLER_BINDTYPE_BUTTON) {
            bindings.push_back({snesButton, 1, EmuBinding::joystick_button(padIndex, bind.value.button)});
        } else if (bind.bindType == SDL_CONTROLLER_BINDTYPE_HAT) {
            bindings.push_back({snesButton, 1,
                                EmuBinding::joystick_hat(padIndex, bind.value.hat.hat, bind.value.hat.hat_mask)});
        }
    }

    // Left stick as a second d-pad. Upstream's axis events carry -1/+1 as
    // the direction, which EmuBinding stores in its threshold field.
    const auto stick = [&](SDL_GameControllerAxis axis, int negativeButton, int positiveButton) {
        const SDL_GameControllerButtonBind bind = SDL_GameControllerGetBindForAxis(pad->controller, axis);
        if (bind.bindType == SDL_CONTROLLER_BINDTYPE_AXIS) {
            bindings.push_back({negativeButton, 2, EmuBinding::joystick_axis(padIndex, bind.value.axis, -1)});
            bindings.push_back({positiveButton, 2, EmuBinding::joystick_axis(padIndex, bind.value.axis, 1)});
        }
    };
    stick(SDL_CONTROLLER_AXIS_LEFTX, 2, 3);
    stick(SDL_CONTROLLER_AXIS_LEFTY, 0, 1);
    return bindings;
}

} // namespace QindaSnes9x::Emu
