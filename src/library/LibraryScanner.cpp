#include "library/LibraryScanner.h"

#include "library/Archive.h"
#include "library/DatFile.h"
#include "library/DiscProbe.h"
#include "library/GameNames.h"
#include "library/Systems.h"

#include <QDateTime>
#include <QDirIterator>
#include <QFileInfo>
#include <QLoggingCategory>
#include <QRegularExpression>
#include <QSet>

#include <map>
#include <memory>

Q_LOGGING_CATEGORY(lcLibrary, "gametime.library")

namespace gt {

namespace {
// Region for picking between database entries: "(USA)", or GoodTools codes "(U)", "(J)", "(E)".
QString preferredRegion(const QString &name)
{
    const QString full = names::region(name);
    if (!full.isEmpty())
        return full;
    static const QRegularExpression code(QStringLiteral("\\((U|UE|JU|J|E|W)\\)"));
    const QString c = code.match(name).captured(1);
    return c.startsWith(u'U') || c == u"JU" ? QStringLiteral("USA") : c == u"J" ? QStringLiteral("Japan")
         : c == u"E" ? QStringLiteral("Europe") : c == u"W" ? QStringLiteral("World") : QString();
}
} // namespace

LibraryScanner::LibraryScanner(QString databaseFile, QString datDir, QObject *parent)
    : QObject(parent)
    , m_databaseFile(std::move(databaseFile))
    , m_datDir(std::move(datDir))
{
    qRegisterMetaType<gt::LibraryScanner::Result>();
}

LibraryScanner::~LibraryScanner()
{
    cancel();
}

QString LibraryScanner::datFileName(const QString &databaseName)
{
    return databaseName + QStringLiteral(".dat");
}

void LibraryScanner::start(const QList<FolderRecord> &folders, bool force)
{
    cancel();
    m_cancel = false;
    m_running = true;
    m_thread = std::thread(&LibraryScanner::run, this, folders, force);
}

void LibraryScanner::cancel()
{
    m_cancel = true;
    if (m_thread.joinable())
        m_thread.join();
    m_running = false;
}

void LibraryScanner::run(QList<FolderRecord> folders, bool force)
{
    Result result;
    {
        LibraryDb db(QStringLiteral("scanner"));
        if (!db.open(m_databaseFile)) {
            qCWarning(lcLibrary, "Scanner couldn't open the library: %s", qPrintable(db.errorString()));
            m_running = false;
            emit finished(result);
            return;
        }

        // 1. Find every candidate file in every folder.
        struct Found {
            qint64 folderId;
            QFileInfo file;
        };
        QList<Found> found;
        QSet<QString> listed;     // lower-cased paths already in `found`
        QSet<QString> referenced; // track files of cue sheets, discs of m3u playlists
        const QStringList patterns = [] {
            QStringList p;
            for (const QString &ext : allGameExtensions())
                p << QStringLiteral("*.") + ext;
            p << QStringLiteral("*.7z");
            return p;
        }();

        for (const FolderRecord &folder : folders) {
            QDirIterator it(folder.path, patterns, QDir::Files, QDirIterator::Subdirectories);
            while (it.hasNext() && !m_cancel) {
                const QFileInfo fi(it.next());
                const QString key = LibraryDb::normalizePath(fi.absoluteFilePath()).toLower();
                if (listed.contains(key))
                    continue;
                listed.insert(key);
                found.append({folder.id, fi});
                const QString ext = fi.suffix().toLower();
                if (ext == u"cue" || ext == u"m3u")
                    for (const QString &ref : referencedFiles(fi.absoluteFilePath()))
                        referenced.insert(LibraryDb::normalizePath(ref).toLower());
            }
        }
        found.removeIf([&](const Found &f) {
            return referenced.contains(LibraryDb::normalizePath(f.file.absoluteFilePath()).toLower());
        });
        emit progress(0, int(found.size()));

        // 2. Identify new or changed files.
        std::map<QString, std::unique_ptr<DatFile>> dats; // loaded lazily per system
        auto datFor = [&](const SystemInfo *system) -> const DatFile * {
            if (system->databaseName.isEmpty())
                return nullptr;
            auto &slot = dats[system->id];
            if (!slot) {
                slot = std::make_unique<DatFile>();
                const QString path = m_datDir + u'/' + datFileName(system->databaseName);
                if (slot->load(path))
                    qCInfo(lcLibrary, "Loaded %lld entries from %s", qlonglong(slot->size()), qPrintable(path));
                else
                    qCWarning(lcLibrary, "No game database for %s; using file names", qPrintable(system->name));
            }
            return slot.get();
        };

        // Decides which system a file belongs to. Shared file types are sorted by
        // looking inside. Returns nullptr for files that aren't games we can play.
        ArchiveGame archived; // set by classify() for .zip / .7z games
        auto classify = [&](const QFileInfo &fi, QString &serial) -> const SystemInfo * {
            const QString ext = fi.suffix().toLower();
            archived = {};
            if (const SystemInfo *s = systemForExtension(ext)) {
                if (s->media == MediaKind::Disc)
                    serial = probeDisc(fi.absoluteFilePath()).serial; // pbp
                return s;
            }
            if (ext == u"zip") {
                const QString base = fi.completeBaseName();
                const SystemInfo *neogeo = systemById(QStringLiteral("neogeo"));
                const DatFile *dat = datFor(neogeo);
                if (base.compare(u"neogeo", Qt::CaseInsensitive) != 0 && dat && dat->findByRomName(base))
                    return neogeo;
            }
            if (isArchiveExtension(ext)) {
                archived = inspectArchive(fi.absoluteFilePath());
                serial = archived.serial;
                return archived.system.isEmpty() ? nullptr : systemById(archived.system);
            }
            if (ext == u"chd")
                return systemById(QStringLiteral("psx")); // compressed: can't look inside, PS1 is most likely
            const DiscInfo disc = probeDisc(fi.absoluteFilePath());
            if (!disc.system.isEmpty()) {
                serial = disc.serial;
                return systemById(disc.system);
            }
            if (ext == u"bin" && fi.size() <= 16ll * 1024 * 1024)
                return systemById(QStringLiteral("genesis")); // Genesis carts are often .bin
            return nullptr;
        };

        // Folders that are currently unreachable (unplugged drive, offline share)
        // are left alone so their games aren't forgotten.
        QHash<qint64, QHash<QString, FileStamp>> stamps;
        for (const FolderRecord &folder : folders) {
            if (QFileInfo(folder.path).isDir())
                stamps.insert(folder.id, db.fileStamps(folder.id));
            else
                qCWarning(lcLibrary, "Folder not available, skipping: %s", qPrintable(folder.path));
        }

        QSet<QString> seen; // lower-cased paths of games still present
        const qint64 now = QDateTime::currentSecsSinceEpoch();
        db.beginTransaction();
        int done = 0;
        for (const Found &f : found) {
            if (m_cancel)
                break;

            const QString path = LibraryDb::normalizePath(f.file.absoluteFilePath());
            const qint64 size = f.file.size();
            const qint64 mtime = f.file.lastModified().toSecsSinceEpoch();
            const auto previous = stamps[f.folderId].constFind(path.toLower());
            const bool known = previous != stamps[f.folderId].cend();

            if (known && !force && previous->size == size && previous->mtime == mtime) {
                seen.insert(path.toLower());
            } else if (QString serial; const SystemInfo *system = classify(f.file, serial)) {
                seen.insert(path.toLower());
                GameRecord game;
                game.path = path;
                game.folderId = f.folderId;
                game.system = system->id;
                game.size = size;
                game.mtime = mtime;
                game.added = now;

                const DatFile *dat = datFor(system);
                const DatEntry *entry = nullptr;
                switch (system->media) {
                case MediaKind::Cartridge: {
                    if (!archived.member.isEmpty()) {
                        if (archived.hasCrc) {
                            game.crc = QStringLiteral("%1").arg(archived.crc, 8, 16, QLatin1Char('0')).toUpper();
                            if (dat)
                                entry = dat->find(archived.crc);
                        }
                        if (!entry && dat) // headered or byte-swapped dumps: try the file name
                            entry = dat->findByName(QFileInfo(archived.member).completeBaseName());
                        if (!entry && dat) {
                            const QString base = QFileInfo(archived.member).completeBaseName();
                            entry = dat->findByLooseName(base, preferredRegion(base));
                        }
                        break;
                    }
                    RomHash hash;
                    if (size <= 128ll * 1024 * 1024 && hashRom(path, hash)) {
                        if (dat) {
                            entry = dat->find(hash.full);
                            if (!entry && hash.hasHeader)
                                entry = dat->find(hash.headerless);
                        }
                        game.crc = QStringLiteral("%1").arg(hash.full, 8, 16, QLatin1Char('0')).toUpper();
                    }
                    // Bad or modified dumps (GoodTools sets): name them by title at least.
                    if (!entry && dat)
                        entry = dat->findByLooseName(f.file.completeBaseName(), preferredRegion(f.file.completeBaseName()));
                    break;
                }
                case MediaKind::Disc:
                    if (dat) {
                        if (!serial.isEmpty())
                            entry = dat->findBySerial(serial);
                        if (!entry) // Redump-named files: "Game (USA).cue"
                            entry = dat->findByName(f.file.completeBaseName());
                        if (!entry && !archived.member.isEmpty())
                            entry = dat->findByName(QFileInfo(archived.member).completeBaseName());
                        // Multi-disc games often share one serial in the database:
                        // fall back to the title and disc number.
                        if (!entry) {
                            const QString region = serial.startsWith(u"SCUS") || serial.startsWith(u"SLUS") ? QStringLiteral("USA")
                                                 : serial.startsWith(u"SCES") || serial.startsWith(u"SLES") ? QStringLiteral("Europe")
                                                 : serial.isEmpty() ? QString() : QStringLiteral("Japan");
                            entry = dat->findByLooseName(archived.member.isEmpty() ? f.file.completeBaseName()
                                                                                   : QFileInfo(archived.member).completeBaseName(),
                                                         region);
                        }
                    }
                    break;
                case MediaKind::Arcade:
                    if (dat)
                        entry = dat->findByRomName(f.file.completeBaseName());
                    break;
                }

                if (entry) {
                    game.databaseName = entry->name;
                    game.title = names::displayTitle(entry->name);
                    game.region = entry->region.isEmpty() ? names::region(entry->name) : entry->region;
                    ++result.identified;
                } else {
                    // Inside an archive the ROM's own name is usually the better one ("Super_Mario_64.zip").
                    const QString base = archived.member.isEmpty() || archived.member.endsWith(u".m3u")
                                             ? f.file.completeBaseName()
                                             : QFileInfo(archived.member).completeBaseName();
                    game.title = names::displayTitle(base);
                    game.region = names::region(base);
                }
                if (game.title.isEmpty())
                    game.title = f.file.completeBaseName();
                // Keep disc numbers: "Final Fantasy VII (Disc 2)".
                static const QRegularExpression discNo(QStringLiteral("\\((?:Disc|CD)\\s*(\\d+)"), QRegularExpression::CaseInsensitiveOption);
                if (const auto d = discNo.match(game.databaseName.isEmpty() ? (archived.member.isEmpty() ? f.file.completeBaseName() : archived.member)
                                                                             : game.databaseName);
                    d.hasMatch() && !game.title.contains(u"Disc"))
                    game.title += QStringLiteral(" (Disc %1)").arg(d.captured(1));

                if (db.upsertGame(game))
                    known ? ++result.updated : ++result.added;
                else
                    qCWarning(lcLibrary, "Couldn't save %s: %s", qPrintable(path), qPrintable(db.errorString()));
            }

            if (++done % 50 == 0) {
                db.commit();
                db.beginTransaction();
                emit progress(done, int(found.size()));
            }
        }

        // 3. Forget games whose files are gone (only after a complete scan).
        if (!m_cancel) {
            QStringList missing;
            for (const auto &folderStamps : std::as_const(stamps))
                for (auto it = folderStamps.cbegin(); it != folderStamps.cend(); ++it)
                    if (!seen.contains(it.key()))
                        missing << it.key();
            if (!missing.isEmpty()) {
                db.removeGames(missing); // path column is COLLATE NOCASE
                result.removed = int(missing.size());
            }
        }
        db.commit();
        emit progress(int(found.size()), int(found.size()));
    }

    qCInfo(lcLibrary, "Scan finished: %d added, %d updated, %d removed, %d identified", result.added,
           result.updated, result.removed, result.identified);
    m_running = false;
    emit finished(result);
}

} // namespace gt
