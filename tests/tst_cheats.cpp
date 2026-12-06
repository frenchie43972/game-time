#include "cheats/Cheat.h"
#include "cheats/CheatLibrary.h"
#include "cheats/CheatRuntime.h"
#include "cheats/CheatStore.h"
#include "cheats/ChtFile.h"
#include "cheats/MemorySearch.h"
#include "core/EmulationSession.h"
#include "core/Paths.h"

#include <QFile>
#include <QLibrary>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include <atomic>
#include <mutex>

namespace {

// Reads the dummy core's log of retro_cheat_set calls. The session already
// loaded the DLL, so this gets the same module and its state.
QString dummyCheatLog()
{
    QLibrary lib(QStringLiteral(DUMMY_CORE_PATH));
    using LogFn = const char *(*)();
    const auto fn = reinterpret_cast<LogFn>(lib.resolve("dummy_cheat_log"));
    return fn ? QString::fromUtf8(fn()) : QStringLiteral("<no dummy_cheat_log>");
}

// Runs on the emulation thread and waits for the result.
QByteArray systemRam(gt::EmulationSession &session)
{
    std::mutex mutex;
    QByteArray ram;
    std::atomic<bool> done{false};
    session.runOnCore([&](gt::LibretroCore &core) {
        std::lock_guard lock(mutex);
        ram = gt::readSystemRam(core);
        done = true;
    });
    QElapsedTimer timer;
    timer.start();
    while (!done && timer.elapsed() < 2000)
        QTest::qWait(5);
    std::lock_guard lock(mutex);
    return ram;
}

QByteArray bytes(std::initializer_list<int> values)
{
    QByteArray out;
    for (int v : values)
        out.append(char(uint8_t(v)));
    return out;
}

} // namespace

class TestCheats : public QObject {
    Q_OBJECT

    QTemporaryDir m_data;

private slots:
    void initTestCase()
    {
        QVERIFY(m_data.isValid());
        gt::paths::setDataRoot(m_data.path());
    }

    // --- Codes -----------------------------------------------------------------

    void splitsCodes()
    {
        QCOMPARE(gt::codeParts(QStringLiteral(" SXIOPO + APZLGG\nRAM:00A5=03\r\n\n")),
                 (QStringList{"SXIOPO", "APZLGG", "RAM:00A5=03"}));
        // Spaces inside a code (PS1 GameShark) and dashes (Genesis Game Genie) are kept.
        QCOMPARE(gt::normalizeCode(QStringLiteral("8009C6E4 0FFF\nRFAA-A6VR")),
                 QStringLiteral("8009C6E4 0FFF+RFAA-A6VR"));
        QCOMPARE(gt::normalizeCode(QStringLiteral(" + \n ")), QString());
        // libretro's PS1 files join address and value with '+': each pair stays one line.
        QCOMPARE(gt::codeParts(QStringLiteral("80012808+967F+8001280A+0098")),
                 (QStringList{"80012808 967F", "8001280A 0098"}));
        QCOMPARE(gt::codeParts(QStringLiteral("8009C6E4 0FFF+D012C008+000F")),
                 (QStringList{"8009C6E4 0FFF", "D012C008 000F"}));
    }

    void flagsCodesForOtherSystems()
    {
        // A GameShark line typed into an NES game: explain what NES games use.
        const QString nes = gt::codeFormatProblem(QStringLiteral("8111A7C4 03E7+8133F1DE 03E7"), "nes", "NES");
        QVERIFY(nes.contains("GameShark"));
        QVERIFY(nes.contains("Game Genie"));
        QVERIFY(gt::codeFormatProblem(QStringLiteral("8111A7C4 03E7"), "n64", "N64").isEmpty());
        QVERIFY(gt::codeFormatProblem(QStringLiteral("80012808+967F"), "psx", "PS1").isEmpty());
        QVERIFY(gt::codeFormatProblem(QStringLiteral("SZVXASVK"), "nes", "NES").isEmpty());
        QVERIFY(gt::codeFormatProblem(QStringLiteral("RAM:066D=FF"), "nes", "NES").isEmpty());
        QVERIFY(gt::codeFormatProblem(QStringLiteral("ATBT-AA4G+FFFE10:0009"), "genesis", "Genesis").isEmpty());
        QVERIFY(gt::codeFormatProblem(QStringLiteral("7E0DBF09"), "snes", "SNES").isEmpty());
    }

    void parsesRamWrites()
    {
        const auto a = gt::parseRamWrite(QStringLiteral("RAM:00A5=03"));
        QVERIFY(a);
        QCOMPARE(*a, (gt::RamWrite{0xA5, 3, 1}));
        const auto b = gt::parseRamWrite(QStringLiteral("ram : 0x1F80 = 03e7"));
        QVERIFY(b);
        QCOMPARE(*b, (gt::RamWrite{0x1F80, 0x3E7, 2}));
        QVERIFY(!gt::parseRamWrite(QStringLiteral("RAM:00A5=3")));   // 1 digit: ambiguous width
        QVERIFY(!gt::parseRamWrite(QStringLiteral("RAM:00A5=123"))); // 3 digits
        QVERIFY(!gt::parseRamWrite(QStringLiteral("SXIOPO")));
        QCOMPARE(gt::formatRamWrite({0xA5, 3, 1}), QStringLiteral("RAM:00A5=03"));
        QCOMPARE(gt::formatRamWrite({0x12345, 0x3E7, 2}), QStringLiteral("RAM:12345=03E7"));
    }

    void plansOnlyEnabledCheats()
    {
        const QList<gt::Cheat> cheats = {
            {"Lives", "SXIOPO+APZLGG", true},
            {"Off", "AAAAAA", false},
            {"Hold", "RAM:0010=09+GOSSIP", true},
        };
        const gt::CheatPlan plan = gt::planCheats(cheats);
        QCOMPARE(plan.coreCodes, (QList<QByteArray>{"SXIOPO", "APZLGG", "GOSSIP"}));
        // GameShark lines of one cheat stay together (a slide line acts on the next).
        const gt::CheatPlan gs = gt::planCheats({{"All HP", "50001F70+0000+8001040C+03E7", true}, {"Gold", "80012808 967F", true}});
        QCOMPARE(gs.coreCodes, (QList<QByteArray>{"50001F70 0000+8001040C 03E7", "80012808 967F"}));
        QCOMPARE(plan.ramWrites, (QList<gt::RamWrite>{{0x10, 9, 1}}));
    }

    void ramWritesStayInBounds()
    {
        uint8_t ram[4] = {0, 0, 0, 0};
        gt::applyRamWrites({{1, 0x1234, 2}, {3, 0xAAAA, 2}, {9, 1, 1}, {3, 7, 1}}, ram, sizeof(ram));
        QCOMPARE(ram[1], uint8_t(0x34)); // little-endian
        QCOMPARE(ram[2], uint8_t(0x12));
        QCOMPARE(ram[3], uint8_t(7));    // the 16-bit write at 3 didn't fit and was skipped
    }

    // --- .cht files --------------------------------------------------------------

    void parsesChtFiles()
    {
        const QString text = QStringLiteral(
            "cheats = 3\n"
            "\n"
            "cheat0_desc = \"Infinite Lives\"\n"
            "cheat0_code = \"SZKGVLVG+AAKGNLAZ\"\n"
            "cheat0_enable = false\n"
            "\r\n"
            "cheat1_desc = \"Start on world 8\"\n"
            "cheat1_code = \"7E0DBE:07\"\n"
            "cheat1_enable = true\n"
            "cheat2_desc = \"RetroArch memory cheat\"\n"
            "cheat2_code = \"\"\n"
            "cheat2_handler = \"1\"\n"
            "cheat3_code = \"GZSUXUSE\"\n"); // past the declared count, no description
        const QList<gt::Cheat> cheats = gt::parseCht(text);
        QCOMPARE(cheats.size(), 3);
        QCOMPARE(cheats[0], (gt::Cheat{"Infinite Lives", "SZKGVLVG+AAKGNLAZ", false}));
        QCOMPARE(cheats[1], (gt::Cheat{"Start on world 8", "7E0DBE:07", true}));
        QCOMPARE(cheats[2], (gt::Cheat{"Cheat 4", "GZSUXUSE", false}));
    }

    void readsChtFromDisk()
    {
        const QString path = m_data.filePath(QStringLiteral("game.cht"));
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("cheats = 1\ncheat0_desc = \"Max money\"\ncheat0_code = \"8009C6E4 0FFF\"\ncheat0_enable = false\n");
        f.close();
        QString error;
        const auto cheats = gt::readChtFile(path, &error);
        QVERIFY(error.isEmpty());
        QCOMPARE(cheats.size(), 1);
        QCOMPARE(cheats[0].code, QStringLiteral("8009C6E4 0FFF"));

        gt::readChtFile(m_data.filePath(QStringLiteral("missing.cht")), &error);
        QVERIFY(!error.isEmpty());
    }

    // --- Storage -------------------------------------------------------------------

    void findsCheatFilesInLibrary()
    {
        using namespace gt::cheatlibrary;
        QCOMPARE(titleKey(QStringLiteral("Legend of Zelda, The - Ocarina of Time (USA) (Rev 2)")),
                 QStringLiteral("legendofzeldaocarinaoftime"));
        QCOMPARE(titleKey(QStringLiteral("Legend of Zelda The - Ocarina of Time (U) (V1.2)")),
                 QStringLiteral("legendofzeldaocarinaoftime"));
        QCOMPARE(regionOf(QStringLiteral("Zelda (U) [!]")), QStringLiteral("USA"));
        QCOMPARE(regionOf(QStringLiteral("Zelda (Europe) (En,Fr,De)")), QStringLiteral("Europe"));
        QCOMPARE(regionOf(QStringLiteral("Zelda")), QString());

        QTemporaryDir dir;
        const QString sys = QStringLiteral("Nintendo - Nintendo 64");
        for (const char *name : {"Super Mario 64 (USA).cht", "Super Mario 64 (Japan).cht", "Super Mario 64 (Europe) (Beta).cht",
                                 "Legend of Zelda, The - Majora's Mask (Europe).cht",
                                 "Legend of Zelda, The - Majora's Mask (USA).cht", "Wave Race 64 (Japan).cht"}) {
            QFile f(dir.filePath(sys + "/" + name));
            QDir().mkpath(QFileInfo(f).absolutePath());
            QVERIFY(f.open(QIODevice::WriteOnly));
        }
        const auto found = [&](const QString &db, const QString &file) {
            return QFileInfo(findChtFile(dir.path(), sys, db, file)).completeBaseName();
        };
        // Exact database name.
        QCOMPARE(found("Super Mario 64 (Japan)", "x"), QStringLiteral("Super Mario 64 (Japan)"));
        // Loose: unknown database name, file named differently; USA preferred, betas avoided.
        QCOMPARE(found("", "Super_Mario_64"), QStringLiteral("Super Mario 64 (USA)")); // archive-style names
        QCOMPARE(found("", "Super Mario 64"), QStringLiteral("Super Mario 64 (USA)"));
        QCOMPARE(found("", "Legend of Zelda 2, The - Majora's Mask"), QString());
        QCOMPARE(found("", "Legend of Zelda, The - Majora's Mask (E) [!]"),
                 QStringLiteral("Legend of Zelda, The - Majora's Mask (Europe)"));
        QCOMPARE(found("Wave Race 64 (USA) (Rev 1)", ""), QStringLiteral("Wave Race 64 (Japan)")); // only one there
        QCOMPARE(found("Unknown (USA)", ""), QString());
        QCOMPARE(findChtFile(dir.path(), QString(), "Super Mario 64 (USA)", ""), QString());

        // Alternate titles: " _ " stands for a "/" in the cheat file's name.
        QCOMPARE(titleKeys(QStringLiteral("Bare Knuckle - Ikari no Tekken _ Streets of Rage (World)")),
                 (QStringList{"bareknuckleikarinotekkenstreetsofrage", "bareknuckleikarinotekken", "streetsofrage"}));
        const QString gen = QStringLiteral("Sega - Mega Drive - Genesis");
        for (const char *name : {"Bare Knuckle - Ikari no Tekken _ Streets of Rage (World).cht", "Streets of Rage 2 (USA).cht",
                                 "John Madden Football '93 (USA, Europe).cht"}) {
            QFile f(dir.filePath(gen + "/" + name));
            QDir().mkpath(QFileInfo(f).absolutePath());
            QVERIFY(f.open(QIODevice::WriteOnly));
        }
        QCOMPARE(QFileInfo(findChtFile(dir.path(), gen, "Streets of Rage (World) (En,Ja) (Rev A)", "")).completeBaseName(),
                 QStringLiteral("Bare Knuckle - Ikari no Tekken _ Streets of Rage (World)"));
        // The file name is tried when the database name doesn't match.
        QCOMPARE(QFileInfo(findChtFile(dir.path(), gen, "Madden NFL '93 (USA)", "John Madden Football '93 (UE) [!]"))
                     .completeBaseName(),
                 QStringLiteral("John Madden Football '93 (USA, Europe)"));
    }

    void storesCheatsPerGame()
    {
        const QString path = gt::cheatstore::pathFor(QStringLiteral("Mesen"), QStringLiteral("Super Game (USA)"));
        QCOMPARE(path, m_data.path() + QStringLiteral("/cheats/Mesen/Super Game (USA).json"));
        QVERIFY(gt::cheatstore::load(path).isEmpty());

        const QList<gt::Cheat> cheats = {{"Lives", "SXIOPO", true}, {"Ünïcode", "RAM:00A5=03", false}};
        QVERIFY(gt::cheatstore::save(path, cheats));
        QCOMPARE(gt::cheatstore::load(path), cheats);

        QVERIFY(gt::cheatstore::save(path, {}));
        QVERIFY(!QFile::exists(path));
    }

    // --- Memory search ---------------------------------------------------------------

    void searchNarrowsByComparison()
    {
        gt::MemorySearch search;
        search.start(bytes({5, 3, 9, 9}), 1);
        QVERIFY(search.isActive());
        QCOMPARE(search.count(), size_t(4));

        search.filter(bytes({5, 2, 9, 10}), gt::MemorySearch::Compare::Changed);
        QCOMPARE(search.count(), size_t(2)); // addresses 1 and 3
        auto c = search.candidates(10);
        QCOMPARE(c[0].address, 1u);
        QCOMPARE(c[0].now, quint16(2));
        QCOMPARE(c[1].address, 3u);

        search.filter(bytes({5, 1, 9, 11}), gt::MemorySearch::Compare::Decreased);
        QCOMPARE(search.count(), size_t(1));
        QCOMPARE(search.candidates(10)[0].address, 1u);

        // refresh() updates the display only.
        search.refresh(bytes({5, 7, 9, 11}));
        c = search.candidates(10);
        QCOMPARE(c[0].last, quint16(1));
        QCOMPARE(c[0].now, quint16(7));
        search.filter(bytes({5, 1, 9, 11}), gt::MemorySearch::Compare::Unchanged); // vs. the last filter, not the refresh
        QCOMPARE(search.count(), size_t(1));
        QCOMPARE(search.filters(), 3);
    }

    void searchMatchesValuesAndDirections()
    {
        gt::MemorySearch search;
        search.start(bytes({1, 2, 3, 4}), 1);
        search.filter(bytes({2, 2, 1, 4}), gt::MemorySearch::Compare::Increased);
        QCOMPARE(search.count(), size_t(1));
        search.start(bytes({1, 2, 3, 4}), 1);
        search.filter(bytes({1, 2, 3, 4}), gt::MemorySearch::Compare::Unchanged);
        QCOMPARE(search.count(), size_t(4));
        search.filter(bytes({7, 3, 7, 4}), gt::MemorySearch::Compare::Equal, 7);
        QCOMPARE(search.count(), size_t(2));
        QCOMPARE(search.candidates(1).size(), 1); // limit

        search.clear();
        QVERIFY(!search.isActive());
        QCOMPARE(search.count(), size_t(0));
    }

    void searchReads16BitLittleEndian()
    {
        gt::MemorySearch search;
        search.start(bytes({0xE7, 0x03, 0x00}), 2); // candidates at 0 and 1
        QCOMPARE(search.count(), size_t(2));
        search.filter(bytes({0xE7, 0x03, 0x00}), gt::MemorySearch::Compare::Equal, 999);
        QCOMPARE(search.count(), size_t(1));
        QCOMPARE(search.candidates(1)[0].address, 0u);
        QCOMPARE(search.candidates(1)[0].now, quint16(999));
    }

    // --- End to end with the dummy core ------------------------------------------------

    void appliesCheatsToRunningGame()
    {
        const QString rom = m_data.filePath(QStringLiteral("Cheat Game.nes"));
        QFile f(rom);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("rom");
        f.close();

        gt::EmulationSession session;
        QSignalSpy started(&session, &gt::EmulationSession::started);
        session.start(QStringLiteral(DUMMY_CORE_PATH), rom, nullptr);
        QVERIFY(started.wait(5000));

        // Codes reach retro_cheat_set, one index per part; disabled cheats don't.
        gt::applyCheats(session, {{"A", "SXIOPO+APZLGG", true}, {"B", "ZZZZZZ", false}, {"C", "8009C6E4 0FFF", true}});
        QTRY_COMPARE_WITH_TIMEOUT(dummyCheatLog(), QStringLiteral("0:1:SXIOPO;1:1:APZLGG;2:1:8009C6E4 0FFF;"), 2000);

        // System RAM is readable, and the frame counter moves.
        QByteArray ram = systemRam(session);
        QCOMPARE(ram.size(), 64);
        QCOMPARE(uint8_t(ram[1]), uint8_t(3));

        // A RAM-write cheat holds its value every frame and doesn't reach the core.
        gt::applyCheats(session, {{"Lives", "RAM:0001=09", true}});
        QTRY_COMPARE_WITH_TIMEOUT(dummyCheatLog(), QString(), 2000);
        QTRY_COMPARE_WITH_TIMEOUT(uint8_t(systemRam(session)[1]), uint8_t(9), 2000);

        // Memory search over the live game finds the frame counter at address 0.
        gt::MemorySearch search;
        search.start(systemRam(session), 1);
        QTest::qWait(50);
        search.filter(systemRam(session), gt::MemorySearch::Compare::Changed);
        QCOMPARE(search.count(), size_t(1));
        QCOMPARE(search.candidates(1)[0].address, 0u);

        // Turning cheats off clears the hook.
        gt::applyCheats(session, {});
        session.runOnCore([](gt::LibretroCore &core) {
            static_cast<uint8_t *>(core.memoryData(RETRO_MEMORY_SYSTEM_RAM))[1] = 4;
        });
        QTest::qWait(50);
        QCOMPARE(uint8_t(systemRam(session)[1]), uint8_t(4));

        session.stop();
    }
};

QTEST_MAIN(TestCheats)
#include "tst_cheats.moc"
