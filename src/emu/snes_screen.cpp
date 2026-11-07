// SPDX-License-Identifier: GPL-3.0-or-later

#include "snes_screen.h"

#include "emu_session.h"
#include "frame_mailbox.h"

#include <QKeyEvent>
#include <QQuickWindow>
#include <QSGSimpleTextureNode>

#include <cmath>

namespace QindaSnes9x::Emu {

namespace {

constexpr int kSnesWidth = 256;
constexpr int kBaseLines = 224;

// Interlaced and hi-res frames double a dimension; layout uses SNES lines.
int logicalLines(QSize frame)
{
    return frame.height() >= 400 ? frame.height() / 2 : frame.height();
}

} // namespace

SnesScreen::SnesScreen(QQuickItem *parent)
    : QQuickItem(parent)
{
    setFlag(ItemHasContents);
    setFlag(ItemIsFocusScope, false);
    setAcceptedMouseButtons(Qt::LeftButton | Qt::RightButton | Qt::MiddleButton);
    setAcceptHoverEvents(true);
}

void SnesScreen::setSession(EmuSession *session)
{
    if (session_ == session) {
        return;
    }
    disconnect(frameConnection_);
    session_ = session;
    if (session_ != nullptr) {
        frameConnection_ = connect(session_, &EmuSession::frameReady, this, &SnesScreen::onFrameReady);
    }
    serial_ = 0;
    onFrameReady();
    emit sessionChanged();
}

void SnesScreen::setSmoothScaling(bool smooth)
{
    if (smoothScaling_ != smooth) {
        smoothScaling_ = smooth;
        emit presentationChanged();
        update();
    }
}

void SnesScreen::setKeepAspect(bool keep)
{
    if (keepAspect_ != keep) {
        keepAspect_ = keep;
        emit presentationChanged();
        updateVideoRect();
    }
}

void SnesScreen::setIntegerScale(bool integer)
{
    if (integerScale_ != integer) {
        integerScale_ = integer;
        emit presentationChanged();
        updateVideoRect();
    }
}

void SnesScreen::setAspectRatio(qreal ratio)
{
    if (ratio > 0.0 && !qFuzzyCompare(aspectRatio_, ratio)) {
        aspectRatio_ = ratio;
        emit presentationChanged();
        updateVideoRect();
    }
}

void SnesScreen::onFrameReady()
{
    if (session_ == nullptr) {
        return;
    }
    QImage image;
    quint64 serial = 0;
    if (!session_->mailbox().takeIfNewer(serial_, image, serial)) {
        return;
    }
    serial_ = serial;
    pending_ = image;
    pendingChanged_ = true;
    if (pending_.size() != frameSize_) {
        frameSize_ = pending_.size();
        emit frameSizeChanged();
        updateVideoRect();
    }
    update();
}

void SnesScreen::geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry)
{
    QQuickItem::geometryChange(newGeometry, oldGeometry);
    updateVideoRect();
}

void SnesScreen::updateVideoRect()
{
    QRectF rect;
    const qreal width = this->width();
    const qreal height = this->height();
    if (!frameSize_.isEmpty() && width > 0 && height > 0) {
        const int lines = logicalLines(frameSize_);
        if (!keepAspect_) {
            rect = QRectF(0, 0, width, height);
        } else {
            // Pixel aspect implied by the 256×224 display aspect, applied to
            // the current line count (overscan pictures are a bit taller).
            const qreal pixelAspect = aspectRatio_ * kBaseLines / kSnesWidth;
            const qreal displayAspect = kSnesWidth * pixelAspect / lines;
            qreal w = 0;
            qreal h = 0;
            if (integerScale_) {
                const int scale = int(std::floor(std::min(height / lines, width / (lines * displayAspect))));
                if (scale >= 1) {
                    h = scale * lines;
                    w = std::round(h * displayAspect);
                }
            }
            if (h <= 0) {
                if (width / height > displayAspect) {
                    h = height;
                    w = std::round(h * displayAspect);
                } else {
                    w = width;
                    h = std::round(w / displayAspect);
                }
            }
            rect = QRectF(std::round((width - w) / 2), std::round((height - h) / 2), w, h);
        }
    }
    if (rect != videoRect_) {
        videoRect_ = rect;
        emit videoRectChanged();
        update();
    }
}

QSGNode *SnesScreen::updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *)
{
    auto *node = static_cast<QSGSimpleTextureNode *>(oldNode);
    if (pending_.isNull() || videoRect_.isEmpty() || window() == nullptr) {
        delete node;
        return nullptr;
    }
    if (node == nullptr) {
        node = new QSGSimpleTextureNode;
        node->setOwnsTexture(true);
        pendingChanged_ = true;
    }
    if (pendingChanged_) {
        // setTexture() deletes the previous texture because the node owns it.
        node->setTexture(window()->createTextureFromImage(pending_, QQuickWindow::TextureIsOpaque));
        node->setSourceRect(0, 0, pending_.width(), pending_.height());
        pendingChanged_ = false;
    }
    node->setFiltering(smoothScaling_ ? QSGTexture::Linear : QSGTexture::Nearest);
    node->setRect(videoRect_);
    return node;
}

// ---- Keyboard ------------------------------------------------------------------

void SnesScreen::keyPressEvent(QKeyEvent *event)
{
    // Ctrl/Alt/Meta chords are application shortcuts, not pad presses.
    const Qt::KeyboardModifiers chord = Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier;
    const bool isModifierKey = event->key() == Qt::Key_Control || event->key() == Qt::Key_Alt
        || event->key() == Qt::Key_Meta || event->key() == Qt::Key_Shift || event->key() == Qt::Key_AltGr;
    if (session_ == nullptr || ((event->modifiers() & chord) && !isModifierKey)) {
        event->ignore();
        return;
    }
    if (session_->handleKey(event->key(), true, event->isAutoRepeat())) {
        event->accept();
    } else {
        event->ignore();
    }
}

void SnesScreen::keyReleaseEvent(QKeyEvent *event)
{
    if (session_ != nullptr && session_->handleKey(event->key(), false, event->isAutoRepeat())) {
        event->accept();
    } else {
        event->ignore();
    }
}

void SnesScreen::focusOutEvent(QFocusEvent *event)
{
    if (session_ != nullptr) {
        session_->releaseKeys();
    }
    QQuickItem::focusOutEvent(event);
}

// ---- Pointer (SNES Mouse / Super Scope) ---------------------------------------

int SnesScreen::mouseButtonIndex(Qt::MouseButton button)
{
    switch (button) {
    case Qt::LeftButton: return 1;
    case Qt::RightButton: return 2;
    case Qt::MiddleButton: return 3;
    default: return 0;
    }
}

void SnesScreen::reportPointer(QPointF position)
{
    if (session_ == nullptr || videoRect_.isEmpty() || frameSize_.isEmpty()) {
        return;
    }
    const qreal x = (position.x() - videoRect_.x()) / videoRect_.width() * kSnesWidth;
    const qreal y = (position.y() - videoRect_.y()) / videoRect_.height() * logicalLines(frameSize_);
    session_->pointerMoved(int(std::floor(x)), int(std::floor(y)));
}

void SnesScreen::mousePressEvent(QMouseEvent *event)
{
    forceActiveFocus(Qt::MouseFocusReason);
    if (session_ == nullptr || !session_->pointerDevicePlugged()) {
        event->ignore(); // let QML handlers (double-click → fullscreen) see it
        return;
    }
    reportPointer(event->position());
    if (const int button = mouseButtonIndex(event->button())) {
        session_->pointerButton(button, true);
    }
    event->accept();
}

void SnesScreen::mouseReleaseEvent(QMouseEvent *event)
{
    if (session_ == nullptr || !session_->pointerDevicePlugged()) {
        event->ignore();
        return;
    }
    if (const int button = mouseButtonIndex(event->button())) {
        session_->pointerButton(button, false);
    }
    event->accept();
}

void SnesScreen::mouseMoveEvent(QMouseEvent *event)
{
    if (session_ != nullptr && session_->pointerDevicePlugged()) {
        reportPointer(event->position());
        event->accept();
        return;
    }
    event->ignore();
}

void SnesScreen::hoverMoveEvent(QHoverEvent *event)
{
    if (session_ != nullptr && session_->pointerDevicePlugged()) {
        reportPointer(event->position());
    }
    QQuickItem::hoverMoveEvent(event);
}

} // namespace QindaSnes9x::Emu
