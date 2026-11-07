// SPDX-License-Identifier: GPL-3.0-or-later

#include "emu_worker.h"

#include "frame_mailbox.h"
#include "gamepad_bridge.h"
#include "input_names.h"

#include "Snes9xController.hpp"
#include "s9x_sound_driver_sdl.hpp"

#include "snes9x.h"
#include "memmap.h"
#include "gfx.h"
#include "controls.h"
#include "statemanager.h"

#include <QFileInfo>

#include <algorithm>
#include <cstring>

// Defined by upstream's Snes9xController.cpp, next to the rewind logic in
// Snes9xController::mainLoop(). Upstream only sizes it when the setting
// changes while a game runs; this frontend also sizes it after each load.
extern StateManager g_state_manager;

namespace QindaSnes9x::Emu {

using namespace std::chrono_literals;

EmuWorker::EmuWorker(FrameMailbox &mailbox, QObject *parent)
    : QObject(parent)
    , mailbox_(mailbox)
{
}

EmuWorker::~EmuWorker()
{
    stop();
}

void EmuWorker::start(const EmuConfig &config)
{
    if (running_.exchange(true)) {
        return;
    }
    stopping_.store(false);
    thread_ = std::thread([this, config] { run(config); });
}

void EmuWorker::stop()
{
    if (!thread_.joinable()) {
        return;
    }
    {
        std::lock_guard lock(taskMutex_);
        stopping_.store(true);
    }
    taskCv_.notify_all();
    thread_.join();
    running_.store(false);
}

void EmuWorker::post(std::function<void()> task)
{
    {
        std::lock_guard lock(taskMutex_);
        tasks_.push_back(std::move(task));
    }
    taskCv_.notify_all();
}

void EmuWorker::pushInput(const EmuBinding &binding, bool pressed)
{
    {
        std::lock_guard lock(taskMutex_);
        input_.emplace_back(binding, pressed);
    }
    taskCv_.notify_all();
}

// ---- Thread body -------------------------------------------------------------

void EmuWorker::run(EmuConfig config)
{
    core_ = Snes9xController::get(); // initialises the core on this thread
    core_->screen_output_function = [this](std::uint16_t *data, int width, int height,
                                           int strideBytes, double) {
        mailbox_.publish(data, width, height, strideBytes);
        if (!framePending_.exchange(true)) {
            emit frameReady();
        }
    };
    if (gamepadsEnabled_) {
        gamepads_ = std::make_unique<GamepadBridge>();
    }
    applyConfig(config);

    nextFrame_ = fpsWindowStart_ = Clock::now();
    while (!stopping_.load()) {
        drainTasks();
        drainInput();
        pollGamepads();
        consumeInfoString();

        const bool live = core_->active && !paused_;
        const auto now = Clock::now();
        if (live && now >= nextFrame_) {
            runFrame();
            schedule(Clock::now());
            continue;
        }

        const auto deadline = live ? nextFrame_ : now + 8ms; // idle: keep polling pads
        {
            std::unique_lock lock(taskMutex_);
            taskCv_.wait_until(lock, deadline, [this] {
                return stopping_.load() || !tasks_.empty() || !input_.empty();
            });
        }
        if (!live) {
            nextFrame_ = fpsWindowStart_ = Clock::now();
            fpsFrames_ = 0;
        }
    }

    drainTasks(); // release any caller blocked in call()
    if (core_->active) {
        S9xAutoSaveSRAM();
    }
    core_->screen_output_function = nullptr;
    closeAudio();
    gamepads_.reset();
}

void EmuWorker::drainTasks()
{
    std::deque<std::function<void()>> tasks;
    {
        std::lock_guard lock(taskMutex_);
        tasks.swap(tasks_);
    }
    for (auto &task : tasks) {
        task();
    }
}

void EmuWorker::drainInput()
{
    std::deque<std::pair<EmuBinding, bool>> input;
    {
        std::lock_guard lock(taskMutex_);
        input.swap(input_);
    }
    for (auto &[binding, pressed] : input) {
        routeInput(binding, pressed, false);
    }
}

void EmuWorker::pollGamepads()
{
    if (!gamepads_) {
        return;
    }
    bool devicesChanged = false;
    for (const auto &input : gamepads_->poll(devicesChanged)) {
        routeInput(input.binding, input.pressed, true);
    }
    if (devicesChanged) {
        emit gamepadsChanged(gamepads_->deviceNames());
    }
}

int EmuWorker::matchHotkey(const EmuBinding &binding) const
{
    for (const HotkeySpec &hotkey : supportedHotkeys()) {
        for (int slot = 0; slot < EmuConfig::allowed_bindings; ++slot) {
            if (sameInput(config_.binding.shortcuts[hotkey.shortcut * EmuConfig::allowed_bindings + slot],
                          binding)) {
                return hotkey.shortcut;
            }
        }
    }
    return -1;
}

void EmuWorker::routeInput(EmuBinding binding, bool pressed, bool fromPad)
{
    if (fromPad && !pressed && !padInputEnabled_.load()) {
        // Let releases through so nothing pressed before focus loss sticks.
        const auto held = std::find(heldHashes_.begin(), heldHashes_.end(), binding.hash());
        if (held == heldHashes_.end()) {
            return;
        }
    } else if (fromPad && !padInputEnabled_.load()) {
        return;
    }
    if (fromPad && pressed && captureArmed_.exchange(false)) {
        emit gamepadCaptured(QString::fromStdString(binding.to_config_string()));
        return;
    }
    if (fromPad) {
        if (const int hotkey = matchHotkey(binding); hotkey >= 0) {
            emit hotkeyTriggered(hotkey, pressed);
            return;
        }
    }

    const std::uint32_t id = binding.hash();
    const auto held = std::find(heldHashes_.begin(), heldHashes_.end(), id);
    if (pressed && held == heldHashes_.end()) {
        heldHashes_.push_back(id);
    } else if (!pressed && held != heldHashes_.end()) {
        heldHashes_.erase(held);
    }
    core_->reportBinding(binding, pressed);
}

void EmuWorker::releaseAllInput()
{
    for (const std::uint32_t id : heldHashes_) {
        S9xReportButton(id, false);
    }
    heldHashes_.clear();
    ffHeld_ = false;
    if (core_ != nullptr) {
        core_->rewinding = false;
    }
    applySpeedFlags();
}

// ---- Frames and pacing ---------------------------------------------------------

void EmuWorker::runFrame()
{
    core_->mainLoop();
    applySpeedFlags(); // the rewind buffer may have run dry
    ++fpsFrames_;
    const auto now = Clock::now();
    const auto window = now - fpsWindowStart_;
    if (window >= 1s) {
        const double seconds = std::chrono::duration<double>(window).count();
        emit fpsMeasured(fpsFrames_ / seconds);
        fpsFrames_ = 0;
        fpsWindowStart_ = now;
    }
}

bool EmuWorker::unthrottled() const
{
    if (Settings.TurboMode || config_.speed_sync_method == EmuConfig::eUnlimited) {
        return true;
    }
    // Sound sync paces inside writeAudio(), which waits for buffer space.
    return config_.speed_sync_method == EmuConfig::eSoundSync && audio_ != nullptr;
}

void EmuWorker::schedule(Clock::time_point now)
{
    if (unthrottled()) {
        nextFrame_ = now;
        return;
    }
    const auto frame = std::chrono::microseconds(Settings.FrameTime > 0 ? Settings.FrameTime : 16639);
    nextFrame_ += frame;
    if (nextFrame_ < now - 6 * frame) {
        nextFrame_ = now; // a long stall (load, debugger): do not sprint to catch up
    }
}

void EmuWorker::applySpeedFlags()
{
    if (core_ == nullptr) {
        return;
    }
    const bool turbo = ffHeld_ || ffToggled_;
    Settings.TurboMode = turbo;
    if (!turbo) {
        // AGENT-GUARD: S9xSyncSpeed decided at the end of the last turbo
        // frame whether the next one renders. Without this, the first frame
        // after fast-forward (or a frame advance right after it) may run
        // without drawing, leaving a stale picture on a paused screen.
        IPPU.RenderThisFrame = true;
    }
    const bool alternate = turbo || core_->rewinding;
    const bool mute = config_.mute_audio || (config_.mute_audio_during_alternate_speed && alternate);
    // Bit 0x80 belongs to Snes9xController::mainLoop (muted while rewinding).
    Settings.Mute = (Settings.Mute & 0x80) | (mute ? 1 : 0);
}

void EmuWorker::dropInfoString()
{
    if (config_.display_messages != EmuConfig::eInscreen) {
        GFX.InfoString.clear();
        GFX.InfoStringTimeout = 0;
    }
}

void EmuWorker::consumeInfoString()
{
    if (core_ == nullptr || config_.display_messages == EmuConfig::eInscreen || GFX.InfoString.empty()) {
        return; // in-frame mode: the core draws and expires its own messages
    }
    if (config_.display_messages == EmuConfig::eOnscreen) {
        emit infoMessage(QString::fromStdString(GFX.InfoString));
    }
    // Consume it so a repeat of the same text is still reported.
    GFX.InfoString.clear();
    GFX.InfoStringTimeout = 0;
}

// ---- Audio -----------------------------------------------------------------------

void EmuWorker::openAudio()
{
    closeAudio();
    auto driver = std::make_unique<S9xSDLSoundDriver>();
    driver->init();
    if (!driver->open_device(config_.playback_rate, config_.audio_buffer_size_ms)) {
        emit audioStatus(false, QString::fromUtf8(SDL_GetError()));
        return;
    }
    driver->start();
    audio_ = std::move(driver);
    audioRate_ = config_.playback_rate;
    audioBufferMs_ = config_.audio_buffer_size_ms;
    core_->sound_output_function = [this](std::int16_t *data, int samples) { writeAudio(data, samples); };
    emit audioStatus(true, {});
}

void EmuWorker::closeAudio()
{
    if (core_ != nullptr) {
        core_->sound_output_function = nullptr;
    }
    audio_.reset();
    audioRate_ = 0;
    audioBufferMs_ = 0;
}

void EmuWorker::writeAudio(std::int16_t *data, int samples)
{
    if (!audio_) {
        return;
    }
    if (config_.speed_sync_method == EmuConfig::eSoundSync && !core_->isAbnormalSpeed()) {
        for (int tries = 0; audio_->space_free() < samples && tries < 500 && !stopping_.load(); ++tries) {
            std::this_thread::sleep_for(50us);
        }
    }
    const auto [empty, total] = audio_->buffer_level();
    core_->updateSoundBufferLevel(empty, total);
    if (!audio_->write_samples(data, samples)) {
        core_->clearSoundBuffer();
    }
}

// ---- Commands (emulation thread) ----------------------------------------------

void EmuWorker::applyConfig(const EmuConfig &config)
{
    const bool audioChanged = !audio_ || config.playback_rate != audioRate_
        || config.audio_buffer_size_ms != audioBufferMs_;
    config_ = config;

    EmuConfig coreView = config_;
    for (EmuBinding &shortcut : coreView.binding.shortcuts) {
        shortcut = EmuBinding {};
    }
    core_->updateSettings(&coreView);
    core_->updateBindings(&coreView);
    pointerX_ = pointerY_ = 0; // updateBindings re-centres the pointer
    Settings.AutoSaveDelay = config_.sram_save_interval;
    applySpeedFlags();
    if (audioChanged) {
        openAudio();
    }
}

bool EmuWorker::loadRom(const std::string &path, RomInfo &info)
{
    releaseAllInput();
    ffToggled_ = false;
    if (!core_->openFile(path)) { // auto-saves the previous game's SRAM
        mailbox_.clear();
        applySpeedFlags();
        return false;
    }
    applyConfig(config_); // re-map pads and folders for the new cartridge
    initRewind();
    core_->clearSoundBuffer();
    nextFrame_ = Clock::now();

    const QString name = QString::fromLatin1(Memory.ROMName, qsizetype(strnlen(Memory.ROMName, ROM_NAME_LEN)))
                             .trimmed();
    info.path = QString::fromStdString(path);
    info.title = name.isEmpty() ? QFileInfo(info.path).completeBaseName() : name;
    info.pal = Settings.PAL;
    info.crc32 = Memory.ROMCRC32;
    info.details = QString::fromStdString(GFX.InfoString).trimmed();
    dropInfoString();
    return true;
}

void EmuWorker::initRewind()
{
    if (config_.rewind_buffer_size > 0) {
        g_state_manager.init(std::size_t(config_.rewind_buffer_size) * 1048576);
    }
}

void EmuWorker::closeRom()
{
    if (core_->active) {
        S9xAutoSaveSRAM();
        core_->active = false;
    }
    releaseAllInput();
    ffToggled_ = false;
    applySpeedFlags();
    core_->clearSoundBuffer();
    mailbox_.clear();
}

bool EmuWorker::romActive() const
{
    return core_ != nullptr && core_->active;
}

void EmuWorker::setPaused(bool paused)
{
    paused_ = paused;
    core_->setPaused(paused);
    if (!paused) {
        nextFrame_ = Clock::now();
        core_->clearSoundBuffer();
    }
}

void EmuWorker::advanceFrame()
{
    if (!core_->active || !paused_) {
        return;
    }
    core_->setPaused(false);
    runFrame();
    core_->setPaused(true);
}

void EmuWorker::setFastForward(bool held, bool toggled)
{
    ffHeld_ = held;
    ffToggled_ = toggled;
    applySpeedFlags();
    nextFrame_ = Clock::now();
}

void EmuWorker::setRewinding(bool rewinding)
{
    core_->rewinding = rewinding && config_.rewind_buffer_size > 0;
    applySpeedFlags();
}

void EmuWorker::setPointer(int x, int y)
{
    core_->reportPointer(x - pointerX_, y - pointerY_);
    pointerX_ = x;
    pointerY_ = y;
}

void EmuWorker::setMouseButton(int button, bool pressed)
{
    core_->reportMouseButton(button, pressed);
}

std::vector<CheatRow> EmuWorker::cheats() const
{
    std::vector<CheatRow> rows;
    for (const auto &[enabled, name, code] : core_->getCheatList()) {
        rows.push_back({enabled, name, code});
    }
    return rows;
}

QStringList EmuWorker::gamepadNames() const
{
    return gamepads_ ? gamepads_->deviceNames() : QStringList {};
}

std::vector<std::tuple<int, int, int, EmuBinding>> EmuWorker::standardPadBindings() const
{
    std::vector<std::tuple<int, int, int, EmuBinding>> result;
    if (!gamepads_) {
        return result;
    }
    for (int pad = 0; pad < 5; ++pad) {
        for (const auto &binding : gamepads_->standardBindings(pad)) {
            result.emplace_back(pad, binding.button, binding.slot, binding.binding);
        }
    }
    return result;
}

} // namespace QindaSnes9x::Emu
