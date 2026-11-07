# QindaSnes9x

A QindaTK frontend for the [Snes9x](https://github.com/snes9xgit/snes9x)
Super NES emulator, built for the QindaQt desktop. Snes9x does the emulation;
everything you see and touch — window, menus, settings, controls editor,
cheats, on-screen messages — is native QindaTK QML.

This repository holds only the frontend. It is a frontend directory for the
upstream Snes9x source tree, the same way upstream's own `gtk/` and `qt/`
frontends are: the Portage recipe unpacks the pristine Snes9x 1.63 release and
places this tree at `snes9x-1.63/qindatk`. No upstream file is copied or
modified here; the core and upstream's frontend glue (`Snes9xController`,
`EmuConfig`, `EmuBinding`, `SDLInputManager`, the SDL sound driver, the bundled
unzip) are compiled straight from the upstream tree.

## Features

- **Snes9x 1.63 core** on its own emulation thread, paced at the console's
  rate (60.0988 Hz NTSC / 50 Hz PAL), by the sound card, or unlimited.
- **QindaTK chrome.** Global menu exported to the QindaQt panel through
  AppShell (fail-closed: the in-window menu bar shows whenever the export is
  not live), status bar with ROM, region, state slot, frame rate and pads,
  QindaTK overlay messages, drag-and-drop ROM opening, recent ROMs.
- **Picture.** Scene-graph texture on any Qt Quick backend; smooth or sharp
  scaling, 4:3 / 8:7 / 16:9 shapes, integer scaling, overscan, hi-res
  blending.
- **Input.** Keyboard and SDL gamepads with hot-plug. A standard-layout pad
  (Xbox, DualSense, …) is mapped to the SNES layout automatically the first
  time one connects. Five pads, multitap, SNES Mouse and Super Scope. Every
  button and hotkey takes up to four bindings, recorded from key or pad.
- **Save states** in ten slots, undo-load, save/load to file; **rewind**
  (hold Backspace, 32 MB buffer by default) and **fast-forward** (hold Tab or
  toggle with Ctrl+F); pause and frame advance.
- **Cheats**: Game Genie, Pro Action Replay and raw codes, plus import from
  upstream's bundled cheat database.
- **Shared saves.** Configuration lives in `~/.config/snes9x/qqsnes9x.conf`
  beside upstream snes9x's; SRAM, states and cheats use upstream's names and
  folder rules (next to the ROM by default).

## Usage

```
qqsnes9x [--fullscreen] [--no-gamepads] [rom]
```

`--screenshot PATH` (with optional `--action ID`, repeatable) renders the
window, saves it and exits; packaging and documentation use it under
`QT_QPA_PLATFORM=offscreen`. Screenshot runs never open gamepads, so they
cannot take the pad from the desktop.

## Keys

| Pad 1 (default) | Key |
| --- | --- |
| D-pad | Arrow keys |
| A / B / X / Y | D / C / S / X |
| L / R | Z / A |
| Start / Select | Return / Space |

| Hotkey | Key |
| --- | --- |
| Fast forward (hold) | Tab |
| Fast forward (toggle) | \` |
| Rewind (hold) | Backspace |
| Pause / continue | P |

| Menu action | Key |
| --- | --- |
| Open ROM / Close ROM / Quit | Ctrl+O / Ctrl+W / Ctrl+Q |
| Pause / Advance one frame / Fast forward | Ctrl+P / Ctrl+. / Ctrl+F |
| Reset / Power cycle | Ctrl+R / Ctrl+Shift+R |
| Save / Load state | F2 / F4 |
| Previous / Next slot | F5 / F6 |
| Undo load state | Ctrl+Z |
| Save / Load state file | Ctrl+Shift+S / Ctrl+Shift+O |
| Fullscreen | F11 (Esc leaves) |
| Smooth scaling / Integer scaling / Square pixels | Ctrl+Shift+B / I / A |
| Screenshot (to `~/Pictures/QindaSnes9x`) | F12 |
| Mute | Ctrl+M |
| Controls / Cheats / Settings | Ctrl+K / Ctrl+Shift+C / Ctrl+, |
| About | F1 |

Menu shortcuts use Ctrl or function keys only, so every plain key stays free
for the pad.

## Build

Development build against a downloaded, checksum-verified Snes9x tree:

```
tools/fetch-snes9x                   # prints -DSNES9X_SOURCE_DIR=…
cmake -B build -G Ninja -DSNES9X_SOURCE_DIR=$PWD/snes9x-1.63
cmake --build build
ctest --test-dir build               # headless smoke test of the whole stack
./build/qqsnes9x
```

Needs Qt 6.11 (Quick, QuickControls2, DBus), QindaTK, the QindaQt desktop's
AppShell libraries (`gui-wm/qindaqt-desktop`), SDL2 (joystick, sound) and
zlib.

The release channel is the `qindaqt` overlay:
`emerge games-emulation/qindasnes9x`. The recipe fetches the upstream release
and this frontend's snapshot archive, and builds `qindatk/` inside the
upstream tree.

## Layout

```
src/main.cpp                 composition: settings, worker, session, menus
src/app/action_catalog.cpp   the one menu/action catalog (stable ids)
src/emu/emu_worker.*         emulation thread: core calls, pacing, audio, pads
src/emu/emu_session.*        QML facade (`emulator`): ROM, pause, states, cheats
src/emu/emu_settings.*       upstream EmuConfig as a QML model (`settings`)
src/emu/snes_screen.*        picture item; keyboard and pointer surface
src/emu/frame_mailbox.*      frame hand-off, emulation thread → GUI
src/emu/gamepad_bridge.*     SDL events → upstream EmuBinding values
qml/Main.qml                 window, status bar, dialogs, shortcuts
qml/Settings*.qml            Settings dialog and pages
qml/ControlsPage.qml         ports, pad and hotkey bindings
qml/CheatsDialog.qml         cheats
tests/session_smoke.cpp      headless end-to-end test with a generated cartridge
```

## License

The frontend is GPL-3.0-or-later with an additional permission to combine it
with the Snes9x core; Snes9x itself is under the Snes9x License, which allows
use and redistribution for **non-commercial purposes only**. See
[LICENSE.md](LICENSE.md).
