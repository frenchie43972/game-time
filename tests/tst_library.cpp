#include "library/Archive.h"
#include "library/Bios.h"
#include "library/BoxArtCache.h"
#include "library/DatFile.h"
#include "library/DiscProbe.h"
#include "library/DiscSet.h"
#include "library/GameNames.h"
#include "library/LibraryDb.h"
#include "library/LibraryScanner.h"
#include "library/Systems.h"

#include <QBuffer>
#include <QProcess>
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

// Packs files from srcDir into a .zip or .7z (format picked from the suffix) with Windows' tar.
bool makeArchive(const QString &archive, const QString &srcDir, const QStringList &files)
{
    QProcess tar;
    tar.start(gt::tarExecutable(), QStringList{"-a", "-cf", archive, "-C", srcDir} + files);
    return tar.waitForFinished(30000) && tar.exitCode() == 0;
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

// A disc image with 2048-byte user data per sector, stored raw (2352, MODE2)
// or cooked (2048). Sectors are filled from `sectors` (index -> user data).
QByteArray discImage(const QMap<int, QByteArray> &sectors, bool raw, int count = 24)
{
    QByteArray image;
    for (int i = 0; i < count; ++i) {
        QByteArray user = sectors.value(i).leftJustified(2048, '\0', true);
        if (raw) {
            QByteArray sector(QByteArray("\x00\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\x00", 12));
            sector += QByteArray("\x00\x02\x00\x02", 4); // header: mode 2
            sector += QByteArray(8, '\0');               // subheader
            sector += user;
            sector += QByteArray(2352 - sector.size(), '\0');
            image += sector;
        } else {
            image += user;
        }
    }
    return image;
}

void putLe32(QByteArray &b, int pos, quint32 v)
{
    for (int i = 0; i < 4; ++i)
        b[pos + i] = char((v >> (8 * i)) & 0xFF);
}

// A minimal PS1 disc: ISO 9660 volume "PLAYSTATION" whose root holds SYSTEM.CNF.
QByteArray psxImage(const QByteArray &bootLine)
{
    QByteArray pvd(2048, '\0');
    pvd[0] = 1;
    pvd.replace(1, 5, "CD001");
    pvd.replace(8, 11, "PLAYSTATION");
    pvd[156] = 34;
    putLe32(pvd, 156 + 2, 20);   // root directory at sector 20
    putLe32(pvd, 156 + 10, 2048);

    const QByteArray cnf = "BOOT = cdrom:\\" + bootLine + "\r\nTCB = 4\r\n";
    QByteArray dir(2048, '\0');
    const QByteArray name = "SYSTEM.CNF;1";
    dir[0] = char(33 + name.size() + 1);
    putLe32(dir, 2, 21);
    putLe32(dir, 10, quint32(cnf.size()));
    dir[32] = char(name.size());
    dir.replace(33, name.size(), name);
    return discImage({{16, pvd}, {20, dir}, {21, cnf}}, true);
}

QByteArray segaCdImage(const QByteArray &serialField)
{
    QByteArray header = QByteArray("SEGADISCSYSTEM  ").leftJustified(0x180, ' ');
    header += serialField;
    return discImage({{0, header}}, false);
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

        // Picking from the list of available covers.
        const auto covers = gt::BoxArtCache::CoverList::from(
            {"Legend of Zelda, The (USA)", "Legend of Zelda, The (Europe)", "Metroid (Japan)", "Metroid (USA) (Beta)",
             "Q_bert_ Qubes (USA)", "Contra (USA)", "Contra (Japan)"});
        const auto pick = [&](const char *name) { return gt::BoxArtCache::pickThumbnail(covers, name); };
        QCOMPARE(pick("Legend of Zelda, The (Europe)"), QStringLiteral("Legend of Zelda, The (Europe)")); // exact
        QCOMPARE(pick("Legend of Zelda, The (USA) (Rev 1)"), QStringLiteral("Legend of Zelda, The (USA)")); // fewer tags
        QCOMPARE(pick("Q*bert: Qubes (USA)"), QStringLiteral("Q_bert_ Qubes (USA)"));
        QCOMPARE(pick("Metroid (USA)"), QStringLiteral("Metroid (Japan)")); // a release beats a beta
        QCOMPARE(pick("Contra (J) [!]"), QStringLiteral("Contra (Japan)")); // file names: same region
        QCOMPARE(pick("Contra (Europe)"), QStringLiteral("Contra (USA)"));   // otherwise USA
        QCOMPARE(pick("Gradius (USA)"), QString());
    }

    // --- Systems ---

    void systemsByExtension()
    {
        QCOMPARE(gt::systemForExtension("NES")->id, QStringLiteral("nes"));
        QCOMPARE(gt::systemForExtension("sfc")->id, QStringLiteral("snes"));
        QCOMPARE(gt::systemForExtension("pce")->id, QStringLiteral("tg16"));
        QCOMPARE(gt::systemForExtension("gg")->id, QStringLiteral("gamegear"));
        QCOMPARE(gt::systemForExtension("pbp")->id, QStringLiteral("psx"));
        for (const char *ext : {"zip", "bin", "cue", "chd", "iso", "m3u"}) {
            QVERIFY2(gt::systemForExtension(ext) == nullptr, ext); // sorted by content
            QVERIFY(gt::allGameExtensions().contains(QString::fromLatin1(ext)));
        }
        for (const gt::SystemInfo &s : gt::systems())
            QVERIFY2(!s.core.isEmpty() && !s.databaseName.isEmpty(), qPrintable(s.id));
        QCOMPARE(gt::systemById("psx")->datPath(), QStringLiteral("metadat/redump/Sony - PlayStation"));
        QCOMPARE(gt::systemById("neogeo")->datPath(), QStringLiteral("dat/SNK - Neo Geo"));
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

    void datSerialAndRomNameLookup()
    {
        QByteArray text =
            "game (\n\tname \"Crash Bandicoot (USA)\"\n\tregion \"USA\"\n\tserial \"SCUS-94900\"\n"
            "\trom ( name \"Crash Bandicoot (USA).bin\" size 1 crc 11111111 serial \"SCUS-94900\" )\n)\n"
            "game (\n\tname \"Metal Slug - Super Vehicle-001\"\n\tdescription \"x\"\n"
            "\trom ( name \"mslug.neo\" size 1 crc 22222222 )\n)\n";
        QBuffer buffer(&text);
        QVERIFY(buffer.open(QIODevice::ReadOnly));
        gt::DatFile dat;
        QVERIFY(dat.parse(buffer));
        QCOMPARE(dat.size(), 2);
        QVERIFY(dat.findBySerial("SCUS_949.00"));
        QVERIFY(dat.findByRomName("mslug"));
        QVERIFY(dat.findByName("Crash Bandicoot (USA)"));
        QCOMPARE(dat.findBySerial("SCUS_949.00")->name, QStringLiteral("Crash Bandicoot (USA)"));
        QCOMPARE(dat.findBySerial("scus94900")->name, QStringLiteral("Crash Bandicoot (USA)"));
        QVERIFY(dat.findBySerial("SLUS-00001") == nullptr);
        QVERIFY(dat.findBySerial("") == nullptr);
        QCOMPARE(dat.findByRomName("MSLUG")->name, QStringLiteral("Metal Slug - Super Vehicle-001"));
        QCOMPARE(dat.findByName("crash bandicoot (usa)")->region, QStringLiteral("USA"));
    }

    void datLooseNameLookup()
    {
        QByteArray text;
        for (const char *name : {"Final Fantasy VII (USA) (Disc 1)", "Final Fantasy VII (USA) (Disc 2)",
                                 "Final Fantasy VII (Europe) (Disc 2)", "Final Fantasy VII (Japan) (Disc 2)",
                                 "Legend of Zelda, The (USA)", "Legend of Zelda, The (USA) (Beta)",
                                 "Legend of Zelda, The (Europe)"}) {
            const QByteArray region = QByteArray(name).contains("USA") ? "USA" : QByteArray(name).contains("Japan") ? "Japan" : "Europe";
            text += "game (\n\tname \"" + QByteArray(name) + "\"\n\tregion \"" + region + "\"\n\trom ( name \"x\" crc 1 )\n)\n";
        }
        QBuffer buffer(&text);
        QVERIFY(buffer.open(QIODevice::ReadOnly));
        gt::DatFile dat;
        QVERIFY(dat.parse(buffer));
        QCOMPARE(gt::DatFile::looseKey("Final Fantasy VII (USA) (Disc 2)"), QStringLiteral("finalfantasyvii#2"));
        QCOMPARE(gt::DatFile::looseKey("Sonic and Knuckles (W) [!]"), gt::DatFile::looseKey("Sonic & Knuckles (World)"));
        QVERIFY(dat.findByLooseName("Final Fantasy VII (Disc 2)"));
        QCOMPARE(dat.findByLooseName("Final Fantasy VII (Disc 2)")->name, QStringLiteral("Final Fantasy VII (USA) (Disc 2)"));
        QCOMPARE(dat.findByLooseName("Final Fantasy VII (Disc 2)", "Japan")->name, QStringLiteral("Final Fantasy VII (Japan) (Disc 2)"));
        QCOMPARE(dat.findByLooseName("Final Fantasy VII (Disc 1)")->name, QStringLiteral("Final Fantasy VII (USA) (Disc 1)"));
        QVERIFY(!dat.findByLooseName("Final Fantasy VII (Disc 3)"));
        QCOMPARE(dat.findByLooseName("Legend of Zelda, The (U) [b1]", "USA")->name, QStringLiteral("Legend of Zelda, The (USA)"));
        QCOMPARE(dat.findByLooseName("Zelda (E)", "Europe"), nullptr);
        QCOMPARE(dat.findByLooseName("The Legend of Zelda (E) [!]", "Europe")->name, QStringLiteral("Legend of Zelda, The (Europe)"));
    }

    // --- Discs ---

    void probePlayStationCue()
    {
        QTemporaryDir dir;
        writeFile(dir.filePath("Crash.bin"), psxImage("SCUS_949.00;1"));
        writeFile(dir.filePath("Crash.cue"), "FILE \"Crash.bin\" BINARY\n  TRACK 01 MODE2/2352\n    INDEX 01 00:00:00\n");
        const gt::DiscInfo info = gt::probeDisc(dir.filePath("Crash.cue"));
        QCOMPARE(info.system, QStringLiteral("psx"));
        QCOMPARE(info.serial, QStringLiteral("SCUS-94900"));
        QCOMPARE(gt::referencedFiles(dir.filePath("Crash.cue")),
                 QStringList{QDir::cleanPath(dir.filePath("Crash.bin"))});

        // The same image opened directly as a .bin, and through an m3u playlist.
        QCOMPARE(gt::probeDisc(dir.filePath("Crash.bin")).serial, QStringLiteral("SCUS-94900"));
        writeFile(dir.filePath("Crash.m3u"), "# discs\nCrash.cue\n");
        QCOMPARE(gt::probeDisc(dir.filePath("Crash.m3u")).system, QStringLiteral("psx"));
    }

    void probeSegaCdIso()
    {
        QTemporaryDir dir;
        writeFile(dir.filePath("game.iso"), segaCdImage("GM T-93175 -00"));
        const gt::DiscInfo info = gt::probeDisc(dir.filePath("game.iso"));
        QCOMPARE(info.system, QStringLiteral("segacd"));
        QCOMPARE(info.serial, QStringLiteral("T-93175"));
    }

    void probePcEngineCdByAudioFirstTrack()
    {
        QTemporaryDir dir;
        writeFile(dir.filePath("t1.bin"), QByteArray(2352 * 4, '\0'));
        writeFile(dir.filePath("t2.bin"), discImage({}, true));
        writeFile(dir.filePath("game.cue"),
                  "FILE \"t1.bin\" BINARY\n  TRACK 01 AUDIO\n    INDEX 01 00:00:00\n"
                  "FILE \"t2.bin\" BINARY\n  TRACK 02 MODE1/2352\n    INDEX 01 00:00:00\n");
        QCOMPARE(gt::probeDisc(dir.filePath("game.cue")).system, QStringLiteral("tgcd"));
        QCOMPARE(gt::referencedFiles(dir.filePath("game.cue")).size(), 2);
    }

    void probeUnknownImage()
    {
        QTemporaryDir dir;
        writeFile(dir.filePath("junk.iso"), QByteArray(4096 * 10, 'x'));
        QVERIFY(gt::probeDisc(dir.filePath("junk.iso")).system.isEmpty());
        QVERIFY(gt::probeDisc(dir.filePath("missing.cue")).system.isEmpty());
    }

    // --- BIOS ---

    void biosImportAndCheck()
    {
        QTemporaryDir dir;
        const QString bios = dir.filePath("bios");
        const gt::BiosRequirement *psx = gt::biosRequirementFor("psx");
        QVERIFY(psx);
        QCOMPARE(gt::checkBios(*psx, bios).state, gt::BiosState::Missing);

        // Recognized by name (contents don't match a known dump), unknown file skipped.
        writeFile(dir.filePath("in/SCPH5501.BIN"), "not really a bios");
        writeFile(dir.filePath("in/notes.txt"), "hello");
        QStringList skipped;
        const QStringList saved = gt::importBios({dir.filePath("in/SCPH5501.BIN"), dir.filePath("in/notes.txt")},
                                                 bios, &skipped);
        QCOMPARE(saved, QStringList{"scph5501.bin"});
        QCOMPARE(skipped, QStringList{"notes.txt"});
        const gt::BiosStatus st = gt::checkBios(*psx, bios);
        QCOMPARE(st.state, gt::BiosState::Unverified);
        QCOMPARE(st.foundFile, QStringLiteral("scph5501.bin"));

        // Neo Geo accepts any neogeo.zip and keeps it where FinalBurn Neo looks.
        writeFile(dir.filePath("in/neogeo.zip"), "PK");
        QCOMPARE(gt::importBios({dir.filePath("in/neogeo.zip")}, bios), QStringList{"fbneo/neogeo.zip"});
        QCOMPARE(gt::checkBios(*gt::biosRequirementFor("neogeo"), bios).state, gt::BiosState::Ready);
        QCOMPARE(gt::md5OfFile(dir.filePath("in/notes.txt")), QStringLiteral("5d41402abc4b2a76b9719d911017c592"));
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

    void scannerSortsSharedFileTypes()
    {
        QTemporaryDir dir;
        const QString roms = dir.filePath("roms");
        const QString dats = dir.filePath("dats");

        // PS1 cue + bin (the bin must not be listed separately), Sega CD iso,
        // Neo Geo zips, a Genesis .bin cart, and files that aren't games.
        writeFile(roms + "/ps1/Crash.bin", psxImage("SCUS_949.00;1"));
        writeFile(roms + "/ps1/Crash.cue", "FILE \"Crash.bin\" BINARY\n  TRACK 01 MODE2/2352\n");
        writeFile(roms + "/segacd/Ninjas.iso", segaCdImage("GM T-93175 -00"));
        writeFile(roms + "/neogeo/mslug.zip", "PK");
        writeFile(roms + "/neogeo/neogeo.zip", "PK");     // the BIOS, not a game
        writeFile(roms + "/neogeo/notagame.zip", "PK");
        writeFile(roms + "/genesis/Sonic.bin", QByteArray(512 * 1024, 'S'));
        writeFile(roms + "/other/junk.iso", QByteArray(40000, 'x'));

        const auto dbName = [](const char *id) {
            return gt::LibraryScanner::datFileName(gt::systemById(id)->databaseName);
        };
        writeFile(dats + "/" + dbName("psx"),
                  "game (\n\tname \"Crash Bandicoot (USA)\"\n\tregion \"USA\"\n\tserial \"SCUS-94900\"\n"
                  "\trom ( name \"Crash Bandicoot (USA).bin\" crc 11111111 )\n)\n");
        writeFile(dats + "/" + dbName("segacd"),
                  "game (\n\tname \"3 Ninjas Kick Back (USA)\"\n\tregion \"USA\"\n\tserial \"T-93175\"\n"
                  "\trom ( name \"x.bin\" crc 22222222 )\n)\n");
        writeFile(dats + "/" + dbName("neogeo"),
                  "game (\n\tname \"Metal Slug - Super Vehicle-001\"\n\trom ( name \"mslug.neo\" crc 33333333 )\n)\n");

        const QString dbFile = dir.filePath("lib.db");
        gt::LibraryDb db(QStringLiteral("test-shared"));
        QVERIFY(db.open(dbFile));
        db.addFolder(roms);
        gt::LibraryScanner scanner(dbFile, dats);
        QSignalSpy finished(&scanner, &gt::LibraryScanner::finished);
        scanner.start(db.folders());
        QVERIFY(finished.wait(10000));
        const auto result = finished.takeFirst().at(0).value<gt::LibraryScanner::Result>();

        QHash<QString, gt::GameRecord> bySystem;
        for (const auto &g : db.games())
            bySystem.insert(g.system, g);
        QCOMPARE(result.added, 4);
        QCOMPARE(result.identified, 3);
        QCOMPARE(bySystem.size(), 4);
        QCOMPARE(bySystem["psx"].title, QStringLiteral("Crash Bandicoot"));
        QVERIFY(bySystem["psx"].path.endsWith("Crash.cue"));
        QCOMPARE(bySystem["segacd"].databaseName, QStringLiteral("3 Ninjas Kick Back (USA)"));
        QCOMPARE(bySystem["neogeo"].title, QStringLiteral("Metal Slug - Super Vehicle-001"));
        QCOMPARE(bySystem["genesis"].title, QStringLiteral("Sonic"));
    }

    void archivesListInspectAndUnpack()
    {
        QTemporaryDir dir;
        const QByteArray rom = nesRom('Z', 4096);
        writeFile(dir.filePath("src/Zelda (USA).nes"), rom);
        writeFile(dir.filePath("src/readme.txt"), "hi");
        writeFile(dir.filePath("disc/Crash.bin"), psxImage("SCUS_949.00;1"));
        writeFile(dir.filePath("disc/Crash.cue"), "FILE \"Crash.bin\" BINARY\n  TRACK 01 MODE2/2352\n");
        const QString zip = dir.filePath("Zelda.zip");
        const QString sevenZ = dir.filePath("Zelda.7z");
        const QString discZ = dir.filePath("Crash.7z");
        QVERIFY(makeArchive(zip, dir.filePath("src"), {"Zelda (USA).nes", "readme.txt"}));
        QVERIFY(makeArchive(sevenZ, dir.filePath("src"), {"Zelda (USA).nes"}));
        QVERIFY(makeArchive(discZ, dir.filePath("disc"), {"Crash.cue", "Crash.bin"}));

        // Zip: listed from the central directory, CRC included.
        const auto entries = gt::listArchive(zip);
        QCOMPARE(entries.size(), 2);
        const auto nes = std::find_if(entries.begin(), entries.end(), [](const auto &e) { return e.name.endsWith(".nes"); });
        QVERIFY(nes != entries.end());
        QVERIFY(nes->hasCrc);
        QCOMPARE(nes->crc, crcOf(rom));
        QCOMPARE(nes->size, qint64(rom.size()));

        // 7z: listed through tar, no CRC.
        const auto entries7 = gt::listArchive(sevenZ);
        QCOMPARE(entries7.size(), 1);
        QCOMPARE(entries7[0].name, QStringLiteral("Zelda (USA).nes"));
        QCOMPARE(entries7[0].size, qint64(rom.size()));
        QCOMPARE(gt::readArchiveMember(sevenZ, entries7[0].name, 4), nesRom(0).left(4));

        const gt::ArchiveGame cart = gt::inspectArchive(zip);
        QCOMPARE(cart.system, QStringLiteral("nes"));
        QCOMPARE(cart.member, QStringLiteral("Zelda (USA).nes"));
        QCOMPARE(cart.crc, crcOf(rom));

        // A disc in a 7z: probed from the start of its track without unpacking it all.
        const gt::ArchiveGame disc = gt::inspectArchive(discZ);
        QCOMPARE(disc.system, QStringLiteral("psx"));
        QCOMPARE(disc.serial, QStringLiteral("SCUS-94900"));
        QCOMPARE(disc.member, QStringLiteral("Crash.cue"));

        // Unpacking: cached by archive, and the cue is what gets started.
        const QString cache = dir.filePath("cache");
        const QString unpacked = gt::unpackToCache(discZ, cache);
        QVERIFY(!unpacked.isEmpty());
        QCOMPARE(QFileInfo(gt::pickGameFile(unpacked)).fileName(), QStringLiteral("Crash.cue"));
        QCOMPARE(gt::unpackToCache(discZ, cache), unpacked); // reused
        QCOMPARE(QFileInfo(gt::pickGameFile(gt::unpackToCache(zip, cache), cart.member)).fileName(),
                 QStringLiteral("Zelda (USA).nes"));

        // An N64 ROM with a ".rom" extension is recognized by its header.
        QByteArray n64 = QByteArray::fromHex("80371240");
        n64.append(QByteArray(2 * 1024 * 1024, 'N'));
        writeFile(dir.filePath("n64/Harvest Moon 64.rom"), n64);
        writeFile(dir.filePath("n64/readme.html"), "hi");
        const QString n64Zip = dir.filePath("Harvest_Moon_64.zip");
        QVERIFY(makeArchive(n64Zip, dir.filePath("n64"), {"Harvest Moon 64.rom", "readme.html"}));
        const gt::ArchiveGame odd = gt::inspectArchive(n64Zip);
        QCOMPARE(odd.system, QStringLiteral("n64"));
        QCOMPARE(odd.member, QStringLiteral("Harvest Moon 64.rom"));
        QVERIFY(odd.hasCrc);
    }

    void scannerReadsArchives()
    {
        QTemporaryDir dir;
        const QString roms = dir.filePath("roms");
        const QString dats = dir.filePath("dats");
        const QByteArray mario = QByteArray(8192, 'M');
        writeFile(dir.filePath("src/Super Mario 64 (USA).z64"), mario);
        writeFile(dir.filePath("src/readme.html"), "<html/>");
        QDir().mkpath(roms);
        QVERIFY(makeArchive(roms + "/Super_Mario_64.zip", dir.filePath("src"), {"Super Mario 64 (USA).z64", "readme.html"}));
        writeFile(dir.filePath("src2/Unknown Game.z64"), QByteArray(4096, 'U'));
        QVERIFY(makeArchive(roms + "/Unknown_Game.7z", dir.filePath("src2"), {"Unknown Game.z64"}));
        writeFile(dir.filePath("src3/notes.txt"), "no game here");
        QVERIFY(makeArchive(roms + "/notes.zip", dir.filePath("src3"), {"notes.txt"}));
        writeFile(dats + "/" + gt::LibraryScanner::datFileName(gt::systemById("n64")->databaseName),
                  "game (\n\tname \"Super Mario 64 (USA)\"\n\tregion \"USA\"\n\trom ( name \"Super Mario 64 (USA).z64\" crc "
                      + hex(crcOf(mario)).toLatin1() + " )\n)\n");

        const QString dbFile = dir.filePath("lib.db");
        gt::LibraryDb db(QStringLiteral("test-archives"));
        QVERIFY(db.open(dbFile));
        db.addFolder(roms);
        gt::LibraryScanner scanner(dbFile, dats);
        QSignalSpy finished(&scanner, &gt::LibraryScanner::finished);
        scanner.start(db.folders());
        QVERIFY(finished.wait(20000));
        const auto result = finished.takeFirst().at(0).value<gt::LibraryScanner::Result>();
        QCOMPARE(result.added, 2);
        QCOMPARE(result.identified, 1);
        QHash<QString, gt::GameRecord> byTitle;
        for (const auto &g : db.games())
            byTitle.insert(g.title, g);
        QVERIFY(byTitle.contains("Super Mario 64"));
        QCOMPARE(byTitle["Super Mario 64"].system, QStringLiteral("n64"));
        QCOMPARE(byTitle["Super Mario 64"].crc, hex(crcOf(mario)));
        QVERIFY(byTitle["Super Mario 64"].path.endsWith("Super_Mario_64.zip"));
        QVERIFY(byTitle.contains("Unknown Game"));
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

    void discNumbers()
    {
        QCOMPARE(gt::discNumber("Final Fantasy VII (USA) (Disc 2)"), 2);
        QCOMPARE(gt::discNumber("Some Game (CD 3)"), 3);
        QCOMPARE(gt::discNumber("Game (Disc 1 of 2)"), 1);
        QCOMPARE(gt::discNumber("Discworld (USA)"), 0);
        QCOMPARE(gt::withoutDiscNumber("Final Fantasy VII (USA) (Disc 2)"), QString("Final Fantasy VII (USA)"));
        QCOMPARE(gt::withoutDiscNumber("Final Fantasy VII (Disc 1)"), QString("Final Fantasy VII"));
    }

    void discSetsGroupedOnce()
    {
        auto rec = [](qint64 id, const char *system, const char *title, const char *dbName, qint64 played = 0) {
            gt::GameRecord g;
            g.id = id;
            g.system = system;
            g.title = title;
            g.databaseName = dbName;
            g.path = QStringLiteral("D:/games/%1.7z").arg(id);
            g.playSeconds = played;
            return g;
        };
        const QList<gt::GameRecord> games{
            rec(1, "psx", "Breath of Fire III", "Breath of Fire III (USA)"),
            rec(4, "psx", "Final Fantasy VII (Disc 3)", "Final Fantasy VII (USA) (Disc 3)", 30),
            rec(2, "psx", "Final Fantasy VII (Disc 1)", "Final Fantasy VII (USA) (Disc 1)", 100),
            rec(3, "psx", "Final Fantasy VII (Disc 2)", "Final Fantasy VII (USA) (Disc 2)", 50),
            rec(5, "psx", "Lone Disc (Disc 2)", "Lone Disc (USA) (Disc 2)"),
            rec(6, "segacd", "Final Fantasy VII (Disc 1)", "Final Fantasy VII (USA) (Disc 1)"), // other system
        };
        const QList<gt::DiscSet> sets = gt::groupDiscSets(games);
        QCOMPARE(sets.size(), 4);
        QCOMPARE(sets[0].first.id, 1);
        QCOMPARE(sets[0].discs.size(), 1);

        const gt::DiscSet &ff7 = sets[1];
        QCOMPARE(ff7.first.id, 2); // disc 1 is the entry shown
        QCOMPARE(ff7.first.title, QString("Final Fantasy VII"));
        QCOMPARE(ff7.first.playSeconds, 180);
        QCOMPARE(ff7.discs.size(), 3);
        QCOMPARE(ff7.discs[0].id, 2);
        QCOMPARE(ff7.discs[1].id, 3);
        QCOMPARE(ff7.discs[2].id, 4);

        QCOMPARE(sets[2].first.id, 5); // only one disc present: an ordinary entry
        QCOMPARE(sets[2].discs.size(), 1);
        QCOMPARE(sets[3].first.id, 6);
    }

    void discPlaylist()
    {
        QTemporaryDir dir;
        const QString m3u = gt::writeDiscPlaylist(dir.filePath("sets"), "Final Fantasy VII: (USA)",
                                                  {dir.filePath("a/Disc 1.cue"), dir.filePath("b/Disc 2.cue")});
        QVERIFY(!m3u.isEmpty());
        QCOMPARE(QFileInfo(m3u).fileName(), QString("Final Fantasy VII_ (USA).m3u"));
        QFile f(m3u);
        QVERIFY(f.open(QIODevice::ReadOnly | QIODevice::Text));
        const QStringList lines = QString::fromUtf8(f.readAll()).split('\n', Qt::SkipEmptyParts);
        QCOMPARE(lines.size(), 2);
        QCOMPARE(QDir::fromNativeSeparators(lines[1]), dir.filePath("b/Disc 2.cue"));
    }
};

QTEST_GUILESS_MAIN(TestLibrary)
#include "tst_library.moc"
