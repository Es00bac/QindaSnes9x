// SPDX-License-Identifier: GPL-3.0-or-later

#include "frame_mailbox.h"

#include <cstring>

namespace QindaSnes9x::Emu {

void FrameMailbox::publish(const std::uint16_t *pixels, int width, int height, int strideBytes)
{
    if (pixels == nullptr || width <= 0 || height <= 0) {
        return;
    }
    if (back_.width() != width || back_.height() != height || back_.format() != QImage::Format_RGB16) {
        back_ = QImage(width, height, QImage::Format_RGB16);
    }

    const auto *source = reinterpret_cast<const uchar *>(pixels);
    const qsizetype rowBytes = qsizetype(width) * 2;
    uchar *target = back_.bits(); // detaches if a reader still shares it
    const qsizetype targetStride = back_.bytesPerLine();
    for (int row = 0; row < height; ++row) {
        std::memcpy(target + row * targetStride, source + qsizetype(row) * strideBytes, rowBytes);
    }

    std::lock_guard lock(mutex_);
    std::swap(latest_, back_);
    ++serial_;
}

bool FrameMailbox::takeIfNewer(quint64 lastSerial, QImage &out, quint64 &serial) const
{
    std::lock_guard lock(mutex_);
    if (serial_ == lastSerial) {
        return false;
    }
    out = latest_;
    serial = serial_;
    return true;
}

QImage FrameMailbox::latest() const
{
    std::lock_guard lock(mutex_);
    return latest_;
}

void FrameMailbox::clear()
{
    std::lock_guard lock(mutex_);
    latest_ = QImage();
    ++serial_;
}

} // namespace QindaSnes9x::Emu
