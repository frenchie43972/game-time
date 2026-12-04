#include "library/LibraryScanner.h"

#include "library/DatFile.h"
#include "library/GameNames.h"
#include "library/Systems.h"

#include <QDateTime>
#include <QDirIterator>
#include <QFileInfo>
#include <QLoggingCategory>
#include <QSet>

#include <map>
#include <memory>

Q_LOGGING_CATEGORY(lcLibrary, "gametime.library")

namespace gt {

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

        // 1. Find every game file in every folder.
        struct Found {
            qint64 folderId;
            QFileInfo file;
            const SystemInfo *system;
        };
        QList<Found> found;
        QSet<QString> seen; // lower-cased paths
        const QStringList patterns = [] {
            QStringList p;
            for (const QString &ext : allGameExtensions())
                p << QStringLiteral("*.") + ext;
            return p;
        }();

        for (const FolderRecord &folder : folders) {
            QDirIterator it(folder.path, patterns, QDir::Files, QDirIterator::Subdirectories);
            while (it.hasNext() && !m_cancel) {
                const QFileInfo fi(it.next());
                const SystemInfo *system = systemForExtension(fi.suffix());
                const QString key = LibraryDb::normalizePath(fi.absoluteFilePath()).toLower();
                if (system && !seen.contains(key)) {
                    seen.insert(key);
                    found.append({folder.id, fi, system});
                }
            }
        }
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

        // Folders that are currently unreachable (unplugged drive, offline share)
        // are left alone so their games aren't forgotten.
        QHash<qint64, QHash<QString, FileStamp>> stamps;
        for (const FolderRecord &folder : folders) {
            if (QFileInfo(folder.path).isDir())
                stamps.insert(folder.id, db.fileStamps(folder.id));
            else
                qCWarning(lcLibrary, "Folder not available, skipping: %s", qPrintable(folder.path));
        }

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

            if (force || !known || previous->size != size || previous->mtime != mtime) {
                GameRecord game;
                game.path = path;
                game.folderId = f.folderId;
                game.system = f.system->id;
                game.size = size;
                game.mtime = mtime;
                game.added = now;

                RomHash hash;
                const DatEntry *entry = nullptr;
                const bool hashable = !f.system->databaseName.isEmpty() && size <= 128ll * 1024 * 1024;
                if (hashable && hashRom(path, hash)) {
                    if (const DatFile *dat = datFor(f.system)) {
                        entry = dat->find(hash.full);
                        if (!entry && hash.hasHeader)
                            entry = dat->find(hash.headerless);
                    }
                    game.crc = QStringLiteral("%1").arg(hash.full, 8, 16, QLatin1Char('0')).toUpper();
                }

                if (entry) {
                    game.databaseName = entry->name;
                    game.title = names::displayTitle(entry->name);
                    game.region = entry->region.isEmpty() ? names::region(entry->name) : entry->region;
                    ++result.identified;
                } else {
                    const QString base = f.file.completeBaseName();
                    game.title = names::displayTitle(base);
                    game.region = names::region(base);
                }
                if (game.title.isEmpty())
                    game.title = f.file.completeBaseName();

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
