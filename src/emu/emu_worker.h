// SPDX-License-Identifier: GPL-3.0-or-later
//
// The emulation thread. Snes9x keeps its whole machine in globals, so every
// core call — ROM loading, frames, states, cheats, input reports — runs on
// this one thread. The GUI talks to it through post() (fire and forget),
// call() (blocking, for small queries) and the input queue.
//
// Loop, per iteration: run queued tasks, drain queued key input, poll SDL
// pads, then run one frame when a ROM is active, unpaused and due. Pacing is
// a steady-clock frame deadline (Settings.FrameTime), audio-buffer waits in
// sound-sync mode, or none while fast-forwarding / unthrottled.
//
// AGENT-GUARD: the core never sees hotkey bindings. updateBindings() would
// map upstream's shortcut table to core commands (plain "1" = QuickSave001,
// and this frontend strips modifiers from key input), so applyConfig() hands
// the core a copy whose shortcut table is empty; hotkeys are matched here
// (pads) and in EmuSession (keyboard).

#pragma once

#include "EmuBinding.hpp"
#include "EmuConfig.hpp"

#include <QObject>
#include <QString>
#include <QStringList>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <thread>
#include <type_traits>
#include <vector>

class Snes9xController;
class S9xSoundDriver;

namespace QindaSnes9x::Emu {

class FrameMailbox;
class GamepadBridge;

struct RomInfo
{
    QString title;
    QString path;
    bool pal = false;
    quint32 crc32 = 0;
    QString details; // the core's load report (mapper, SRAM, checksum)
};

struct CheatRow
{
    bool enabled = false;
    std::string name;
    std::string code;
};

class EmuWorker final : public QObject
{
    Q_OBJECT

public:
    explicit EmuWorker(FrameMailbox &mailbox, QObject *parent = nullptr);
    ~EmuWorker() override;

    // AGENT-CONTRACT: the QindaQt desktop's controller plugin hands a pad to
    // whichever foreground process opens it through SDL ("only a game in the
    // foreground may take the controller"). Headless verification runs must
    // call setGamepadsEnabled(false) before start() so they never open a pad.
    void setGamepadsEnabled(bool enabled) { gamepadsEnabled_ = enabled; }
    void start(const EmuConfig &config);
    void stop();

    // ---- GUI thread -------------------------------------------------------
    void post(std::function<void()> task);

    // Run fn on the emulation thread and wait for its result. Returns a
    // value-initialised result when the thread is not running.
    template <typename Fn>
    auto call(Fn &&fn) -> std::invoke_result_t<Fn>
    {
        using Result = std::invoke_result_t<Fn>;
        if (std::this_thread::get_id() == thread_.get_id()) {
            return fn();
        }
        if (!running_.load()) {
            if constexpr (std::is_void_v<Result>) {
                return;
            } else {
                return Result{};
            }
        }
        auto task = std::make_shared<std::packaged_task<Result()>>(std::forward<Fn>(fn));
        auto future = task->get_future();
        post([task] { (*task)(); });
        return future.get();
    }

    void pushInput(const EmuBinding &binding, bool pressed);
    void setCaptureArmed(bool armed) { captureArmed_.store(armed); }
    // AGENT-CONTRACT: matches the desktop controller plugin's rule (ADR-0428:
    // only the focused window's process owns the pad). While the window is
    // inactive, pad presses drive the desktop, not the game.
    void setPadInputEnabled(bool enabled) { padInputEnabled_.store(enabled); }
    // Called by the GUI after it consumed a frameReady notification.
    void acknowledgeFrame() { framePending_.store(false); }

    // ---- Emulation thread (inside post/call tasks) ------------------------
    void applyConfig(const EmuConfig &config);
    bool loadRom(const std::string &path, RomInfo &info);
    void closeRom();
    [[nodiscard]] bool romActive() const;
    void setPaused(bool paused);
    void advanceFrame();
    void setFastForward(bool held, bool toggled);
    void setRewinding(bool rewinding);
    void setPointer(int x, int y);
    void setMouseButton(int button, bool pressed);
    void releaseAllInput();
    // Discard the core's pending on-screen message (the session reports the
    // outcome of its own commands in plainer words).
    void dropInfoString();
    [[nodiscard]] Snes9xController *core() const { return core_; }
    [[nodiscard]] std::vector<CheatRow> cheats() const;
    [[nodiscard]] QStringList gamepadNames() const;
    // Standard-layout bindings for every connected pad (pad N -> port N).
    [[nodiscard]] std::vector<std::tuple<int, int, int, EmuBinding>> standardPadBindings() const;

signals:
    void frameReady();
    void infoMessage(const QString &text);
    void fpsMeasured(double fps);
    void gamepadsChanged(const QStringList &names);
    void gamepadCaptured(const QString &configString);
    void hotkeyTriggered(int shortcut, bool pressed);
    void audioStatus(bool ok, const QString &error);

private:
    using Clock = std::chrono::steady_clock;

    void run(EmuConfig config);
    void drainTasks();
    void drainInput();
    void pollGamepads();
    void routeInput(EmuBinding binding, bool pressed, bool fromPad);
    void runFrame();
    void schedule(Clock::time_point now);
    [[nodiscard]] bool unthrottled() const;
    void openAudio();
    void closeAudio();
    void writeAudio(std::int16_t *data, int samples);
    void applySpeedFlags();
    void initRewind();
    void consumeInfoString();
    [[nodiscard]] int matchHotkey(const EmuBinding &binding) const;

    FrameMailbox &mailbox_;
    std::thread thread_;
    bool gamepadsEnabled_ = true;
    std::atomic<bool> running_ {false};
    std::atomic<bool> stopping_ {false};
    std::atomic<bool> captureArmed_ {false};
    std::atomic<bool> padInputEnabled_ {true};
    std::atomic<bool> framePending_ {false};

    std::mutex taskMutex_;
    std::condition_variable taskCv_;
    std::deque<std::function<void()>> tasks_;
    std::deque<std::pair<EmuBinding, bool>> input_;

    // Emulation-thread state.
    Snes9xController *core_ = nullptr;
    EmuConfig config_;
    std::unique_ptr<S9xSoundDriver> audio_;
    int audioRate_ = 0;
    int audioBufferMs_ = 0;
    std::unique_ptr<GamepadBridge> gamepads_;
    std::vector<std::uint32_t> heldHashes_;
    bool paused_ = false;
    bool ffHeld_ = false;
    bool ffToggled_ = false;
    int pointerX_ = 0;
    int pointerY_ = 0;
    Clock::time_point nextFrame_ {};
    Clock::time_point fpsWindowStart_ {};
    int fpsFrames_ = 0;
};

} // namespace QindaSnes9x::Emu
