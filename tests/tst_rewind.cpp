// Rewind: the delta ring buffer, and rewinding a running session (dummy core).
#include "core/EmulationSession.h"
#include "core/Paths.h"
#include "core/Rewind.h"

#include <QRandomGenerator>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

using gt::RewindBuffer;

namespace {

uint32_t framePixel(gt::EmulationSession &session)
{
    const QImage frame = session.currentFrame();
    return frame.isNull() ? 0xdeadbeef : (frame.pixel(0, 0) & 0xffu); // dummy core: frame counter
}

// A fake "console memory": mostly constant, a few bytes change each frame.
QList<QByteArray> makeStates(int count, int size)
{
    QRandomGenerator rng(1234);
    QByteArray s(size, Qt::Uninitialized);
    for (char &c : s)
        c = char(rng.bounded(256));
    QList<QByteArray> states;
    for (int i = 0; i < count; ++i) {
        for (int k = 0; k < 6; ++k)
            s[rng.bounded(size)] = char(rng.bounded(256));
        s[0] = char(i); // like a frame counter
        states << s;
        states.last().detach();
    }
    return states;
}

} // namespace

class TestRewind : public QObject {
    Q_OBJECT

    QTemporaryDir m_data;
    QString m_rom;

private slots:
    void initTestCase()
    {
        QVERIFY(m_data.isValid());
        gt::paths::setDataRoot(m_data.path());
        m_rom = m_data.filePath(QStringLiteral("Rewind Test.nes"));
        QFile f(m_rom);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("rom");
    }

    void deltaRoundTrip()
    {
        const QList<QByteArray> s = makeStates(2, 4096);
        const QByteArray delta = RewindBuffer::encodeDelta(s[0], s[1]);
        QVERIFY(delta.size() < 200); // a handful of changed bytes, not the whole state
        QByteArray x = s[1];
        RewindBuffer::applyDelta(x, delta);
        QCOMPARE(x, s[0]);
        RewindBuffer::applyDelta(x, delta); // XOR: applying twice goes forward again
        QCOMPARE(x, s[1]);

        // Identical states need no records at all.
        QVERIFY(RewindBuffer::encodeDelta(s[0], s[0]).isEmpty());

        // Long runs of changes and changes at the very end.
        QByteArray a(1000, 'a'), b = a;
        for (int i = 100; i < 600; ++i)
            b[i] = 'b';
        b[999] = 'z';
        QByteArray y = b;
        RewindBuffer::applyDelta(y, RewindBuffer::encodeDelta(a, b));
        QCOMPARE(y, a);
    }

    void stepsBackInOrder()
    {
        const QList<QByteArray> states = makeStates(50, 8192);
        RewindBuffer buffer(1000, 64u << 20);
        for (const QByteArray &s : states)
            buffer.push(s);
        QCOMPARE(buffer.count(), size_t(49));
        QCOMPARE(buffer.newest(), states.last());
        QVERIFY(buffer.memoryUsed() < size_t(8192 * 3)); // deltas are tiny next to 50 full states

        QByteArray out;
        for (int i = 48; i >= 0; --i) {
            QVERIFY(buffer.pop(out));
            QCOMPARE(out, states[i]);
        }
        QVERIFY(!buffer.pop(out)); // used up
        QCOMPARE(buffer.newest(), states.first());

        // Pushing after rewinding continues from where we are.
        buffer.push(states[10]);
        QVERIFY(buffer.pop(out));
        QCOMPARE(out, states.first());
    }

    void dropsOldestWhenFull()
    {
        const QList<QByteArray> states = makeStates(30, 2048);
        RewindBuffer buffer(10, 64u << 20);
        for (const QByteArray &s : states)
            buffer.push(s);
        QCOMPARE(buffer.count(), size_t(10));
        QByteArray out;
        int steps = 0;
        while (buffer.pop(out))
            ++steps;
        QCOMPARE(steps, 10);
        QCOMPARE(out, states[29 - 10]);

        // Byte limit.
        RewindBuffer small(1000, 2048 + 300);
        for (const QByteArray &s : states)
            small.push(s);
        QVERIFY(small.memoryUsed() <= 2048 + 300);
        QVERIFY(small.count() > 0 && small.count() < 29);
    }

    void sizeChangeStartsOver()
    {
        RewindBuffer buffer;
        buffer.push(QByteArray(100, 'a'));
        buffer.push(QByteArray(100, 'b'));
        QCOMPARE(buffer.count(), size_t(1));
        buffer.push(QByteArray(120, 'c')); // a different core state layout
        QCOMPARE(buffer.count(), size_t(0));
        QCOMPARE(buffer.newest(), QByteArray(120, 'c'));
        buffer.push(QByteArray());           // ignored
        QCOMPARE(buffer.newest().size(), 120);
    }

    void sessionRewinds()
    {
        gt::EmulationSession session;
        QSignalSpy started(&session, &gt::EmulationSession::started);
        session.setRewind(true, 10);
        session.start(QStringLiteral(DUMMY_CORE_PATH), m_rom, nullptr);
        QVERIFY(started.wait(5000));

        QTRY_VERIFY_WITH_TIMEOUT(framePixel(session) > 60 && framePixel(session) < 200, 3000);
        const uint32_t before = framePixel(session);

        session.setRewinding(true);
        QVERIFY(session.isRewinding());
        QTest::qWait(300);
        const uint32_t during = framePixel(session);
        QVERIFY2(during < before, qPrintable(QStringLiteral("%1 -> %2").arg(before).arg(during)));
        QTest::qWait(150);
        QVERIFY(framePixel(session) < during); // still going back

        // Held long enough, it stops at the oldest state instead of going further.
        QTRY_VERIFY_WITH_TIMEOUT(framePixel(session) <= 3, 4000);
        QTest::qWait(100);
        QVERIFY(framePixel(session) <= 3);

        session.setRewinding(false);
        QTRY_VERIFY_WITH_TIMEOUT(framePixel(session) > 20, 2000); // plays forward again
        session.stop();
    }

    // Optional: a real core and game, e.g.
    //   GAMETIME_TEST_CORE=cores\mesen_libretro.dll GAMETIME_TEST_ROM=zelda.nes
    // Rewinding must give back exactly the frames the game showed before.
    void realCoreRewindsExactly()
    {
        const QString corePath = qEnvironmentVariable("GAMETIME_TEST_CORE");
        const QString romPath = qEnvironmentVariable("GAMETIME_TEST_ROM");
        if (corePath.isEmpty() || romPath.isEmpty())
            QSKIP("Set GAMETIME_TEST_CORE and GAMETIME_TEST_ROM to run against a real core");

        struct Frontend : gt::CoreFrontend {
            size_t lastHash = 0;
            void videoFrame(const void *data, unsigned w, unsigned h, size_t pitch, retro_pixel_format) override
            {
                if (data)
                    lastHash = qHashBits(data, pitch * h) ^ (size_t(w) << 16);
            }
            size_t audioBatch(const int16_t *, size_t n) override { return n; }
            void inputPoll() override {}
            int16_t inputState(unsigned, unsigned, unsigned, unsigned) override { return 0; }
        } frontend;

        gt::LibretroCore core;
        QVERIFY2(core.load(corePath), qPrintable(core.errorString()));
        QVERIFY(core.initialize(&frontend, m_data.path(), m_data.path()));
        QVERIFY2(core.loadGame(romPath), qPrintable(core.errorString()));

        gt::Rewinder rewinder;
        rewinder.configure(core, true, 10, core.avInfo().timing.fps);
        QVERIFY2(rewinder.available(), qPrintable(rewinder.unavailableReason()));
        const int interval = rewinder.interval();

        QElapsedTimer timer;
        timer.start();
        QList<size_t> hashes; // hashes[i]: picture of frame i
        for (int i = 0; i < 600; ++i) {
            core.run();
            hashes << frontend.lastHash;
            rewinder.frameDone(core);
        }
        const qint64 ms = timer.elapsed();
        qInfo("state %lld bytes, interval %d, buffer %zu KB for %zu states, 600 frames in %lld ms",
              qlonglong(core.serialize().size()), interval, rewinder.buffer().memoryUsed() / 1024,
              rewinder.buffer().count(), ms);

        // Step back k captures, run one frame: that's the picture of frame (599 - k*interval + 1).
        int checked = 0;
        for (int k = 1; k <= 120; ++k) {
            QVERIFY(rewinder.stepBack(core));
            core.run();
            const int expected = 599 - k * interval + 1;
            if (expected < 0)
                break;
            QCOMPARE(frontend.lastHash, hashes[expected]);
            ++checked;
        }
        QVERIFY(checked > 50);
    }

    void rewindOffSaysSo()
    {
        gt::EmulationSession session;
        QSignalSpy started(&session, &gt::EmulationSession::started);
        QSignalSpy messages(&session, &gt::EmulationSession::message);
        session.setRewind(false, 10);
        session.start(QStringLiteral(DUMMY_CORE_PATH), m_rom, nullptr);
        QVERIFY(started.wait(5000));
        QTRY_VERIFY_WITH_TIMEOUT(framePixel(session) > 10 && framePixel(session) < 200, 2000);
        const uint32_t before = framePixel(session);

        session.setRewinding(true);
        QVERIFY(messages.wait(2000));
        QCOMPARE(messages.last().at(0).toString(), QStringLiteral("Rewind is turned off"));
        QTest::qWait(100);
        QVERIFY(framePixel(session) > before); // the game keeps running forwards
        session.setRewinding(false);

        // Turning it on while playing takes effect without a restart.
        session.setRewind(true, 10);
        QTest::qWait(400);
        const uint32_t now = framePixel(session);
        session.setRewinding(true);
        QTRY_VERIFY_WITH_TIMEOUT(framePixel(session) < now, 2000);
        session.stop();
    }
};

QTEST_MAIN(TestRewind)
#include "tst_rewind.moc"
