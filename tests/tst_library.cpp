#include "library/BoxArtCache.h"
#include "library/DatFile.h"
#include "library/GameNames.h"
#include "library/LibraryDb.h"
#include "library/LibraryScanner.h"
#include "library/Systems.h"

#include <QBuffer>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

namespace {

QByteArray nesRom(char fill, int prgBytes = 1024)
{
    QByteArray rom("NES\x1A", 4);
    rom.append(QByteArray(12, '\0')); // rest of the 16-byte iNES header
    rom.append(QByteArray(prgBytes, fill));
    return rom;
}

quint32 crcOf(const QByteArray &data)
{
    return gt::crc32Update(0, data.constData(), data.size());
}

QString hex(quint32 crc)
{
    return QStringLiteral("%1").arg(crc, 8, 16, QLatin1Char('0')).toUpper();
}

void writeFile(const QString &path, const QByteArray &data)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(data);
}

} // namespace

class TestLibrary : public QObject {
    Q_OBJECT

private slots:
    // --- Names ---

    void displayTitle_data()
    {
        QTest::addColumn<QString>("name");
        QTest::addColumn<QString>("title");
        QTest::newRow("no-intro") << "Legend of Zelda, The (USA) (Rev 1)" << "The Legend of Zelda";
        QTest::newRow("goodtools") << "Contra (U) [!]" << "Contra";
        QTest::newRow("brackets first") << "Tetris [b1] (U)" << "Tetris";
        QTest::newRow("subtitle") << "Addams Family, The - Pugsley's Scavenger Hunt (USA)"
                                  << "The Addams Family - Pugsley's Scavenger Hunt";
        QTest::newRow("article A") << "Boy and His Blob, A (USA)" << "A Boy and His Blob";
        QTest::newRow("plain") << "Metroid" << "Metroid";
    }
    void displayTitle()
    {
        QFETCH(QString, name);
        QFETCH(QString, title);
        QCOMPARE(gt::names::displayTitle(name), title);
    }

    void region_data()
    {
        QTest::addColumn<QString>("name");
        QTest::addColumn<QString>("region");
        QTest::newRow("no-intro") << "Legend of Zelda, The (USA) (Rev 1)" << "USA";
        QTest::newRow("multi") << "Tetris (USA, Europe)" << "USA, Europe";
        QTest::newRow("goodtools U") << "Contra (U) [!]" << "USA";
        QTest::newRow("goodtools JU") << "Something (JU)" << "Japan, USA";
        QTest::newRow("tags only") << "Metroid (PRG0)" << "";
    }
    void region()
    {
        QFETCH(QString, name);
        QFETCH(QString, region);
        QCOMPARE(gt::names::region(name), region);
    }

    void thumbnailNames()
    {
        QCOMPARE(gt::names::thumbnailFileName("Q*bert: Qubes (USA)"), QStringLiteral("Q_bert_ Qubes (USA)"));
        QCOMPARE(gt::BoxArtCache::candidateNames("Legend of Zelda, The (USA) (Rev 1)"),
                 (QStringList{"Legend of Zelda, The (USA) (Rev 1)", "Legend of Zelda, The (USA)"}));
        QCOMPARE(gt::BoxArtCache::candidateNames("Metroid (USA)"), QStringList{"Metroid (USA)"});
    }

    // --- Systems ---

    void systemsByExtension()
    {
        QCOMPARE(gt::systemForExtension("NES")->id, QStringLiteral("nes"));
        QCOMPARE(gt::systemForExtension("sfc")->id, QStringLiteral("snes"));
        QCOMPARE(gt::systemForExtension("pce")->id, QStringLiteral("tg16"));
        QVERIFY(gt::systemForExtension("zip") == nullptr);
        QVERIFY(gt::systemForExtension("bin") == nullptr); // ambiguous until Phase 3
    }

    // --- CRC and DATs ---

    void crc32KnownValue()
    {
        QCOMPARE(crcOf("123456789"), 0xCBF43926u); // standard CRC-32 check value
    }

    void hashRomHandlesInesHeader()
    {
        QTemporaryDir dir;
        const QByteArray rom = nesRom('A');
        writeFile(dir.filePath("a.nes"), rom);
        gt::RomHash h;
        QVERIFY(gt::hashRom(dir.filePath("a.nes"), h));
        QVERIFY(h.hasHeader);
        QCOMPARE(h.full, crcOf(rom));
        QCOMPARE(h.headerless, crcOf(rom.mid(16)));
    }

    void hashRomLargeFileAcrossChunks()
    {
        QTemporaryDir dir;
        const QByteArray rom = nesRom('B', (1 << 20) + 5000); // spans two 1 MiB reads
        writeFile(dir.filePath("big.nes"), rom);
        gt::RomHash h;
        QVERIFY(gt::hashRom(dir.filePath("big.nes"), h));
        QCOMPARE(h.full, crcOf(rom));
        QCOMPARE(h.headerless, crcOf(rom.mid(16)));
    }

    void datParsing()
    {
        QByteArray text =
            "clrmamepro (\n\tname \"Test\"\n)\n\n"
            "game (\n\tname \"Legend of Zelda, The (USA) (Rev 1)\"\n\tregion \"USA\"\n"
            "\trom ( name \"Legend of Zelda, The (USA) (Rev 1).nes\" size 131088 crc E47960E0 md5 00 sha1 00 )\n)\n"
            "game (\n\tname \"Metroid (Europe)\"\n"
            "\trom ( name \"Metroid (Europe).nes\" size 1 crc 0000abcd )\n)\n";
        QBuffer buffer(&text);
        QVERIFY(buffer.open(QIODevice::ReadOnly));
        gt::DatFile dat;
        QVERIFY(dat.parse(buffer));
        QCOMPARE(dat.size(), 2);
        QCOMPARE(dat.find(0xE47960E0)->name, QStringLiteral("Legend of Zelda, The (USA) (Rev 1)"));
        QCOMPARE(dat.find(0xE47960E0)->region, QStringLiteral("USA"));
        QCOMPARE(dat.find(0x0000ABCD)->name, QStringLiteral("Metroid (Europe)"));
        QCOMPARE(dat.find(0x0000ABCD)->region, QString());
        QVERIFY(dat.find(0x12345678) == nullptr);
    }

    // --- Database ---

    void databaseRoundTrip()
    {
        QTemporaryDir dir;
        gt::LibraryDb db(QStringLiteral("test-roundtrip"));
        QVERIFY2(db.open(dir.filePath("lib.db")), qPrintable(db.errorString()));

        const qint64 folder = db.addFolder(dir.path());
        QVERIFY(folder > 0);
        QCOMPARE(db.addFolder(dir.path()), folder); // no duplicates
        QCOMPARE(db.folders().size(), 1);

        gt::GameRecord g;
        g.path = dir.filePath("Zelda.nes");
        g.folderId = folder;
        g.system = "nes";
        g.title = "Zelda";
        QVERIFY(db.upsertGame(g));
        const qint64 id = db.gameIdForPath(g.path);
        QVERIFY(id > 0);

        db.setFavorite(id, true);
        db.recordPlay(id, 1000, 0, true);
        db.recordPlay(id, 1060, 60, false);

        g.title = "The Legend of Zelda"; // rescan updates metadata...
        QVERIFY(db.upsertGame(g));
        const auto games = db.games();
        QCOMPARE(games.size(), 1);
        QCOMPARE(games[0].title, QStringLiteral("The Legend of Zelda"));
        QVERIFY(games[0].favorite);           // ...but keeps user data
        QCOMPARE(games[0].lastPlayed, 1060);
        QCOMPARE(games[0].playSeconds, 60);
        QCOMPARE(games[0].playCount, 1);

        db.removeFolder(folder); // cascades to its games
        QVERIFY(db.games().isEmpty());
    }

    // --- Scanner ---

    void scannerIdentifiesAndUpdates()
    {
        QTemporaryDir dir;
        const QString roms = dir.filePath("roms");
        const QString dats = dir.filePath("dats");
        const QByteArray zelda = nesRom('Z');
        const QByteArray metroid = nesRom('M');
        writeFile(roms + "/Zelda (U) [!].nes", zelda);
        writeFile(roms + "/sub/Metroid (E).nes", metroid);
        writeFile(roms + "/Mystery Game (U).nes", nesRom('?'));
        writeFile(roms + "/readme.txt", "not a game");

        // Zelda listed with its headered CRC, Metroid with its headerless CRC.
        const QByteArray dat = "game (\n\tname \"Legend of Zelda, The (USA)\"\n\tregion \"USA\"\n\trom ( crc "
                               + hex(crcOf(zelda)).toLatin1() + " )\n)\n"
                               "game (\n\tname \"Metroid (Europe)\"\n\tregion \"Europe\"\n\trom ( crc "
                               + hex(crcOf(metroid.mid(16))).toLatin1() + " )\n)\n";
        writeFile(dats + "/" + gt::LibraryScanner::datFileName(gt::systemById("nes")->databaseName), dat);

        const QString dbFile = dir.filePath("lib.db");
        gt::LibraryDb db(QStringLiteral("test-scan"));
        QVERIFY(db.open(dbFile));
        db.addFolder(roms);

        gt::LibraryScanner scanner(dbFile, dats);
        QSignalSpy finished(&scanner, &gt::LibraryScanner::finished);

        scanner.start(db.folders());
        QVERIFY(finished.wait(10000));
        auto result = finished.takeFirst().at(0).value<gt::LibraryScanner::Result>();
        QCOMPARE(result.added, 3);
        QCOMPARE(result.identified, 2);

        QHash<QString, gt::GameRecord> byTitle;
        for (const auto &g : db.games())
            byTitle.insert(g.title, g);
        QCOMPARE(byTitle.size(), 3);
        QCOMPARE(byTitle["The Legend of Zelda"].databaseName, QStringLiteral("Legend of Zelda, The (USA)"));
        QCOMPARE(byTitle["The Legend of Zelda"].region, QStringLiteral("USA"));
        QCOMPARE(byTitle["Metroid"].region, QStringLiteral("Europe"));
        QCOMPARE(byTitle["Mystery Game"].databaseName, QString()); // not in the DAT: file name used
        QCOMPARE(byTitle["Mystery Game"].region, QStringLiteral("USA"));

        // Rescan with nothing changed: no work. Then delete a file: it's removed.
        scanner.start(db.folders());
        QVERIFY(finished.wait(10000));
        result = finished.takeFirst().at(0).value<gt::LibraryScanner::Result>();
        QCOMPARE(result.added + result.updated + result.removed, 0);

        QVERIFY(QFile::remove(roms + "/Mystery Game (U).nes"));
        scanner.start(db.folders());
        QVERIFY(finished.wait(10000));
        result = finished.takeFirst().at(0).value<gt::LibraryScanner::Result>();
        QCOMPARE(result.removed, 1);
        QCOMPARE(db.games().size(), 2);
    }

    void scannerKeepsGamesOfMissingFolder()
    {
        QTemporaryDir dir;
        const QString dbFile = dir.filePath("lib.db");
        gt::LibraryDb db(QStringLiteral("test-missing"));
        QVERIFY(db.open(dbFile));
        const qint64 folder = db.addFolder(dir.filePath("unplugged-drive"));
        gt::GameRecord g;
        g.path = dir.filePath("unplugged-drive/Game.nes");
        g.folderId = folder;
        g.system = "nes";
        g.title = "Game";
        QVERIFY(db.upsertGame(g));

        gt::LibraryScanner scanner(dbFile, dir.filePath("dats"));
        QSignalSpy finished(&scanner, &gt::LibraryScanner::finished);
        scanner.start(db.folders());
        QVERIFY(finished.wait(10000));
        QCOMPARE(db.games().size(), 1);
    }
};

QTEST_GUILESS_MAIN(TestLibrary)
#include "tst_library.moc"
