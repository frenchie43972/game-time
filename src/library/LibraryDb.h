#pragma once

#include <QHash>
#include <QList>
#include <QSqlDatabase>
#include <QString>

namespace gt {

struct FolderRecord {
    qint64 id = 0;
    QString path;
};

struct GameRecord {
    qint64 id = 0;
    QString path;          // absolute, forward slashes
    qint64 folderId = 0;
    QString system;        // SystemInfo::id
    QString title;         // display title
    QString databaseName;  // No-Intro name when identified (used for box art)
    QString region;
    QString crc;           // hex, matched CRC (or full-file CRC when unidentified)
    qint64 size = 0;
    qint64 mtime = 0;      // file modification time, seconds since epoch
    bool favorite = false;
    qint64 lastPlayed = 0; // seconds since epoch, 0 = never
    qint64 playSeconds = 0;
    int playCount = 0;
    qint64 added = 0;
};

struct FileStamp {
    qint64 size = 0;
    qint64 mtime = 0;
};

// SQLite-backed game library. Each instance owns one connection, so give the
// UI thread and the scanner thread their own instances.
class LibraryDb {
public:
    explicit LibraryDb(const QString &connectionName);
    ~LibraryDb();

    LibraryDb(const LibraryDb &) = delete;
    LibraryDb &operator=(const LibraryDb &) = delete;

    bool open(const QString &file);
    QString errorString() const { return m_error; }

    QList<FolderRecord> folders();
    qint64 addFolder(const QString &path); // existing id if already present
    void removeFolder(qint64 id);          // also removes its games

    QList<GameRecord> games();
    qint64 gameIdForPath(const QString &path);
    QHash<QString, FileStamp> fileStamps(qint64 folderId);

    // Inserts or updates by path. Keeps favorite and play statistics.
    bool upsertGame(const GameRecord &game);
    void removeGames(const QStringList &paths);
    void setFavorite(qint64 id, bool favorite);
    // Marks a game as played now; seconds is added to the total playtime.
    void recordPlay(qint64 id, qint64 when, qint64 seconds, bool newSession);

    bool beginTransaction();
    bool commit();

    static QString normalizePath(const QString &path);

private:
    QSqlDatabase db() const;
    bool exec(const QString &sql);

    QString m_connection;
    QString m_error;
};

} // namespace gt
