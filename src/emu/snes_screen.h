// SPDX-License-Identifier: GPL-3.0-or-later
//
// The emulator picture as a Qt Quick item. Frames come from the session's
// FrameMailbox; each new one becomes a scene-graph texture, drawn with
// nearest or linear filtering inside videoRect (aspect-corrected, optionally
// integer-scaled). It works on every RHI backend — no GL-specific code.
//
// The item is also the game's keyboard and pointer surface: with active
// focus it forwards keys to EmuSession::handleKey, and with a SNES Mouse or
// Super Scope plugged in it reports the pointer in SNES pixel coordinates.
//
// AGENT-GUARD: the mailbox is read on the GUI thread (onFrameReady) and the
// image handed to updatePaintNode, which runs while the GUI thread is blocked
// in the scene-graph sync. Never read the mailbox from updatePaintNode, and
// never emit from it.

#pragma once

#include <QImage>
#include <QPointer>
#include <QQuickItem>
#include <QRectF>
#include <QSize>
#include <QtQml/qqmlregistration.h>

namespace QindaSnes9x::Emu {

class EmuSession;

// Not final: QML instantiates it through a derived QQmlElement wrapper.
class SnesScreen : public QQuickItem
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QindaSnes9x::Emu::EmuSession *session READ session WRITE setSession NOTIFY sessionChanged FINAL)
    Q_PROPERTY(bool smoothScaling READ smoothScaling WRITE setSmoothScaling NOTIFY presentationChanged FINAL)
    Q_PROPERTY(bool keepAspect READ keepAspect WRITE setKeepAspect NOTIFY presentationChanged FINAL)
    Q_PROPERTY(bool integerScale READ integerScale WRITE setIntegerScale NOTIFY presentationChanged FINAL)
    // Display aspect of a 256×224 picture: 4/3 for a TV, 8/7 for square pixels.
    Q_PROPERTY(qreal aspectRatio READ aspectRatio WRITE setAspectRatio NOTIFY presentationChanged FINAL)
    Q_PROPERTY(QRectF videoRect READ videoRect NOTIFY videoRectChanged FINAL)
    Q_PROPERTY(QSize frameSize READ frameSize NOTIFY frameSizeChanged FINAL)

public:
    explicit SnesScreen(QQuickItem *parent = nullptr);

    [[nodiscard]] EmuSession *session() const { return session_; }
    void setSession(EmuSession *session);
    [[nodiscard]] bool smoothScaling() const { return smoothScaling_; }
    void setSmoothScaling(bool smooth);
    [[nodiscard]] bool keepAspect() const { return keepAspect_; }
    void setKeepAspect(bool keep);
    [[nodiscard]] bool integerScale() const { return integerScale_; }
    void setIntegerScale(bool integer);
    [[nodiscard]] qreal aspectRatio() const { return aspectRatio_; }
    void setAspectRatio(qreal ratio);
    [[nodiscard]] QRectF videoRect() const { return videoRect_; }
    [[nodiscard]] QSize frameSize() const { return frameSize_; }

signals:
    void sessionChanged();
    void presentationChanged();
    void videoRectChanged();
    void frameSizeChanged();

protected:
    QSGNode *updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *data) override;
    void geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry) override;
    void keyPressEvent(QKeyEvent *event) override;
    void keyReleaseEvent(QKeyEvent *event) override;
    void focusOutEvent(QFocusEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void hoverMoveEvent(QHoverEvent *event) override;

private:
    void onFrameReady();
    void updateVideoRect();
    void reportPointer(QPointF position);
    [[nodiscard]] static int mouseButtonIndex(Qt::MouseButton button);

    QPointer<EmuSession> session_;
    QMetaObject::Connection frameConnection_;
    QImage pending_;
    bool pendingChanged_ = false;
    quint64 serial_ = 0;
    QSize frameSize_;
    QRectF videoRect_;
    bool smoothScaling_ = true;
    bool keepAspect_ = true;
    bool integerScale_ = false;
    qreal aspectRatio_ = 4.0 / 3.0;
};

} // namespace QindaSnes9x::Emu
