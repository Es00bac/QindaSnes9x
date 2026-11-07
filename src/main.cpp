// SPDX-License-Identifier: GPL-3.0-or-later
//
// QindaSnes9x bootstrap. Composition (GUI thread, constructor-visible):
//
//   EmuSettings            — upstream EmuConfig as a QML model (`settings`)
//   FrameMailbox           — finished frames, emulation thread → GUI
//   EmuWorker              — the emulation thread that owns the Snes9x core
//   EmuSession             — the QML facade over the worker (`emulator`)
//   ApplicationCoordinator — the AppShell action/menu model (`coordinator`)
//   Main.qml (Tk.AppWindow)— QindaTK chrome around the SnesScreen item
//   composeFirstPartyMenuExport — the desktop global menu; fail-closed, so
//                            the in-window Tk.MenuBar shows whenever the
//                            export is not live
//
// Shutdown: the menu export goes first (it must not outlive the window), then
// the worker stops, which auto-saves SRAM and cheats for the running game.

#include "app/action_catalog.h"
#include "emu/emu_session.h"
#include "emu/emu_settings.h"
#include "emu/emu_worker.h"
#include "emu/frame_mailbox.h"

#include <qindaqt/app_shell/application_coordinator.h>
#include <qindaqt/app_shell/menu_export/first_party_composition.h>

#include <QCommandLineParser>
#include <QDBusConnection>
#include <QGuiApplication>
#include <QPointer>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QTimer>

#include <cstdio>

using namespace QindaSnes9x;
using QindaQt::AppShell::ApplicationCoordinator;

namespace {

void syncChecked(ApplicationCoordinator &coordinator, const char *id, bool checked)
{
    static_cast<void>(coordinator.setActionChecked(QString::fromLatin1(id), checked));
}

void syncMenuState(ApplicationCoordinator &coordinator, const Emu::EmuSession &session,
                   const Emu::EmuSettings &settings)
{
    const EmuConfig &config = settings.config();
    syncChecked(coordinator, "emu.pause", session.paused());
    syncChecked(coordinator, "emu.fast-forward", session.fastForward());
    syncChecked(coordinator, "video.fullscreen", session.fullscreen());
    syncChecked(coordinator, "video.smooth", config.bilinear_filter);
    syncChecked(coordinator, "video.integer", config.use_integer_scaling);
    syncChecked(coordinator, "video.pixel-aspect",
                config.aspect_ratio_numerator * 7 == config.aspect_ratio_denominator * 8);
    syncChecked(coordinator, "audio.mute", config.mute_audio);

    // Commands that act on a running cartridge.
    static const char *const romActions[] = {
        "file.close", "emu.pause", "emu.frame-advance", "emu.fast-forward", "emu.reset",
        "emu.power-cycle", "state.save", "state.load", "state.undo-load", "state.save-file",
        "state.load-file", "video.screenshot", "tools.cheats",
    };
    for (const char *id : romActions) {
        static_cast<void>(coordinator.setActionEnabled(QString::fromLatin1(id), session.loaded()));
    }
}

} // namespace

int main(int argc, char **argv)
{
    QGuiApplication application(argc, argv);
    QGuiApplication::setApplicationName(QStringLiteral("qqsnes9x"));
    QGuiApplication::setApplicationDisplayName(QStringLiteral("QindaSnes9x"));
    QGuiApplication::setOrganizationName(QStringLiteral("QindaQt"));
    QGuiApplication::setDesktopFileName(QStringLiteral("org.qindaqt.QQSnes9x"));
    QGuiApplication::setApplicationVersion(QStringLiteral(QQSNES9X_VERSION));

    QCommandLineParser parser;
    parser.setApplicationDescription(
        QStringLiteral("QindaSnes9x — the Snes9x SNES emulator with a QindaTK interface"));
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addPositionalArgument(QStringLiteral("rom"), QStringLiteral("ROM to start"),
                                 QStringLiteral("[rom]"));
    parser.addOption({QStringLiteral("fullscreen"), QStringLiteral("Start in fullscreen")});
    parser.addOption({QStringLiteral("no-gamepads"),
                      QStringLiteral("Do not open gamepads (keyboard only)")});
    // Verification seam: grab the window after a delay, save it, exit. Works
    // under QT_QPA_PLATFORM=offscreen; QQSNES9X_SCREENSHOT_MS sets the delay.
    parser.addOption({QStringLiteral("screenshot"),
                      QStringLiteral("Save a window screenshot to PATH and exit"),
                      QStringLiteral("path")});
    // Companion seam for --screenshot: activate menu actions (by catalog id)
    // shortly after start-up, e.g. --action tools.controls.
    parser.addOption({QStringLiteral("action"),
                      QStringLiteral("Activate the menu action ID after start-up (repeatable)"),
                      QStringLiteral("id")});
    parser.process(application);

    Emu::EmuSettings settings;
    settings.load();
    Emu::FrameMailbox mailbox;
    Emu::EmuWorker worker(mailbox);
    Emu::EmuSession session(settings, worker, mailbox);
    // A headless screenshot run must not take the desktop's gamepad.
    worker.setGamepadsEnabled(!parser.isSet(QStringLiteral("screenshot"))
                              && !parser.isSet(QStringLiteral("no-gamepads"))
                              && qEnvironmentVariableIntValue("QQSNES9X_NO_GAMEPADS") == 0);
    worker.start(settings.config());

    ApplicationCoordinator coordinator;
    coordinator.setApplicationName(QStringLiteral("QindaSnes9x"));
    if (const QindaQt::AppShell::Error error = coordinator.replaceActions(App::buildEmulatorActions());
        !error.ok()) {
        qFatal("qqsnes9x: action catalog rejected: %s", qPrintable(error.message));
    }
    QObject::connect(&coordinator, &ApplicationCoordinator::actionRequested,
                     &session, &Emu::EmuSession::dispatchMenuAction);

    // Keep checkable and ROM-dependent menu entries truthful.
    const auto sync = [&coordinator, &session, &settings] { syncMenuState(coordinator, session, settings); };
    QObject::connect(&session, &Emu::EmuSession::pausedChanged, &coordinator, sync);
    QObject::connect(&session, &Emu::EmuSession::speedChanged, &coordinator, sync);
    QObject::connect(&session, &Emu::EmuSession::fullscreenChanged, &coordinator, sync);
    QObject::connect(&session, &Emu::EmuSession::loadedChanged, &coordinator, sync);
    QObject::connect(&settings, &Emu::EmuSettings::changed, &coordinator, sync);
    QObject::connect(&session, &Emu::EmuSession::romChanged, &coordinator, [&coordinator, &session] {
        coordinator.setWindowTitle(session.romTitle());
    });
    sync();

    QObject::connect(&application, &QGuiApplication::applicationStateChanged, &session,
                     [&session](Qt::ApplicationState state) {
                         session.setApplicationActive(state == Qt::ApplicationActive);
                     });

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("emulator"), &session);
    engine.rootContext()->setContextProperty(QStringLiteral("settings"), &settings);
    engine.rootContext()->setContextProperty(QStringLiteral("coordinator"), &coordinator);
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &application,
                     [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.loadFromModule(QStringLiteral("QindaSnes9x"), QStringLiteral("Main"));

    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
    if (window == nullptr) {
        worker.stop();
        return 1;
    }
    QObject::connect(&session, &Emu::EmuSession::quitRequested, window, &QQuickWindow::close);

    if (parser.isSet(QStringLiteral("fullscreen"))) {
        session.setFullscreen(true);
    }
    if (const QStringList roms = parser.positionalArguments(); !roms.isEmpty()) {
        const QString rom = roms.constFirst();
        QTimer::singleShot(0, &session, [&session, rom] { session.openRom(rom); });
    }
    if (const QStringList actions = parser.values(QStringLiteral("action")); !actions.isEmpty()) {
        QTimer::singleShot(400, &coordinator, [&coordinator, actions] {
            for (const QString &action : actions) {
                if (!coordinator.activateAction(action)) {
                    std::fprintf(stderr, "qqsnes9x: unknown or disabled action %s\n", qPrintable(action));
                }
            }
        });
    }
    if (parser.isSet(QStringLiteral("screenshot"))) {
        const QString path = parser.value(QStringLiteral("screenshot"));
        const int delayMs = qEnvironmentVariableIntValue("QQSNES9X_SCREENSHOT_MS") > 0
            ? qEnvironmentVariableIntValue("QQSNES9X_SCREENSHOT_MS") : 1500;
        QTimer::singleShot(delayMs, window, [window, path] {
            if (window->grabWindow().save(path)) {
                std::fprintf(stdout, "screenshot=%s\n", qPrintable(path));
            } else {
                std::fprintf(stderr, "qqsnes9x: could not save screenshot to %s\n", qPrintable(path));
            }
            QCoreApplication::quit();
        });
    }

    // Opt-in global menu export, declared after the engine so it is
    // destroyed before the window it announced.
    QPointer<QQuickWindow> windowGuard(window);
    std::unique_ptr<QObject> menuExport = QindaQt::AppShell::MenuExport::composeFirstPartyMenuExport(
        coordinator, *window, QDBusConnection::sessionBus(), [windowGuard](bool localMenuVisible) {
            if (windowGuard != nullptr) {
                windowGuard->setProperty("inWindowMenuVisible", localMenuVisible);
            }
        });

    const int result = QGuiApplication::exec();
    if (windowGuard != nullptr && !session.fullscreen()) {
        settings.setWindowSize(windowGuard->width(), windowGuard->height());
    }
    menuExport.reset();
    worker.stop();
    settings.save();
    return result;
}
