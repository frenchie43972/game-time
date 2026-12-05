#include "LibraryController.h"

#include "GameController.h"
#include "core/Paths.h"
#include "cheats/CheatLibrary.h"
#include "library/Archive.h"
#include "library/Bios.h"
#include "library/DiscSet.h"
#include "library/Systems.h"

#include <QDateTime>
#include <QNetworkReply>
#include <QSaveFile>
#include <thread>
#include <QFileInfo>

#include <algorithm>
#include <utility>
#include <QDesktopServices>
#include <QDir>
#include <QProcess>
#include <QJSEngine>
#include <QLocale>
#include <QUrl>

LibraryController *LibraryController::s_instance = nullptr;

LibraryController::LibraryController(GameController *gameController, QObject *parent)
    : QObject(parent)
    , m_gameController(gameController)
    , m_scanner(gt::paths::libraryFile(), gt::paths::databaseDir())
    , m_datDownloader(gt::paths::databaseDir())
    , m_boxArt(gt::paths::thumbnailsDir())
{
    Q_ASSERT(!s_instance);
    s_instance = this;

    connect(&m_scanner, &gt::LibraryScanner::progress, this, [this](int done, int total) {
        m_scanDone = done;
        m_scanTotal = total;
        emit scanProgressChanged();
        setBusyText(total > 0 ? QStringLiteral("Scanning games… %1 / %2").arg(done).arg(total)
                              : QStringLiteral("Looking for games…"));
    });
    connect(&m_scanner, &gt::LibraryScanner::finished, this, [this](gt::LibraryScanner::Result r) {
        setBusyText({});
        reload();
        if (r.added || r.removed)
            emit message(QStringLiteral("Library updated: %1 added, %2 removed").arg(r.added).arg(r.removed));
        if (m_rescanQueued) {
            m_rescanQueued = false;
            startScan(std::exchange(m_forceQueued, false));
        }
    });
    connect(&m_datDownloader, &gt::DatDownloader::finished, this, [this](int, int failed) {
        if (failed > 0)
            emit message(QStringLiteral("Couldn't download %1 game database(s). Games will be named from file names.")
                             .arg(failed));
        setBusyText(QStringLiteral("Looking for games…"));
        m_scanner.start(m_folders, std::exchange(m_forceQueued, false));
    });
    connect(&m_boxArt, &gt::BoxArtCache::ready, this,
            [this](qint64 id, const QString &path) { m_games.setBoxArt(id, path); });

    connect(gameController, &GameController::gameStarted, this, &LibraryController::onGameStarted);
    connect(gameController, &GameController::gameStopped, this, &LibraryController::onGameStopped);
}

LibraryController::~LibraryController()
{
    m_scanner.cancel();
    s_instance = nullptr;
}

LibraryController *LibraryController::create(QQmlEngine *, QJSEngine *)
{
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    return s_instance;
}

bool LibraryController::open()
{
    if (!m_db.open(gt::paths::libraryFile())) {
        qWarning("Couldn't open the game library: %s", qPrintable(m_db.errorString()));
        return false;
    }
    reload();
    if (!m_folders.isEmpty())
        startScan(false); // pick up files added since last time
    return true;
}

void LibraryController::reload()
{
    m_folders = m_db.folders();
    QList<GameListModel::Item> items;
    // Multi-disc games are listed once; playing one starts all its discs.
    const QList<gt::DiscSet> sets = gt::groupDiscSets(m_db.games());
    items.reserve(sets.size());
    m_discSets.clear();
    QList<const gt::GameRecord *> needArt;
    for (const gt::DiscSet &set : sets) {
        const gt::GameRecord &g = set.first;
        items.append({g, m_boxArt.cachedPath(g.system, coverName(g))});
        if (items.last().boxArt.isEmpty())
            needArt << &g;
        if (set.discs.size() > 1) {
            QStringList paths;
            for (const gt::GameRecord &d : set.discs)
                paths << d.path;
            m_discSets.insert(g.id, paths);
        }
    }
    m_games.setItems(std::move(items));
    // Fetch every missing cover in the background, not just the ones scrolled
    // to: misses are remembered, so this only costs anything the first time.
    for (const gt::GameRecord *g : std::as_const(needArt))
        if (const gt::SystemInfo *system = gt::systemById(g->system))
            m_boxArt.request(g->id, system->id, system->databaseName, coverName(*g),
                             QFileInfo(g->path).completeBaseName());
    emit foldersChanged();
    emit countsChanged();
}

// --- Folders and scanning --------------------------------------------------------

void LibraryController::addFolder(const QString &pathOrUrl)
{
    const QUrl url(pathOrUrl);
    const QString path = url.isLocalFile() ? url.toLocalFile() : pathOrUrl;
    if (!QFileInfo(path).isDir()) {
        emit message(QStringLiteral("Folder not found: %1").arg(path));
        return;
    }
    m_db.addFolder(path);
    m_folders = m_db.folders();
    emit foldersChanged();
    startScan(false);
}

void LibraryController::removeFolder(qint64 folderId)
{
    if (m_scanner.isRunning())
        m_scanner.cancel();
    m_db.removeFolder(folderId);
    reload();
}

void LibraryController::rescan()
{
    startScan(false);
}

void LibraryController::updateDatabases()
{
    startScan(true);
}

void LibraryController::startScan(bool force)
{
    if (m_folders.isEmpty())
        return;
    if (m_scanner.isRunning() || m_datDownloader.isBusy()) {
        m_rescanQueued = true;
        m_forceQueued = m_forceQueued || force;
        return;
    }

    // Make sure the game databases are here first (downloaded once, or again when forced).
    QStringList names;
    for (const gt::SystemInfo &s : gt::systems())
        if (!s.databaseName.isEmpty())
            names << s.datPath();
    m_forceQueued = force;
    m_scanDone = m_scanTotal = 0;
    emit scanProgressChanged();
    setBusyText(force ? QStringLiteral("Updating game databases…") : QStringLiteral("Preparing…"));
    m_datDownloader.download(names, force);
    downloadCheatLibrary(force);
}

// libretro's cheat collection (~40 MB), fetched once and refreshed with the game
// databases. Games load their cheats from it the first time they start.
void LibraryController::downloadCheatLibrary(bool force)
{
    if (m_cheatDownloadBusy || (!force && gt::cheatlibrary::isInstalled()))
        return;
    m_cheatDownloadBusy = true;
    QNetworkRequest request{QUrl(gt::cheatlibrary::downloadUrl())};
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("GameTime"));
    QNetworkReply *reply = m_network.get(request);
    const QString zipPath = gt::paths::dataRoot() + QStringLiteral("/cheat-library.zip");
    auto file = std::make_shared<QSaveFile>(zipPath);
    if (!file->open(QIODevice::WriteOnly)) {
        reply->abort();
        m_cheatDownloadBusy = false;
        return;
    }
    connect(reply, &QNetworkReply::readyRead, this, [reply, file] { file->write(reply->readAll()); });
    connect(reply, &QNetworkReply::finished, this, [this, reply, file, zipPath] {
        reply->deleteLater();
        file->write(reply->readAll());
        if (reply->error() != QNetworkReply::NoError || !file->commit()) {
            m_cheatDownloadBusy = false;
            emit message(QStringLiteral("Couldn't download the cheat library: %1").arg(reply->errorString()));
            return;
        }
        std::thread([this, zipPath] {
            const QString dir = gt::cheatlibrary::libraryDir();
            QDir(dir).removeRecursively();
            QString error;
            // tar reports an error for a few oddly named entries in libretro's zip but
            // unpacks everything else: judge by what arrived.
            const bool ok = gt::extractArchive(zipPath, dir, &error)
                            || QDir(dir).entryList(QDir::Dirs | QDir::NoDotAndDotDot).size() >= 10;
            if (ok) {
                QFile marker(dir + QStringLiteral("/.installed"));
                marker.open(QIODevice::WriteOnly);
            }
            QFile::remove(zipPath);
            QMetaObject::invokeMethod(this, [this, ok, error] {
                m_cheatDownloadBusy = false;
                emit message(ok ? QStringLiteral("Cheat library downloaded: cheats load automatically when a game starts")
                                : QStringLiteral("Couldn't unpack the cheat library: %1").arg(error));
            });
        }).detach();
    });
}

void LibraryController::setBusyText(const QString &text)
{
    if (text == m_busyText)
        return;
    m_busyText = text;
    emit busyChanged();
}

// --- Games -------------------------------------------------------------------------

void LibraryController::setFavorite(qint64 gameId, bool favorite)
{
    m_db.setFavorite(gameId, favorite);
    m_games.setFavorite(gameId, favorite);
    emit countsChanged();
}

void LibraryController::play(qint64 gameId)
{
    if (const GameListModel::Item *item = m_games.item(gameId))
        m_gameController->openRom(item->game.path, item->game.system, item->game.databaseName,
                                  m_discSets.value(gameId));
}

void LibraryController::requestBoxArt(qint64 gameId)
{
    const GameListModel::Item *item = m_games.item(gameId);
    if (!item || !item->boxArt.isEmpty())
        return;
    const gt::SystemInfo *system = gt::systemById(item->game.system);
    if (system)
        m_boxArt.request(gameId, system->id, system->databaseName, coverName(item->game),
                         QFileInfo(item->game.path).completeBaseName());
}

// Covers are looked up by database name, or by file name for unidentified games.
QString LibraryController::coverName(const gt::GameRecord &game)
{
    return game.databaseName.isEmpty() ? QFileInfo(game.path).completeBaseName() : game.databaseName;
}

void LibraryController::onGameStarted(const QString &path)
{
    const qint64 id = m_db.gameIdForPath(path);
    if (id == 0)
        return;
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    m_db.recordPlay(id, now, 0, true);
    if (const GameListModel::Item *item = m_games.item(id))
        m_games.setPlayStats(id, now, item->game.playSeconds, item->game.playCount + 1);
    emit countsChanged();
}

void LibraryController::onGameStopped(const QString &path, qint64 seconds)
{
    const qint64 id = m_db.gameIdForPath(path);
    if (id == 0)
        return;
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    m_db.recordPlay(id, now, seconds, false);
    if (const GameListModel::Item *item = m_games.item(id))
        m_games.setPlayStats(id, now, item->game.playSeconds + seconds, item->game.playCount);
}

void LibraryController::showInFolder(const QString &path) const
{
    // Opens Explorer with the file selected.
    QProcess::startDetached(QStringLiteral("explorer.exe"),
                            {QStringLiteral("/select,"), QDir::toNativeSeparators(path)});
}

void LibraryController::openDataFolder() const
{
    QDesktopServices::openUrl(QUrl::fromLocalFile(gt::paths::dataRoot()));
}

void LibraryController::openBiosFolder() const
{
    QDesktopServices::openUrl(QUrl::fromLocalFile(gt::paths::ensureDir(gt::paths::biosDir())));
}

void LibraryController::importBios(const QVariantList &urls)
{
    QStringList files;
    for (const QVariant &v : urls) {
        const QUrl url = v.toUrl();
        files << (url.isLocalFile() ? url.toLocalFile() : v.toString());
    }
    QStringList skipped;
    const QStringList saved = gt::importBios(files, gt::paths::biosDir(), &skipped);
    if (!saved.isEmpty())
        emit message(QStringLiteral("Added BIOS: %1").arg(saved.join(u", ")));
    if (!skipped.isEmpty())
        emit message(QStringLiteral("Not a BIOS Game Time knows: %1").arg(skipped.join(u", ")));
    emit biosChanged();
}

QVariantList LibraryController::bios() const
{
    QVariantList list;
    const QString dir = gt::paths::biosDir();
    for (const gt::BiosRequirement &req : gt::biosRequirements()) {
        const gt::BiosStatus st = gt::checkBios(req, dir);
        const gt::SystemInfo *system = gt::systemById(req.systemId);
        QStringList accepted;
        for (const gt::BiosFile &f : req.files)
            accepted << QStringLiteral("%1 (%2)").arg(f.fileName, f.label);
        list.append(QVariantMap{
            {"system", system ? system->name : req.systemId},
            {"color", system ? system->color : QString()},
            {"description", req.description},
            {"state", st.state == gt::BiosState::Ready ? "ready"
                      : st.state == gt::BiosState::Unverified ? "unverified" : "missing"},
            {"file", st.foundFile},
            {"accepted", accepted.join(u", ")},
        });
    }
    return list;
}

QString LibraryController::dataDir() const
{
    return QDir::toNativeSeparators(gt::paths::dataRoot());
}

// --- Properties ----------------------------------------------------------------------

QVariantList LibraryController::systems() const
{
    QHash<QString, int> counts;
    for (const auto &item : m_games.allItems())
        ++counts[item.game.system];

    QVariantList list;
    for (const gt::SystemInfo &s : gt::systems())
        list.append(QVariantMap{
            {"id", s.id}, {"name", s.name}, {"shortName", s.shortName}, {"maker", s.maker},
            {"year", s.year}, {"color", s.color}, {"count", counts.value(s.id)}});
    return list;
}

QVariantList LibraryController::folders() const
{
    QVariantList list;
    for (const gt::FolderRecord &f : m_folders)
        list.append(QVariantMap{{"id", f.id}, {"path", QDir::toNativeSeparators(f.path)},
                                {"available", QFileInfo(f.path).isDir()}});
    return list;
}

int LibraryController::favoriteCount() const
{
    return int(std::count_if(m_games.allItems().cbegin(), m_games.allItems().cend(),
                             [](const auto &i) { return i.game.favorite; }));
}

int LibraryController::recentCount() const
{
    return int(std::count_if(m_games.allItems().cbegin(), m_games.allItems().cend(),
                             [](const auto &i) { return i.game.lastPlayed > 0; }));
}

QString LibraryController::formatPlaytime(qint64 seconds) const
{
    if (seconds < 60)
        return seconds > 0 ? QStringLiteral("Under a minute") : QStringLiteral("Not played yet");
    const qint64 hours = seconds / 3600;
    const qint64 minutes = (seconds % 3600) / 60;
    return hours > 0 ? QStringLiteral("%1 h %2 min").arg(hours).arg(minutes) : QStringLiteral("%1 min").arg(minutes);
}

QString LibraryController::formatLastPlayed(qint64 epochSeconds) const
{
    if (epochSeconds <= 0)
        return QStringLiteral("Never");
    const QDateTime when = QDateTime::fromSecsSinceEpoch(epochSeconds);
    const qint64 days = when.date().daysTo(QDate::currentDate());
    if (days == 0)
        return QStringLiteral("Today, ") + QLocale().toString(when.time(), QLocale::ShortFormat);
    if (days == 1)
        return QStringLiteral("Yesterday");
    if (days < 7)
        return QStringLiteral("%1 days ago").arg(days);
    return QLocale().toString(when.date(), QLocale::ShortFormat);
}
