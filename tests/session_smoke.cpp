// SPDX-License-Identifier: GPL-3.0-or-later
//
// End-to-end smoke test of the emulation stack without the QML window:
// EmuSettings + EmuWorker + EmuSession driving the real Snes9x core with a
// tiny original test cartridge built below. The cartridge paints the SNES
// backdrop: red from the start, a blue ramp that advances every frame, and
// joypad-1 bits XORed into the colour (Left lights green bit 4).
//
// Runs headless: offscreen QPA, SDL's dummy audio driver, no gamepads, and a
// private XDG_CONFIG_HOME, so it never touches the desktop or the user's
// Snes9x folder.

#include "emu/emu_session.h"
#include "emu/emu_settings.h"
#include "emu/emu_worker.h"
#include "emu/frame_mailbox.h"

#include <QFile>
#include <QGuiApplication>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace QindaSnes9x::Emu;

namespace {

QByteArray buildTestCartridge()
{
    QByteArray rom(0x8000, char(0xFF));
    const auto put = [&rom](int offset, std::initializer_list<int> bytes) {
        for (const int byte : bytes) {
            rom[offset++] = char(byte);
        }
    };
    // RESET ($8000): native mode, 8-bit registers, red backdrop, screen on,
    // NMI + auto-joypad, then WAI forever.
    put(0x0000, {0x78, 0x18, 0xFB, 0xE2, 0x30, 0xA9, 0x8F, 0x8D, 0x00, 0x21, 0x9C, 0x00, 0x00,
                 0xA9, 0x00, 0x8D, 0x21, 0x21, 0xA9, 0x1F, 0x8D, 0x22, 0x21, 0xA9, 0x00, 0x8D,
                 0x22, 0x21, 0xA9, 0x0F, 0x8D, 0x00, 0x21, 0xA9, 0x81, 0x8D, 0x00, 0x42, 0xCB,
                 0x80, 0xFD});
    // NMI ($8040): wait for auto-joypad, bump the frame counter, write
    // colour 0 = (0x1F ^ JOY1L) | ((counter >> 2 & 0x7C) ^ JOY1H) << 8.
    put(0x0040, {0x48, 0xAD, 0x10, 0x42, 0xAD, 0x12, 0x42, 0x29, 0x01, 0xD0, 0xF9, 0xEE, 0x00,
                 0x00, 0xA9, 0x00, 0x8D, 0x21, 0x21, 0xAD, 0x18, 0x42, 0x49, 0x1F, 0x8D, 0x22,
                 0x21, 0xAD, 0x00, 0x00, 0x4A, 0x4A, 0x29, 0x7C, 0x4D, 0x19, 0x42, 0x8D, 0x22,
                 0x21, 0x68, 0x40});
    put(0x0080, {0x40}); // RTI for every other vector

    const QByteArray title = QByteArrayLiteral("QINDA SMOKE TEST     ");
    for (int i = 0; i < 21; ++i) {
        rom[0x7FC0 + i] = title[i];
    }
    put(0x7FD5, {0x20, 0x00, 0x05, 0x00, 0x01, 0x00, 0x00});
    for (int offset = 0x7FE0; offset < 0x8000; offset += 2) {
        put(offset, {0x80, 0x80});
    }
    put(0x7FEA, {0x40, 0x80}); // native NMI
    put(0x7FFC, {0x00, 0x80}); // emulation RESET
    put(0x7FDC, {0xFF, 0xFF, 0x00, 0x00});
    quint32 sum = 0;
    for (const char byte : rom) {
        sum += quint8(byte);
    }
    const quint16 checksum = quint16(sum);
    put(0x7FDC, {(checksum ^ 0xFFFF) & 0xFF, (checksum ^ 0xFFFF) >> 8, checksum & 0xFF, checksum >> 8});
    return rom;
}

QColor centre(const QImage &frame)
{
    return frame.isNull() ? QColor() : frame.pixelColor(frame.width() / 2, frame.height() / 2);
}

} // namespace

class SessionSmoke final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();
    void loadsRomAndRunsAtConsoleRate();
    void keyboardReachesPadOne();
    void savesAndLoadsState();
    void addsCheat();
    void fastForwardRunsFaster();
    void pauseHoldsAndFrameAdvanceSteps();
    void rewindHotkeyFollowsTheKey();
    void editsBindings();
    void closingClearsThePicture();

private:
    QTemporaryDir dir_;
    QString romPath_;
    std::unique_ptr<EmuSettings> settings_;
    std::unique_ptr<FrameMailbox> mailbox_;
    std::unique_ptr<EmuWorker> worker_;
    std::unique_ptr<EmuSession> session_;
};

void SessionSmoke::initTestCase()
{
    QVERIFY(dir_.isValid());
    romPath_ = dir_.filePath(QStringLiteral("smoke.sfc"));
    QFile rom(romPath_);
    QVERIFY(rom.open(QIODevice::WriteOnly));
    rom.write(buildTestCartridge());
    rom.close();

    settings_ = std::make_unique<EmuSettings>();
    settings_->load();
    QVERIFY(QFile::exists(settings_->configFile()));
    QVERIFY(settings_->configFile().startsWith(QString::fromLocal8Bit(qgetenv("XDG_CONFIG_HOME"))));
    mailbox_ = std::make_unique<FrameMailbox>();
    worker_ = std::make_unique<EmuWorker>(*mailbox_);
    worker_->setGamepadsEnabled(false);
    session_ = std::make_unique<EmuSession>(*settings_, *worker_, *mailbox_);
    worker_->start(settings_->config());
}

void SessionSmoke::cleanupTestCase()
{
    worker_->stop();
    session_.reset();
    worker_.reset();
}

void SessionSmoke::loadsRomAndRunsAtConsoleRate()
{
    QSignalSpy fps(session_.get(), &EmuSession::fpsChanged);
    QVERIFY(session_->openRom(romPath_));
    QVERIFY(session_->loaded());
    QCOMPARE(session_->region(), QStringLiteral("NTSC"));
    QVERIFY(session_->romTitle().startsWith(QStringLiteral("QINDA SMOKE")));
    QVERIFY(fps.wait(2500));
    QTRY_VERIFY_WITH_TIMEOUT(session_->fps() > 0, 2500);
    QTest::qWait(1100); // a full measurement window at speed
    QVERIFY2(session_->fps() > 55.0 && session_->fps() < 65.0,
             qPrintable(QStringLiteral("fps %1").arg(session_->fps())));

    const QImage frame = mailbox_->latest();
    QCOMPARE(frame.size(), QSize(256, 224));
    const QColor colour = centre(frame);
    QVERIFY2(colour.red() > 200 && colour.green() < 40, qPrintable(colour.name()));
    QVERIFY(session_->romDetails().contains(QStringLiteral("CRC32")));
}

void SessionSmoke::keyboardReachesPadOne()
{
    // Default pad 1: Left arrow -> joypad Left -> green bit 4 of the backdrop.
    QVERIFY(session_->handleKey(Qt::Key_Left, true, false));
    QTRY_VERIFY_WITH_TIMEOUT(centre(mailbox_->latest()).green() > 100, 1000);
    QVERIFY(session_->handleKey(Qt::Key_Left, false, false));
    QTRY_VERIFY_WITH_TIMEOUT(centre(mailbox_->latest()).green() < 40, 1000);
}

void SessionSmoke::savesAndLoadsState()
{
    QSignalSpy osd(session_.get(), &EmuSession::osdMessage);
    session_->selectSlot(3);
    QCOMPARE(session_->stateSlot(), 3);
    session_->saveState();
    QVERIFY(session_->slotUsed(3));
    session_->loadState();
    QStringList texts;
    for (const auto &call : osd) {
        texts << call.at(0).toString();
    }
    QVERIFY2(texts.contains(QStringLiteral("Saved state to slot 3")), qPrintable(texts.join(u'|')));
    QVERIFY2(texts.contains(QStringLiteral("Loaded state from slot 3")), qPrintable(texts.join(u'|')));

    session_->selectSlot(7);
    QVERIFY(!session_->slotUsed(7));
    osd.clear();
    session_->loadState();
    QCOMPARE(osd.constLast().at(0).toString(), QStringLiteral("Slot 7 is empty"));
}

void SessionSmoke::addsCheat()
{
    QCOMPARE(session_->addCheat(QStringLiteral("counter"), QStringLiteral("not a code")).isEmpty(), false);
    QCOMPARE(session_->addCheat(QStringLiteral("counter"), QStringLiteral("7E0000=00")), QString());
    const QVariantList cheats = session_->cheats();
    QCOMPARE(cheats.size(), 1);
    QCOMPARE(cheats.constFirst().toMap().value(QStringLiteral("enabled")).toBool(), true);
    session_->setCheatEnabled(0, false);
    QCOMPARE(session_->cheats().constFirst().toMap().value(QStringLiteral("enabled")).toBool(), false);
    session_->removeAllCheats();
    QVERIFY(session_->cheats().isEmpty());
}

void SessionSmoke::fastForwardRunsFaster()
{
    session_->toggleFastForward();
    QVERIFY(session_->fastForward());
    QTest::qWait(2200);
    QVERIFY2(session_->fps() > 150.0, qPrintable(QStringLiteral("fps %1").arg(session_->fps())));
    session_->toggleFastForward();
    QVERIFY(!session_->fastForward());
}

void SessionSmoke::pauseHoldsAndFrameAdvanceSteps()
{
    session_->setPaused(true);
    QVERIFY(!session_->running());
    QTest::qWait(150);
    QImage frame;
    quint64 serial = 0;
    mailbox_->takeIfNewer(0, frame, serial);
    QTest::qWait(300);
    quint64 later = serial;
    QVERIFY(!mailbox_->takeIfNewer(serial, frame, later));

    session_->frameAdvance();
    QTRY_VERIFY_WITH_TIMEOUT(mailbox_->takeIfNewer(serial, frame, later), 1000);
    QCOMPARE(later, serial + 1);

    session_->setPaused(false);
    QVERIFY(session_->running());
}

void SessionSmoke::rewindHotkeyFollowsTheKey()
{
    // First-run defaults bind Rewind (hold) to Backspace with a 32 MB buffer.
    QVERIFY(session_->handleKey(Qt::Key_Backspace, true, false));
    QVERIFY(session_->rewinding());
    QTest::qWait(200);
    QVERIFY(session_->handleKey(Qt::Key_Backspace, false, false));
    QVERIFY(!session_->rewinding());
}

void SessionSmoke::editsBindings()
{
    const QString q = settings_->keyBindingConfig(Qt::Key_Q);
    settings_->setPadBinding(0, 4, 1, q); // Pad 1, A, second slot
    const QVariantMap a = settings_->padBindings(0).at(4).toMap();
    QCOMPARE(a.value(QStringLiteral("name")).toString(), QStringLiteral("A"));
    const QVariantList slotList = a.value(QStringLiteral("slots")).toList();
    QCOMPARE(slotList.at(1).toMap().value(QStringLiteral("label")).toString(), QStringLiteral("Q"));
    settings_->setPadBinding(0, 4, 1, QString());
    QVERIFY(settings_->padBindings(0).at(4).toMap().value(QStringLiteral("slots")).toList()
                .at(1).toMap().value(QStringLiteral("config")).toString().isEmpty());
    QCOMPARE(settings_->keyboardHotkey(Qt::Key_Tab), int(EmuConfig::eFastForward));
}

void SessionSmoke::closingClearsThePicture()
{
    session_->closeRom();
    QVERIFY(!session_->loaded());
    QVERIFY(mailbox_->latest().isNull());
}

int main(int argc, char **argv)
{
    // Headless and private, whatever the caller's environment.
    QTemporaryDir config;
    qputenv("QT_QPA_PLATFORM", "offscreen");
    qputenv("SDL_AUDIODRIVER", "dummy");
    qputenv("XDG_CONFIG_HOME", config.path().toLocal8Bit());
    QGuiApplication application(argc, argv);
    SessionSmoke test;
    return QTest::qExec(&test, argc, argv);
}

#include "session_smoke.moc"
