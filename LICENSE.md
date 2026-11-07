# Licensing

## The QindaSnes9x frontend

Every file in this repository is free software: you can redistribute it
and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation, either version 3 of the License,
or (at your option) any later version. The full text is at
<https://www.gnu.org/licenses/gpl-3.0.html>.

### Additional permission (GPL-3.0 section 7)

As an additional permission under section 7 of the GNU GPL version 3, the
copyright holders of QindaSnes9x give you permission to combine or link this
program with the Snes9x emulator core and its frontend support code
(distributed under the Snes9x License), and to convey the resulting work. The
terms of the GNU GPL apply to the QindaSnes9x parts of that work; the Snes9x
parts remain under the Snes9x License.

## Snes9x

The emulator core is not part of this repository. It is built from the
upstream Snes9x release (<https://github.com/snes9xgit/snes9x>), which is
under the Snes9x License: free for personal, non-commercial use and
redistribution with its license notice; commercial use needs the copyright
holders' permission. A few compiled parts carry their own licenses: the
bundled MiniZip `unzip/` sources (zlib-style) and Shay Green's SPC DSP code
under `apu/bapu/dsp/` (LGPL). Upstream's `LICENSE` also lists JMA, snes_ntsc
and xBRZ as differently licensed; this frontend does not build them.

A QindaSnes9x binary therefore may be used and shared for non-commercial
purposes only. The Gentoo recipe marks it `RESTRICT="bindist"`, as
`::gentoo` does for its own Snes9x package.
