#include "core/EmulationSession.h"
#include "core/Paths.h"

#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include <atomic>

namespace {

struct FakeAudio : gt::AudioSink {
    std::atomic<double> openedRate{0};
    std::atomic<size_t> frames{0};
    std::atomic<bool> closed{false};

    bool open(double rate) override { openedRate = rate; return true; }
    void close() override { closed = true; }
    void push(const int16_t *, size_t n) override { frames += n; }
    void clear() override {}
    void setPaused(bool) override {}
};

// takeFrame() consumes the frame, so it can't go inside QTRY_VERIFY (which
// re-evaluates the expression after it succeeds).
bool waitForFrame(gt::EmulationSession &session, QImage &frame, quint64 &serial, int timeoutMs = 2000)
{
    QElapsedTimer timer;
    timer.start();
    while (timer.elapsed() < timeoutMs) {
        if (session.takeFrame(frame, serial))
            return true;
        QTest::qWait(5);
    }
    return false;
}

uint32_t firstPixel(gt::EmulationSession &session)
{
    const QImage frame = session.currentFrame();
    return frame.isNull() ? 0xdeadbeef : (frame.pixel(0, 0) & 0xffffffu);
}

} // namespace

class TestEmulationSession : public QObject {
    Q_OBJECT

    QTemporaryDir m_data;
    QString m_rom;

private slots:
    void initTestCase()
    {
        QVERIFY(m_data.isValid());
        gt::paths::setDataRoot(m_data.path());
        m_rom = m_data.filePath(QStringLiteral("Test Game.nes"));
        QFile f(m_rom);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("rom");
    }

    void runsAndProducesFrames()
    {
        gt::EmulationSession session;
        FakeAudio audio;
        QSignalSpy started(&session, &gt::EmulationSession::started);
        session.start(QStringLiteral(DUMMY_CORE_PATH), m_rom, &audio);
        QVERIFY(started.wait(5000));

        QVERIFY(session.isRunning());
        QCOMPARE(session.coreName(), QStringLiteral("Dummy Core"));
        QCOMPARE(session.gameName(), QStringLiteral("Test Game"));
        QCOMPARE(session.aspectRatio(), 2.0);
        QCOMPARE(audio.openedRate.load(), 48000.0);

        QImage frame;
        quint64 serial = 0;
        QVERIFY(waitForFrame(session, frame, serial));
        QCOMPARE(frame.size(), QSize(4, 2));
        QVERIFY(serial > 0);
        QTRY_VERIFY_WITH_TIMEOUT(audio.frames.load() > 0, 2000);

        session.stop();
        QVERIFY(!session.isRunning());
        QVERIFY(audio.closed.load());
    }

    void inputChangesPicture()
    {
        gt::EmulationSession session;
        QSignalSpy started(&session, &gt::EmulationSession::started);
        session.start(QStringLiteral(DUMMY_CORE_PATH), m_rom, nullptr);
        QVERIFY(started.wait(5000));

        session.input().setButton(0, RETRO_DEVICE_ID_JOYPAD_B, true);
        QTRY_COMPARE_WITH_TIMEOUT(firstPixel(session), 0x00ff00u, 2000);
        session.input().setButton(0, RETRO_DEVICE_ID_JOYPAD_B, false);
        QTRY_VERIFY_WITH_TIMEOUT(firstPixel(session) != 0x00ff00u, 2000);
    }

    void saveAndLoadState()
    {
        gt::EmulationSession session;
        QSignalSpy started(&session, &gt::EmulationSession::started);
        QSignalSpy messages(&session, &gt::EmulationSession::message);
        session.start(QStringLiteral(DUMMY_CORE_PATH), m_rom, nullptr);
        QVERIFY(started.wait(5000));
        QTRY_VERIFY_WITH_TIMEOUT(!session.currentFrame().isNull(), 2000);

        session.saveState(3);
        QVERIFY(messages.wait(2000));
        QCOMPARE(messages.last().at(0).toString(), QStringLiteral("Saved state 3"));
        QVERIFY(QFile::exists(session.statePath(3)));
        QVERIFY(QFile::exists(session.statePath(3) + QStringLiteral(".png")));
        QVERIFY(session.statePath(3).contains(QStringLiteral("/states/Dummy Core/Test Game.state3")));

        session.loadState(3);
        QVERIFY(messages.wait(2000));
        QCOMPARE(messages.last().at(0).toString(), QStringLiteral("Loaded state 3"));

        session.loadState(7);
        QVERIFY(messages.wait(2000));
        QCOMPARE(messages.last().at(0).toString(), QStringLiteral("State 7 is empty"));
    }

    void pauseStopsFrames()
    {
        gt::EmulationSession session;
        QSignalSpy started(&session, &gt::EmulationSession::started);
        session.start(QStringLiteral(DUMMY_CORE_PATH), m_rom, nullptr);
        QVERIFY(started.wait(5000));
        QTRY_VERIFY_WITH_TIMEOUT(!session.currentFrame().isNull(), 2000);

        session.setPaused(true);
        QTest::qWait(100); // let the current frame finish
        QImage frame;
        quint64 serial = 0;
        session.takeFrame(frame, serial);
        QTest::qWait(150);
        QVERIFY(!session.takeFrame(frame, serial)); // nothing new while paused

        session.setPaused(false);
        QVERIFY(waitForFrame(session, frame, serial));
    }

    void writesBatterySaveOnStop()
    {
        gt::EmulationSession session;
        QSignalSpy started(&session, &gt::EmulationSession::started);
        session.start(QStringLiteral(DUMMY_CORE_PATH), m_rom, nullptr);
        QVERIFY(started.wait(5000));
        QTRY_VERIFY_WITH_TIMEOUT(!session.currentFrame().isNull(), 2000);
        const QString srm = session.sramPath();
        session.stop();

        QFile f(srm);
        QVERIFY2(f.open(QIODevice::ReadOnly), qPrintable(srm));
        QCOMPARE(f.size(), 16);
    }

    void reportsLoadFailure()
    {
        gt::EmulationSession session;
        QSignalSpy failed(&session, &gt::EmulationSession::failed);
        session.start(QStringLiteral(DUMMY_CORE_PATH), m_data.filePath(QStringLiteral("nope.nes")), nullptr);
        QVERIFY(failed.wait(5000));
        QVERIFY(failed.first().at(0).toString().contains(QStringLiteral("not found")));
        QVERIFY(!session.isRunning());
    }
};

QTEST_GUILESS_MAIN(TestEmulationSession)
#include "tst_emulationsession.moc"
