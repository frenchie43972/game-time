#include "core/LibretroCore.h"

#include <QTemporaryDir>
#include <QtTest>

namespace {

// Records what the core sends and supplies scripted input.
struct FakeFrontend : gt::CoreFrontend {
    int frames = 0;
    unsigned width = 0;
    unsigned height = 0;
    retro_pixel_format format = RETRO_PIXEL_FORMAT_UNKNOWN;
    uint32_t firstPixel = 0;
    size_t audioFrames = 0;
    uint16_t buttons = 0;

    void videoFrame(const void *data, unsigned w, unsigned h, size_t, retro_pixel_format f) override
    {
        ++frames;
        width = w;
        height = h;
        format = f;
        firstPixel = *static_cast<const uint32_t *>(data);
    }
    size_t audioBatch(const int16_t *, size_t n) override
    {
        audioFrames += n;
        return n;
    }
    void inputPoll() override {}
    int16_t inputState(unsigned port, unsigned device, unsigned, unsigned id) override
    {
        return port == 0 && device == RETRO_DEVICE_JOYPAD && ((buttons >> id) & 1u);
    }
};

} // namespace

class TestLibretroCore : public QObject {
    Q_OBJECT

    QTemporaryDir m_tmp;
    QString m_rom;

    bool startGame(gt::LibretroCore &core, FakeFrontend &frontend)
    {
        return core.load(QStringLiteral(DUMMY_CORE_PATH))
               && core.initialize(&frontend, m_tmp.path(), m_tmp.path())
               && core.loadGame(m_rom);
    }

private slots:
    void initTestCase()
    {
        QVERIFY(m_tmp.isValid());
        m_rom = m_tmp.filePath(QStringLiteral("game.nes"));
        QFile f(m_rom);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("not really a game");
    }

    // --- Loading ---

    void loadsValidCoreAndReadsInfo()
    {
        gt::LibretroCore core;
        QVERIFY2(core.load(QStringLiteral(DUMMY_CORE_PATH)), qPrintable(core.errorString()));
        QVERIFY(core.isLoaded());

        const gt::CoreInfo &info = core.info();
        QCOMPARE(info.name, QStringLiteral("Dummy Core"));
        QCOMPARE(info.version, QStringLiteral("1.2.3"));
        QCOMPARE(info.extensions, (QStringList{"nes", "fds", "unf"})); // lower-cased
        QVERIFY(info.needFullPath);
        QVERIFY(!info.blockExtract);
        QCOMPARE(info.apiVersion, unsigned(RETRO_API_VERSION));
    }

    void unloadClearsState()
    {
        gt::LibretroCore core;
        QVERIFY(core.load(QStringLiteral(DUMMY_CORE_PATH)));
        core.unload();
        QVERIFY(!core.isLoaded());
        QVERIFY(core.info().name.isEmpty());
    }

    void reloadingWorks()
    {
        gt::LibretroCore core;
        QVERIFY(core.load(QStringLiteral(DUMMY_CORE_PATH)));
        QVERIFY(core.load(QStringLiteral(DUMMY_CORE_PATH)));
        QCOMPARE(core.info().name, QStringLiteral("Dummy Core"));
    }

    void rejectsMissingFile()
    {
        gt::LibretroCore core;
        QVERIFY(!core.load(QStringLiteral("does_not_exist_libretro.dll")));
        QVERIFY(!core.isLoaded());
        QVERIFY(core.errorString().contains(QStringLiteral("not found")));
    }

    void rejectsCoreMissingEntryPoints()
    {
        gt::LibretroCore core;
        QVERIFY(!core.load(QStringLiteral(INCOMPLETE_CORE_PATH)));
        QVERIFY(!core.isLoaded());
        QVERIFY2(core.errorString().contains(QStringLiteral("retro_run")), qPrintable(core.errorString()));
    }

    void rejectsNonCoreDll()
    {
        // A real DLL that isn't a libretro core.
        gt::LibretroCore core;
        QVERIFY(!core.load(QStringLiteral("C:/Windows/System32/version.dll")));
        QVERIFY(core.errorString().contains(QStringLiteral("Not a valid libretro core")));
    }

    // --- Running a game ---

    void loadsGameAndReportsAvInfo()
    {
        gt::LibretroCore core;
        FakeFrontend fe;
        QVERIFY2(startGame(core, fe), qPrintable(core.errorString()));
        QVERIFY(core.isGameLoaded());
        QCOMPARE(core.pixelFormat(), RETRO_PIXEL_FORMAT_XRGB8888);
        QCOMPARE(core.avInfo().timing.fps, 60.0);
        QCOMPARE(core.avInfo().timing.sample_rate, 48000.0);
        QCOMPARE(core.avInfo().geometry.aspect_ratio, 2.0f);
    }

    void rejectsMissingGameFile()
    {
        gt::LibretroCore core;
        FakeFrontend fe;
        QVERIFY(core.load(QStringLiteral(DUMMY_CORE_PATH)));
        QVERIFY(core.initialize(&fe, m_tmp.path(), m_tmp.path()));
        QVERIFY(!core.loadGame(m_tmp.filePath(QStringLiteral("missing.nes"))));
        QVERIFY(core.errorString().contains(QStringLiteral("not found")));
        QVERIFY(!core.isLoaded());
    }

    void runDeliversVideoAndAudio()
    {
        gt::LibretroCore core;
        FakeFrontend fe;
        QVERIFY(startGame(core, fe));
        for (int i = 0; i < 3; ++i)
            core.run();
        QCOMPARE(fe.frames, 3);
        QCOMPARE(fe.width, 4u);
        QCOMPARE(fe.height, 2u);
        QCOMPARE(fe.format, RETRO_PIXEL_FORMAT_XRGB8888);
        QCOMPARE(fe.firstPixel, 3u);
        QCOMPARE(fe.audioFrames, size_t(3 * 800));
    }

    void inputReachesCore()
    {
        gt::LibretroCore core;
        FakeFrontend fe;
        QVERIFY(startGame(core, fe));
        fe.buttons = 1u << RETRO_DEVICE_ID_JOYPAD_B;
        core.run();
        QCOMPARE(fe.firstPixel, 0x00ff00u);
    }

    void saveStateRoundTrip()
    {
        gt::LibretroCore core;
        FakeFrontend fe;
        QVERIFY(startGame(core, fe));
        for (int i = 0; i < 5; ++i)
            core.run();
        const QByteArray state = core.serialize();
        QCOMPARE(state.size(), 8);
        for (int i = 0; i < 3; ++i)
            core.run();
        QCOMPARE(fe.firstPixel, 8u);
        QVERIFY(core.unserialize(state));
        core.run();
        QCOMPARE(fe.firstPixel, 6u); // continued from frame 5
    }

    void resetRestartsGame()
    {
        gt::LibretroCore core;
        FakeFrontend fe;
        QVERIFY(startGame(core, fe));
        for (int i = 0; i < 4; ++i)
            core.run();
        core.reset();
        core.run();
        QCOMPARE(fe.firstPixel, 1u);
    }

    void exposesSaveRam()
    {
        gt::LibretroCore core;
        FakeFrontend fe;
        QVERIFY(startGame(core, fe));
        QCOMPARE(core.memorySize(RETRO_MEMORY_SAVE_RAM), size_t(16));
        QVERIFY(core.memoryData(RETRO_MEMORY_SAVE_RAM) != nullptr);
        QCOMPARE(core.memorySize(RETRO_MEMORY_SYSTEM_RAM), size_t(64));
        QCOMPARE(core.memorySize(RETRO_MEMORY_VIDEO_RAM), size_t(0));
    }

    void coreOptionsGetDefaults()
    {
        gt::LibretroCore core;
        FakeFrontend fe;
        QVERIFY(startGame(core, fe));
        QCOMPARE(core.variable("dummy_speed"), QByteArray("normal"));
    }
};

QTEST_GUILESS_MAIN(TestLibretroCore)
#include "tst_libretrocore.moc"
