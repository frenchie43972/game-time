#include "library/LibraryDb.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

namespace gt {

namespace {
constexpr int kSchemaVersion = 1;
}

LibraryDb::LibraryDb(const QString &connectionName)
    : m_connection(connectionName)
{
}

LibraryDb::~LibraryDb()
{
    if (QSqlDatabase::contains(m_connection)) {
        { QSqlDatabase d = QSqlDatabase::database(m_connection, false); d.close(); }
        QSqlDatabase::removeDatabase(m_connection);
    }
}

QSqlDatabase LibraryDb::db() const
{
    return QSqlDatabase::database(m_connection, false);
}

bool LibraryDb::exec(const QString &sql)
{
    QSqlQuery q(db());
    if (!q.exec(sql)) {
        m_error = q.lastError().text();
        return false;
    }
    return true;
}

bool LibraryDb::open(const QString &file)
{
    QDir().mkpath(QFileInfo(file).absolutePath());
    QSqlDatabase d = QSqlDatabase::contains(m_connection)
                         ? QSqlDatabase::database(m_connection, false)
                         : QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connection);
    d.setDatabaseName(file);
    d.setConnectOptions(QStringLiteral("QSQLITE_BUSY_TIMEOUT=5000"));
    if (!d.open()) {
        m_error = d.lastError().text();
        return false;
    }

    if (!exec(QStringLiteral("PRAGMA journal_mode=WAL")) || !exec(QStringLiteral("PRAGMA foreign_keys=ON")))
        return false;

    QSqlQuery version(d);
    version.exec(QStringLiteral("PRAGMA user_version"));
    const int current = version.next() ? version.value(0).toInt() : 0;
    if (current >= kSchemaVersion)
        return true;

    const QStringList schema = {
        QStringLiteral("CREATE TABLE IF NOT EXISTS folders ("
                       " id INTEGER PRIMARY KEY,"
                       " path TEXT NOT NULL UNIQUE COLLATE NOCASE)"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS games ("
                       " id INTEGER PRIMARY KEY,"
                       " path TEXT NOT NULL UNIQUE COLLATE NOCASE,"
                       " folder_id INTEGER REFERENCES folders(id) ON DELETE CASCADE,"
                       " system TEXT NOT NULL,"
                       " title TEXT NOT NULL,"
                       " db_name TEXT,"
                       " region TEXT,"
                       " crc TEXT,"
                       " size INTEGER NOT NULL DEFAULT 0,"
                       " mtime INTEGER NOT NULL DEFAULT 0,"
                       " favorite INTEGER NOT NULL DEFAULT 0,"
                       " last_played INTEGER NOT NULL DEFAULT 0,"
                       " play_seconds INTEGER NOT NULL DEFAULT 0,"
                       " play_count INTEGER NOT NULL DEFAULT 0,"
                       " added INTEGER NOT NULL DEFAULT 0)"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS games_folder ON games(folder_id)"),
        QStringLiteral("PRAGMA user_version = %1").arg(kSchemaVersion),
    };
    for (const QString &sql : schema)
        if (!exec(sql))
            return false;
    return true;
}

QString LibraryDb::normalizePath(const QString &path)
{
    return QDir::cleanPath(QDir::fromNativeSeparators(QFileInfo(path).absoluteFilePath()));
}

// --- Folders -------------------------------------------------------------------

QList<FolderRecord> LibraryDb::folders()
{
    QList<FolderRecord> out;
    QSqlQuery q(db());
    q.exec(QStringLiteral("SELECT id, path FROM folders ORDER BY path"));
    while (q.next())
        out.append({q.value(0).toLongLong(), q.value(1).toString()});
    return out;
}

qint64 LibraryDb::addFolder(const QString &path)
{
    const QString normalized = normalizePath(path);
    QSqlQuery q(db());
    q.prepare(QStringLiteral("INSERT OR IGNORE INTO folders(path) VALUES(?)"));
    q.addBindValue(normalized);
    q.exec();
    q.prepare(QStringLiteral("SELECT id FROM folders WHERE path = ?"));
    q.addBindValue(normalized);
    return q.exec() && q.next() ? q.value(0).toLongLong() : 0;
}

void LibraryDb::removeFolder(qint64 id)
{
    QSqlQuery q(db());
    q.prepare(QStringLiteral("DELETE FROM folders WHERE id = ?"));
    q.addBindValue(id);
    q.exec();
}

// --- Games ---------------------------------------------------------------------

QList<GameRecord> LibraryDb::games()
{
    QList<GameRecord> out;
    QSqlQuery q(db());
    q.setForwardOnly(true);
    q.exec(QStringLiteral(
        "SELECT id, path, folder_id, system, title, db_name, region, crc, size, mtime,"
        " favorite, last_played, play_seconds, play_count, added FROM games"));
    while (q.next()) {
        GameRecord g;
        g.id = q.value(0).toLongLong();
        g.path = q.value(1).toString();
        g.folderId = q.value(2).toLongLong();
        g.system = q.value(3).toString();
        g.title = q.value(4).toString();
        g.databaseName = q.value(5).toString();
        g.region = q.value(6).toString();
        g.crc = q.value(7).toString();
        g.size = q.value(8).toLongLong();
        g.mtime = q.value(9).toLongLong();
        g.favorite = q.value(10).toBool();
        g.lastPlayed = q.value(11).toLongLong();
        g.playSeconds = q.value(12).toLongLong();
        g.playCount = q.value(13).toInt();
        g.added = q.value(14).toLongLong();
        out.append(g);
    }
    return out;
}

qint64 LibraryDb::gameIdForPath(const QString &path)
{
    QSqlQuery q(db());
    q.prepare(QStringLiteral("SELECT id FROM games WHERE path = ?"));
    q.addBindValue(normalizePath(path));
    return q.exec() && q.next() ? q.value(0).toLongLong() : 0;
}

QHash<QString, FileStamp> LibraryDb::fileStamps(qint64 folderId)
{
    QHash<QString, FileStamp> out;
    QSqlQuery q(db());
    q.setForwardOnly(true);
    q.prepare(QStringLiteral("SELECT path, size, mtime FROM games WHERE folder_id = ?"));
    q.addBindValue(folderId);
    if (q.exec())
        while (q.next())
            out.insert(q.value(0).toString().toLower(), {q.value(1).toLongLong(), q.value(2).toLongLong()});
    return out;
}

bool LibraryDb::upsertGame(const GameRecord &g)
{
    QSqlQuery q(db());
    q.prepare(QStringLiteral(
        "INSERT INTO games(path, folder_id, system, title, db_name, region, crc, size, mtime, added)"
        " VALUES(?, ?, ?, ?, ?, ?, ?, ?, ?, ?)"
        " ON CONFLICT(path) DO UPDATE SET folder_id = excluded.folder_id, system = excluded.system,"
        " title = excluded.title, db_name = excluded.db_name, region = excluded.region, crc = excluded.crc,"
        " size = excluded.size, mtime = excluded.mtime"));
    q.addBindValue(normalizePath(g.path));
    q.addBindValue(g.folderId);
    q.addBindValue(g.system);
    q.addBindValue(g.title);
    q.addBindValue(g.databaseName);
    q.addBindValue(g.region);
    q.addBindValue(g.crc);
    q.addBindValue(g.size);
    q.addBindValue(g.mtime);
    q.addBindValue(g.added ? g.added : QDateTime::currentSecsSinceEpoch());
    if (!q.exec()) {
        m_error = q.lastError().text();
        return false;
    }
    return true;
}

void LibraryDb::removeGames(const QStringList &paths)
{
    QSqlQuery q(db());
    q.prepare(QStringLiteral("DELETE FROM games WHERE path = ?"));
    for (const QString &p : paths) {
        q.addBindValue(p);
        q.exec();
    }
}

void LibraryDb::setFavorite(qint64 id, bool favorite)
{
    QSqlQuery q(db());
    q.prepare(QStringLiteral("UPDATE games SET favorite = ? WHERE id = ?"));
    q.addBindValue(favorite ? 1 : 0);
    q.addBindValue(id);
    q.exec();
}

void LibraryDb::recordPlay(qint64 id, qint64 when, qint64 seconds, bool newSession)
{
    QSqlQuery q(db());
    q.prepare(QStringLiteral("UPDATE games SET last_played = ?, play_seconds = play_seconds + ?,"
                             " play_count = play_count + ? WHERE id = ?"));
    q.addBindValue(when);
    q.addBindValue(seconds);
    q.addBindValue(newSession ? 1 : 0);
    q.addBindValue(id);
    q.exec();
}

bool LibraryDb::beginTransaction()
{
    return db().transaction();
}

bool LibraryDb::commit()
{
    return db().commit();
}

} // namespace gt
