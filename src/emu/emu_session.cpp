// SPDX-License-Identifier: GPL-3.0-or-later

#include "emu_session.h"

#include "emu_settings.h"
#include "emu_worker.h"
#include "frame_mailbox.h"
#include "input_names.h"

#include "Snes9xController.hpp"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QUrl>

namespace QindaSnes9x::Emu {

namespace {

constexpr int kSlotCount = 10;

// Core messages name whole paths ("/home/…/Game.003 saved"); show file names.
QString shortenPaths(QString text)
{
    static const QRegularExpression path(QStringLiteral("(?:/[^/\\s]+)+/([^/\\s]+)"));
    return text.replace(path, QStringLiteral("\\1"));
}

} // namespace

EmuSession::EmuSession(EmuSettings &settings, EmuWorker &worker, FrameMailbox &mailbox, QObject *parent)
    : QObject(parent)
    , settings_(settings)
    , worker_(worker)
    , mailbox_(mailbox)
{
    connect(&worker_, &EmuWorker::frameReady, this, [this] {
        worker_.acknowledgeFrame();
        emit frameReady();
    });
    connect(&worker_, &EmuWorker::infoMessage, this, [this](const QString &text) {
        notify(shortenPaths(text));
    });
    connect(&worker_, &EmuWorker::fpsMeasured, this, [this](double fps) {
        fps_ = fps;
        emit fpsChanged();
    });
    connect(&worker_, &EmuWorker::audioStatus, this, [this](bool ok, const QString &error) {
        audioAvailable_ = ok;
        audioError_ = error;
        emit audioChanged();
        if (!ok) {
            notify(tr("Sound is unavailable: %1").arg(error), QStringLiteral("warning"));
        }
    });
    connect(&worker_, &EmuWorker::hotkeyTriggered, this, &EmuSession::triggerHotkey);
    connect(&worker_, &EmuWorker::gamepadCaptured, this, [this](const QString &configString) {
        capturing_ = false;
        emit capturingChanged();
        emit gamepadCaptured(configString);
    });
    connect(&worker_, &EmuWorker::gamepadsChanged, this, [this](const QStringList &names) {
        const int previous = int(gamepads_.size());
        gamepads_ = names;
        emit gamepadsChanged();
        if (names.size() > previous) {
            notify(tr("%1 connected").arg(names.constLast()));
            // First pad ever: give port 1 a standard layout so it just works.
            if (!settings_.hasPadBindings(0)) {
                mapGamepads();
            }
        } else if (names.size() < previous) {
            notify(tr("Gamepad disconnected"), QStringLiteral("warning"));
        }
    });

    // Settings edits reach the emulation thread as a full copy.
    connect(&settings_, &EmuSettings::changed, this, [this] {
        const EmuConfig copy = settings_.config();
        worker_.post([this, copy] { worker_.applyConfig(copy); });
        if (!settings_.config().pause_emulation_when_unfocused && focusPaused_) {
            focusPaused_ = false;
            applyPause();
        }
    });
}

EmuSession::~EmuSession() = default;

bool EmuSession::running() const
{
    return loaded_ && !appliedPause_;
}

QString EmuSession::coreVersion() const
{
    return QStringLiteral(QQSNES9X_CORE_VERSION);
}

QString EmuSession::appVersion() const
{
    return QStringLiteral(QQSNES9X_VERSION);
}

QStringList EmuSession::romNameFilters() const
{
    return {
        tr("SNES ROMs (*.sfc *.smc *.swc *.fig *.bs *.st *.zip *.gz *.SFC *.SMC *.SWC *.FIG *.BS *.ZIP)"),
        tr("All files (*)"),
    };
}

void EmuSession::notify(const QString &text, const QString &variant)
{
    emit osdMessage(text, variant);
}

bool EmuSession::requireRom()
{
    if (loaded_) {
        return true;
    }
    notify(tr("Open a ROM first"), QStringLiteral("warning"));
    return false;
}

QString EmuSession::localPath(const QVariant &location)
{
    if (location.metaType() == QMetaType::fromType<QUrl>()) {
        const QUrl url = location.toUrl();
        return url.isLocalFile() ? url.toLocalFile() : url.toString();
    }
    const QString text = location.toString();
    if (text.startsWith(QLatin1String("file:"))) {
        return QUrl(text).toLocalFile();
    }
    return text;
}

// ---- ROM and machine ------------------------------------------------------------

bool EmuSession::openRom(const QVariant &location)
{
    const QString path = localPath(location);
    const QFileInfo info(path);
    if (path.isEmpty() || !info.isFile()) {
        notify(tr("%1 does not exist").arg(path.isEmpty() ? tr("The file") : info.fileName()),
               QStringLiteral("danger"));
        return false;
    }

    RomInfo rom;
    const std::string target = info.absoluteFilePath().toStdString();
    const bool ok = worker_.call([this, target, &rom] { return worker_.loadRom(target, rom); });
    const bool wasLoaded = loaded_;
    loaded_ = ok;
    ffHeld_ = ffToggled_ = rewindHeld_ = false;
    if (!ok) {
        romTitle_.clear();
        romPath_.clear();
        region_.clear();
        romDetails_.clear();
        fps_ = 0.0;
        emit romChanged();
        emit fpsChanged();
        if (wasLoaded) {
            emit loadedChanged();
        }
        applyPause();
        emit speedChanged();
        notify(tr("%1 is not a ROM this emulator can load").arg(info.fileName()), QStringLiteral("danger"));
        return false;
    }

    romTitle_ = rom.title;
    romPath_ = rom.path;
    region_ = rom.pal ? QStringLiteral("PAL") : QStringLiteral("NTSC");
    romDetails_ = rom.details;
    settings_.addRecentRom(romPath_);
    userPaused_ = false;
    emit romChanged();
    emit loadedChanged();
    emit pausedChanged();
    emit speedChanged();
    applyPause();
    if (settings_.config().fullscreen_on_open) {
        setFullscreen(true);
    }
    notify(tr("Loaded %1").arg(romTitle_));
    return true;
}

void EmuSession::closeRom()
{
    if (!loaded_) {
        return;
    }
    worker_.call([this] { worker_.closeRom(); });
    loaded_ = false;
    romTitle_.clear();
    romPath_.clear();
    region_.clear();
    romDetails_.clear();
    fps_ = 0.0;
    ffHeld_ = ffToggled_ = rewindHeld_ = false;
    emit loadedChanged();
    emit romChanged();
    emit fpsChanged();
    emit speedChanged();
    emit frameReady(); // the mailbox is empty now
    applyPause();
    setFullscreen(false);
}

void EmuSession::applyPause()
{
    const bool pause = userPaused_ || focusPaused_ || uiBlocking_ > 0;
    if (pause != appliedPause_) {
        appliedPause_ = pause;
        worker_.post([this, pause] { worker_.setPaused(pause); });
    }
    emit runningChanged();
}

void EmuSession::setPaused(bool paused)
{
    if (!loaded_ && paused) {
        return;
    }
    if (userPaused_ == paused) {
        return;
    }
    userPaused_ = paused;
    emit pausedChanged();
    applyPause();
}

void EmuSession::togglePause()
{
    if (requireRom()) {
        setPaused(!userPaused_);
    }
}

void EmuSession::setUiBlocking(bool blocking)
{
    uiBlocking_ = qMax(0, uiBlocking_ + (blocking ? 1 : -1));
    if (blocking) {
        releaseKeys();
    }
    applyPause();
}

void EmuSession::setApplicationActive(bool active)
{
    worker_.setPadInputEnabled(active);
    if (!active) {
        releaseKeys();
    }
    const bool pause = !active && settings_.config().pause_emulation_when_unfocused;
    if (pause != focusPaused_) {
        focusPaused_ = pause;
        applyPause();
    }
}

void EmuSession::frameAdvance()
{
    if (!requireRom()) {
        return;
    }
    if (!userPaused_) {
        setPaused(true);
        return; // the first press stops on the current frame
    }
    worker_.post([this] { worker_.advanceFrame(); });
}

void EmuSession::softReset()
{
    if (requireRom()) {
        worker_.post([this] {
            worker_.core()->softReset();
            worker_.dropInfoString();
        });
        notify(tr("Reset"));
    }
}

void EmuSession::powerCycle()
{
    if (requireRom()) {
        worker_.post([this] {
            worker_.core()->reset();
            worker_.dropInfoString();
        });
        notify(tr("Power cycled"));
    }
}

void EmuSession::pushSpeed()
{
    const bool held = ffHeld_;
    const bool toggled = ffToggled_;
    const bool rewind = rewindHeld_;
    worker_.post([this, held, toggled, rewind] {
        worker_.setFastForward(held, toggled);
        worker_.setRewinding(rewind);
    });
    emit speedChanged();
}

void EmuSession::toggleFastForward()
{
    if (!requireRom()) {
        return;
    }
    ffToggled_ = !ffToggled_;
    pushSpeed();
}

void EmuSession::setFullscreen(bool fullscreen)
{
    if (fullscreen_ != fullscreen) {
        fullscreen_ = fullscreen;
        emit fullscreenChanged();
    }
}

void EmuSession::toggleFullscreen()
{
    setFullscreen(!fullscreen_);
}

void EmuSession::toggleMute()
{
    const bool mute = !settings_.config().mute_audio;
    settings_.setValue(QStringLiteral("mute_audio"), mute);
    notify(mute ? tr("Sound muted") : tr("Sound on"));
}

QString EmuSession::saveScreenshot()
{
    if (!requireRom()) {
        return {};
    }
    const QImage frame = mailbox_.latest();
    if (frame.isNull()) {
        notify(tr("No picture to save yet"), QStringLiteral("warning"));
        return {};
    }
    const QString folder = QDir(QStandardPaths::writableLocation(QStandardPaths::PicturesLocation))
                               .filePath(QStringLiteral("QindaSnes9x"));
    QDir().mkpath(folder);
    QString base = romTitle_;
    base.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9 _.-]")), QStringLiteral("_"));
    const QString path = QDir(folder).filePath(
        QStringLiteral("%1 %2.png").arg(base, QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH.mm.ss"))));
    if (!frame.convertToFormat(QImage::Format_RGB32).save(path)) {
        notify(tr("Could not save the screenshot"), QStringLiteral("danger"));
        return {};
    }
    notify(tr("Screenshot saved to Pictures/QindaSnes9x"));
    return path;
}

// ---- Save states ------------------------------------------------------------------

bool EmuSession::slotUsed(int slot)
{
    if (!loaded_) {
        return false;
    }
    return worker_.call([this, slot] { return worker_.core()->slotUsed(slot); });
}

void EmuSession::saveState()
{
    if (!requireRom()) {
        return;
    }
    const int slot = stateSlot_;
    const bool ok = worker_.call([this, slot] {
        const bool saved = worker_.core()->saveState(slot);
        worker_.dropInfoString();
        return saved;
    });
    notify(ok ? tr("Saved state to slot %1").arg(slot) : tr("Could not save slot %1").arg(slot),
           ok ? QStringLiteral("success") : QStringLiteral("danger"));
}

void EmuSession::loadState()
{
    if (!requireRom()) {
        return;
    }
    const int slot = stateSlot_;
    enum Result { Empty, Failed, Loaded };
    const Result result = worker_.call([this, slot] {
        if (!worker_.core()->slotUsed(slot)) {
            return Empty;
        }
        const bool loadedState = worker_.core()->loadState(slot);
        worker_.dropInfoString();
        return loadedState ? Loaded : Failed;
    });
    switch (result) {
    case Empty: notify(tr("Slot %1 is empty").arg(slot), QStringLiteral("warning")); break;
    case Failed: notify(tr("Could not load slot %1").arg(slot), QStringLiteral("danger")); break;
    case Loaded: notify(tr("Loaded state from slot %1").arg(slot)); break;
    }
}

void EmuSession::selectSlot(int slot)
{
    slot = ((slot % kSlotCount) + kSlotCount) % kSlotCount;
    if (slot != stateSlot_) {
        stateSlot_ = slot;
        emit stateSlotChanged();
    }
    if (loaded_) {
        notify(slotUsed(slot) ? tr("Slot %1 (saved)").arg(slot) : tr("Slot %1 (empty)").arg(slot));
    }
}

void EmuSession::nextSlot()
{
    selectSlot(stateSlot_ + 1);
}

void EmuSession::previousSlot()
{
    selectSlot(stateSlot_ - 1);
}

void EmuSession::undoLoadState()
{
    if (!requireRom()) {
        return;
    }
    worker_.call([this] {
        worker_.core()->loadUndoState();
        worker_.dropInfoString();
    });
    notify(tr("Restored the game from before the last load"));
}

bool EmuSession::saveStateTo(const QVariant &location)
{
    if (!requireRom()) {
        return false;
    }
    const std::string path = localPath(location).toStdString();
    const bool ok = worker_.call([this, path] {
        const bool saved = worker_.core()->saveState(path);
        worker_.dropInfoString();
        return saved;
    });
    notify(ok ? tr("State saved") : tr("Could not save the state"),
           ok ? QStringLiteral("success") : QStringLiteral("danger"));
    return ok;
}

bool EmuSession::loadStateFrom(const QVariant &location)
{
    if (!requireRom()) {
        return false;
    }
    const std::string path = localPath(location).toStdString();
    const bool ok = worker_.call([this, path] {
        const bool loadedState = worker_.core()->loadState(path);
        worker_.dropInfoString();
        return loadedState;
    });
    notify(ok ? tr("State loaded") : tr("That state does not belong to this game or is damaged"),
           ok ? QStringLiteral("info") : QStringLiteral("danger"));
    return ok;
}

// ---- Input ------------------------------------------------------------------------

bool EmuSession::handleKey(int qtKey, bool pressed, bool autoRepeat)
{
    const int hotkey = settings_.keyboardHotkey(qtKey);
    if (hotkey >= 0) {
        if (!autoRepeat) {
            triggerHotkey(hotkey, pressed);
        }
        return true;
    }
    if (autoRepeat) {
        return true;
    }
    // AGENT-NOTE: modifiers are ignored on purpose. Qt reports Shift with
    // ShiftModifier on press but without it on release, so a binding hashed
    // with modifiers could never be released; a pad needs plain keys anyway.
    if (pressed) {
        pressedKeys_.insert(qtKey);
    } else if (!pressedKeys_.remove(qtKey)) {
        return false; // release of a key pressed elsewhere (e.g. a shortcut)
    }
    worker_.pushInput(keyboardBinding(qtKey), pressed);
    return true;
}

void EmuSession::releaseKeys()
{
    for (const int key : std::as_const(pressedKeys_)) {
        worker_.pushInput(keyboardBinding(key), false);
    }
    pressedKeys_.clear();
    const bool speedWasHeld = ffHeld_ || rewindHeld_;
    ffHeld_ = rewindHeld_ = false;
    worker_.post([this] { worker_.releaseAllInput(); });
    if (speedWasHeld) {
        pushSpeed();
    }
}

void EmuSession::triggerHotkey(int shortcut, bool pressed)
{
    switch (shortcut) {
    case EmuConfig::eFastForward:
        if (loaded_ && ffHeld_ != pressed) {
            ffHeld_ = pressed;
            pushSpeed();
        }
        return;
    case EmuConfig::eRewind:
        if (loaded_ && rewindHeld_ != pressed) {
            if (pressed && settings_.config().rewind_buffer_size <= 0) {
                notify(tr("Rewind is off — set a rewind buffer in Settings → Emulation"),
                       QStringLiteral("warning"));
                return;
            }
            rewindHeld_ = pressed;
            pushSpeed();
        }
        return;
    default:
        break;
    }
    if (!pressed) {
        return;
    }
    switch (shortcut) {
    case EmuConfig::eToggleFastForward: toggleFastForward(); break;
    case EmuConfig::ePauseContinue: togglePause(); break;
    case EmuConfig::eSaveState: saveState(); break;
    case EmuConfig::eLoadState: loadState(); break;
    case EmuConfig::eIncreaseSlot: nextSlot(); break;
    case EmuConfig::eDecreaseSlot: previousSlot(); break;
    default: break;
    }
}

bool EmuSession::pointerDevicePlugged() const
{
    const int ports = settings_.config().port_configuration;
    return ports == EmuConfig::eMousePlusController || ports == EmuConfig::eSuperScopePlusController;
}

void EmuSession::pointerMoved(int x, int y)
{
    worker_.post([this, x, y] { worker_.setPointer(x, y); });
}

void EmuSession::pointerButton(int button, bool pressed)
{
    worker_.post([this, button, pressed] { worker_.setMouseButton(button, pressed); });
}

void EmuSession::beginGamepadCapture()
{
    worker_.setCaptureArmed(true);
    capturing_ = true;
    emit capturingChanged();
}

void EmuSession::cancelGamepadCapture()
{
    worker_.setCaptureArmed(false);
    if (capturing_) {
        capturing_ = false;
        emit capturingChanged();
    }
}

int EmuSession::mapGamepads()
{
    const auto bindings = worker_.call([this] { return worker_.standardPadBindings(); });
    const int added = settings_.addStandardPadBindings(bindings);
    if (bindings.empty()) {
        notify(tr("No gamepad with a standard layout is connected"), QStringLiteral("warning"));
    } else if (added > 0) {
        notify(tr("Gamepad buttons mapped to the SNES layout"), QStringLiteral("success"));
    } else {
        notify(tr("Gamepads already mapped"));
    }
    return added;
}

// ---- Cheats -------------------------------------------------------------------------

QVariantList EmuSession::cheats()
{
    QVariantList rows;
    if (!loaded_) {
        return rows;
    }
    for (const CheatRow &row : worker_.call([this] { return worker_.cheats(); })) {
        rows.append(QVariantMap {
            {QStringLiteral("enabled"), row.enabled},
            {QStringLiteral("name"), QString::fromStdString(row.name)},
            {QStringLiteral("code"), QString::fromStdString(row.code)},
        });
    }
    return rows;
}

QString EmuSession::addCheat(const QString &name, const QString &code)
{
    if (!loaded_) {
        return tr("Open a ROM first");
    }
    const std::string label = name.trimmed().isEmpty() ? code.trimmed().toStdString() : name.trimmed().toStdString();
    const std::string raw = code.trimmed().toStdString();
    const bool ok = worker_.call([this, label, raw] {
        Snes9xController *core = worker_.core();
        const std::string valid = core->validateCheat(raw);
        if (valid.empty() || !core->addCheat(label, valid)) {
            return false;
        }
        core->enableCheat(int(core->getCheatList().size()) - 1);
        return true;
    });
    return ok ? QString() : tr("Not a valid Game Genie, Pro Action Replay or raw code");
}

QString EmuSession::updateCheat(int index, const QString &name, const QString &code)
{
    if (!loaded_) {
        return tr("Open a ROM first");
    }
    const std::string label = name.trimmed().toStdString();
    const std::string raw = code.trimmed().toStdString();
    const bool ok = worker_.call([this, index, label, raw] {
        Snes9xController *core = worker_.core();
        const std::string valid = core->validateCheat(raw);
        return !valid.empty() && core->modifyCheat(index, label, valid) >= 0;
    });
    return ok ? QString() : tr("Not a valid Game Genie, Pro Action Replay or raw code");
}

void EmuSession::setCheatEnabled(int index, bool enabled)
{
    if (!loaded_) {
        return;
    }
    worker_.call([this, index, enabled] {
        if (enabled) {
            worker_.core()->enableCheat(index);
        } else {
            worker_.core()->disableCheat(index);
        }
    });
}

void EmuSession::removeCheat(int index)
{
    if (loaded_) {
        worker_.call([this, index] { worker_.core()->deleteCheat(index); });
    }
}

void EmuSession::removeAllCheats()
{
    if (loaded_) {
        worker_.call([this] { worker_.core()->deleteAllCheats(); });
    }
}

QString EmuSession::importCheatDatabase()
{
    if (!loaded_) {
        return tr("Open a ROM first");
    }
    QString database = qEnvironmentVariable("QQSNES9X_CHEAT_DATABASE");
    if (database.isEmpty()) {
        database = QStandardPaths::locate(QStandardPaths::GenericDataLocation,
                                          QStringLiteral("qqsnes9x/cheats.bml"));
    }
    if (database.isEmpty()) {
        return tr("The cheat database (qqsnes9x/cheats.bml) is not installed");
    }
    const std::string path = database.toStdString();
    const int result = worker_.call([this, path] { return worker_.core()->tryImportCheats(path); });
    if (result == 0) {
        return {};
    }
    return result == -1 ? tr("The cheat database could not be read")
                        : tr("The database has no cheats for this game");
}

// ---- Menu dispatch --------------------------------------------------------------------

void EmuSession::dispatchMenuAction(const QString &actionId)
{
    const auto toggle = [this](const char *key) {
        const QString name = QString::fromLatin1(key);
        settings_.setValue(name, !settings_.value(name).toBool());
    };

    if (actionId == QLatin1String("file.open")) emit openRomRequested();
    else if (actionId == QLatin1String("file.close")) closeRom();
    else if (actionId == QLatin1String("file.quit")) emit quitRequested();
    else if (actionId == QLatin1String("emu.pause")) togglePause();
    else if (actionId == QLatin1String("emu.frame-advance")) frameAdvance();
    else if (actionId == QLatin1String("emu.fast-forward")) toggleFastForward();
    else if (actionId == QLatin1String("emu.reset")) softReset();
    else if (actionId == QLatin1String("emu.power-cycle")) powerCycle();
    else if (actionId == QLatin1String("state.save")) saveState();
    else if (actionId == QLatin1String("state.load")) loadState();
    else if (actionId == QLatin1String("state.slot-prev")) previousSlot();
    else if (actionId == QLatin1String("state.slot-next")) nextSlot();
    else if (actionId == QLatin1String("state.undo-load")) undoLoadState();
    else if (actionId == QLatin1String("state.save-file")) { if (requireRom()) emit saveStateFileRequested(); }
    else if (actionId == QLatin1String("state.load-file")) { if (requireRom()) emit loadStateFileRequested(); }
    else if (actionId == QLatin1String("video.fullscreen")) toggleFullscreen();
    else if (actionId == QLatin1String("video.smooth")) toggle("bilinear_filter");
    else if (actionId == QLatin1String("video.integer")) toggle("use_integer_scaling");
    else if (actionId == QLatin1String("video.pixel-aspect")) {
        const bool square = settings_.config().aspect_ratio_numerator * 7
                            == settings_.config().aspect_ratio_denominator * 8;
        settings_.setValue(QStringLiteral("aspect_ratio_numerator"), square ? 4 : 8);
        settings_.setValue(QStringLiteral("aspect_ratio_denominator"), square ? 3 : 7);
        settings_.setValue(QStringLiteral("maintain_aspect_ratio"), true);
    }
    else if (actionId == QLatin1String("video.screenshot")) saveScreenshot();
    else if (actionId == QLatin1String("audio.mute")) toggleMute();
    else if (actionId == QLatin1String("tools.controls")) emit settingsRequested(QStringLiteral("controls"));
    else if (actionId == QLatin1String("tools.cheats")) { if (requireRom()) emit cheatsRequested(); }
    else if (actionId == QLatin1String("tools.settings")) emit settingsRequested(QString());
    else if (actionId == QLatin1String("help.about")) emit aboutRequested();
    else qWarning("qqsnes9x: unhandled action %s", qPrintable(actionId));
}

} // namespace QindaSnes9x::Emu
