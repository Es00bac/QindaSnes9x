// SPDX-License-Identifier: GPL-3.0-or-later
//
// SDL joystick input for the emulation thread. Wraps upstream's
// SDLInputManager (device table, axis/hat discretisation) and turns SDL
// events into the same EmuBinding values upstream snes9x-qt stores, so
// bindings saved by either frontend mean the same physical input.
//
// AGENT-GUARD: construct, poll and destroy on the emulation thread only. SDL
// event pumping is not thread-safe, and this process never initialises SDL
// video, so the emulation thread is the sole SDL event owner.

#pragma once

#include "EmuBinding.hpp"

#include <QStringList>

#include <memory>
#include <vector>

struct SDLInputManager;

namespace QindaSnes9x::Emu {

class GamepadBridge final
{
public:
    GamepadBridge();
    ~GamepadBridge();

    struct Input
    {
        EmuBinding binding;
        bool pressed;
    };

    // Drain pending SDL joystick events. devicesChanged is set when a pad
    // was connected or removed.
    [[nodiscard]] std::vector<Input> poll(bool &devicesChanged);

    [[nodiscard]] QStringList deviceNames() const;
    [[nodiscard]] int deviceCount() const;

    // Bindings for a standard-layout pad (SDL game controller database):
    // SNES A/B/X/Y take the east/south/north/west face buttons, L/R the
    // shoulders, Start/Select Start/Back, the d-pad and left stick steer.
    struct AutoBinding
    {
        int button; // index in snesButtonNames()
        int slot;   // 0..3
        EmuBinding binding;
    };
    [[nodiscard]] std::vector<AutoBinding> standardBindings(int padIndex) const;

private:
    std::unique_ptr<SDLInputManager> manager_;
};

} // namespace QindaSnes9x::Emu
