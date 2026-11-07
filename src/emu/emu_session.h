// SPDX-License-Identifier: GPL-3.0-or-later
//
// GUI-thread facade over the emulation thread, exposed to QML as `emulator`.
// It owns the session state people see (loaded ROM, pause, speed, state
// slot, pads) and turns menu actions, hotkeys and key input into worker
// commands. Every core access goes through EmuWorker::post()/call().
//
// Pause is the OR of three sources: the user's pause, focus loss (when
// "pause when unfocused" is on) and open modal dialogs (setUiBlocking).

#pragma once

#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

namespace QindaSnes9x::Emu {

class EmuSettings;
class EmuWorker;
class FrameMailbox;

class EmuSession final : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by the application as the `emulator` context property")

    Q_PROPERTY(bool loaded READ loaded NOTIFY loadedChanged FINAL)
    Q_PROPERTY(bool paused READ paused NOTIFY pausedChanged FINAL)
    Q_PROPERTY(bool running READ running NOTIFY runningChanged FINAL)
    Q_PROPERTY(bool fastForward READ fastForward NOTIFY speedChanged FINAL)
    Q_PROPERTY(bool rewinding READ rewinding NOTIFY speedChanged FINAL)
    Q_PROPERTY(bool fullscreen READ fullscreen WRITE setFullscreen NOTIFY fullscreenChanged FINAL)
    Q_PROPERTY(QString romTitle READ romTitle NOTIFY romChanged FINAL)
    Q_PROPERTY(QString romPath READ romPath NOTIFY romChanged FINAL)
    Q_PROPERTY(QString region READ region NOTIFY romChanged FINAL)
    Q_PROPERTY(QString romDetails READ romDetails NOTIFY romChanged FINAL)
    Q_PROPERTY(double fps READ fps NOTIFY fpsChanged FINAL)
    Q_PROPERTY(int stateSlot READ stateSlot NOTIFY stateSlotChanged FINAL)
    Q_PROPERTY(QStringList gamepads READ gamepads NOTIFY gamepadsChanged FINAL)
    Q_PROPERTY(bool audioAvailable READ audioAvailable NOTIFY audioChanged FINAL)
    Q_PROPERTY(QString audioError READ audioError NOTIFY audioChanged FINAL)
    Q_PROPERTY(bool capturing READ capturing NOTIFY capturingChanged FINAL)
    Q_PROPERTY(QString coreVersion READ coreVersion CONSTANT FINAL)
    Q_PROPERTY(QString appVersion READ appVersion CONSTANT FINAL)
    Q_PROPERTY(QStringList romNameFilters READ romNameFilters CONSTANT FINAL)

public:
    EmuSession(EmuSettings &settings, EmuWorker &worker, FrameMailbox &mailbox,
               QObject *parent = nullptr);
    ~EmuSession() override;

    [[nodiscard]] FrameMailbox &mailbox() const { return mailbox_; }
    [[nodiscard]] EmuSettings &settings() const { return settings_; }

    [[nodiscard]] bool loaded() const { return loaded_; }
    [[nodiscard]] bool paused() const { return userPaused_; }
    [[nodiscard]] bool running() const;
    [[nodiscard]] bool fastForward() const { return ffHeld_ || ffToggled_; }
    [[nodiscard]] bool rewinding() const { return rewindHeld_; }
    [[nodiscard]] bool fullscreen() const { return fullscreen_; }
    void setFullscreen(bool fullscreen);
    [[nodiscard]] QString romTitle() const { return romTitle_; }
    [[nodiscard]] QString romPath() const { return romPath_; }
    [[nodiscard]] QString region() const { return region_; }
    [[nodiscard]] QString romDetails() const { return romDetails_; }
    [[nodiscard]] double fps() const { return fps_; }
    [[nodiscard]] int stateSlot() const { return stateSlot_; }
    [[nodiscard]] QStringList gamepads() const { return gamepads_; }
    [[nodiscard]] bool audioAvailable() const { return audioAvailable_; }
    [[nodiscard]] QString audioError() const { return audioError_; }
    [[nodiscard]] bool capturing() const { return capturing_; }
    [[nodiscard]] QString coreVersion() const;
    [[nodiscard]] QString appVersion() const;
    [[nodiscard]] QStringList romNameFilters() const;

    // ---- ROM and machine ----------------------------------------------------
    Q_INVOKABLE bool openRom(const QVariant &location);
    Q_INVOKABLE void closeRom();
    Q_INVOKABLE void togglePause();
    Q_INVOKABLE void setPaused(bool paused);
    Q_INVOKABLE void frameAdvance();
    Q_INVOKABLE void softReset();
    Q_INVOKABLE void powerCycle();
    Q_INVOKABLE void toggleFastForward();
    Q_INVOKABLE void toggleFullscreen();
    Q_INVOKABLE void toggleMute();
    Q_INVOKABLE QString saveScreenshot();
    // Dialogs and pages that take keyboard focus pause the game while open.
    Q_INVOKABLE void setUiBlocking(bool blocking);

    // ---- Save states ----------------------------------------------------------
    Q_INVOKABLE void saveState();
    Q_INVOKABLE void loadState();
    Q_INVOKABLE void selectSlot(int slot);
    Q_INVOKABLE void nextSlot();
    Q_INVOKABLE void previousSlot();
    Q_INVOKABLE void undoLoadState();
    Q_INVOKABLE bool saveStateTo(const QVariant &location);
    Q_INVOKABLE bool loadStateFrom(const QVariant &location);
    Q_INVOKABLE bool slotUsed(int slot);

    // ---- Input ------------------------------------------------------------------
    // Keyboard from SnesScreen. Returns whether the key was consumed.
    bool handleKey(int qtKey, bool pressed, bool autoRepeat);
    void releaseKeys();
    void pointerMoved(int x, int y);
    void pointerButton(int button, bool pressed);
    [[nodiscard]] bool pointerDevicePlugged() const;
    Q_INVOKABLE void beginGamepadCapture();
    Q_INVOKABLE void cancelGamepadCapture();
    Q_INVOKABLE int mapGamepads();

    // ---- Cheats ------------------------------------------------------------------
    // [{enabled, name, code}]
    Q_INVOKABLE QVariantList cheats();
    // Empty string on success, otherwise the reason.
    Q_INVOKABLE QString addCheat(const QString &name, const QString &code);
    Q_INVOKABLE QString updateCheat(int index, const QString &name, const QString &code);
    Q_INVOKABLE void setCheatEnabled(int index, bool enabled);
    Q_INVOKABLE void removeCheat(int index);
    Q_INVOKABLE void removeAllCheats();
    Q_INVOKABLE QString importCheatDatabase();

public slots:
    void dispatchMenuAction(const QString &actionId);
    void setApplicationActive(bool active);

signals:
    void loadedChanged();
    void pausedChanged();
    void runningChanged();
    void speedChanged();
    void fullscreenChanged();
    void romChanged();
    void fpsChanged();
    void stateSlotChanged();
    void gamepadsChanged();
    void audioChanged();
    void capturingChanged();

    void frameReady();
    void osdMessage(const QString &text, const QString &variant);
    void gamepadCaptured(const QString &configString);

    void openRomRequested();
    void saveStateFileRequested();
    void loadStateFileRequested();
    void settingsRequested(const QString &page);
    void cheatsRequested();
    void aboutRequested();
    void quitRequested();

private:
    void triggerHotkey(int shortcut, bool pressed);
    void applyPause();
    void pushSpeed();
    void notify(const QString &text, const QString &variant = QStringLiteral("info"));
    bool requireRom();
    [[nodiscard]] static QString localPath(const QVariant &location);

    EmuSettings &settings_;
    EmuWorker &worker_;
    FrameMailbox &mailbox_;

    bool loaded_ = false;
    bool userPaused_ = false;
    bool focusPaused_ = false;
    int uiBlocking_ = 0;
    bool appliedPause_ = false;
    bool ffHeld_ = false;
    bool ffToggled_ = false;
    bool rewindHeld_ = false;
    bool fullscreen_ = false;
    bool capturing_ = false;
    bool audioAvailable_ = false;
    QString audioError_;
    QString romTitle_;
    QString romPath_;
    QString region_;
    QString romDetails_;
    double fps_ = 0.0;
    int stateSlot_ = 0;
    QStringList gamepads_;
    QSet<int> pressedKeys_;
};

} // namespace QindaSnes9x::Emu
