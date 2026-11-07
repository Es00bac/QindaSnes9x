// SPDX-License-Identifier: GPL-3.0-or-later
//
// Hand-off of finished SNES frames from the emulation thread to the Qt Quick
// render thread. The emulator writes into a private back image, then swaps it
// with the shared "latest" image under a short lock; readers take an
// implicitly shared copy of the latest image and a serial that changes with
// every published frame.
//
// AGENT-GUARD: QImage is reentrant, not thread-safe. Every access to
// latest_ happens under mutex_, and the emulator only writes to back_, a
// QImage instance no other thread can see. If the render thread still holds a
// copy of the buffer back_ came from, QImage::bits() detaches before writing.

#pragma once

#include <QImage>

#include <cstdint>
#include <mutex>

namespace QindaSnes9x::Emu {

class FrameMailbox final
{
public:
    // Emulation thread. pixels is RGB565, strideBytes per row.
    void publish(const std::uint16_t *pixels, int width, int height, int strideBytes);

    // Any thread. Returns false (and leaves out untouched) when no frame
    // newer than lastSerial exists.
    bool takeIfNewer(quint64 lastSerial, QImage &out, quint64 &serial) const;

    // Any thread. The latest frame, or a null image.
    [[nodiscard]] QImage latest() const;

    // Drop the shown frame (ROM closed).
    void clear();

private:
    mutable std::mutex mutex_;
    QImage latest_;
    QImage back_;
    quint64 serial_ = 0;
};

} // namespace QindaSnes9x::Emu
