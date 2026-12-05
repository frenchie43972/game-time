#pragma once

#include <QHash>
#include <QNetworkAccessManager>
#include <QObject>
#include <QQueue>
#include <QSet>
#include <QString>
#include <QStringList>

namespace gt {

// Downloads box art from the libretro-thumbnails project on GitHub and keeps
// a resized local copy: <cacheDir>/<system>/<name>.jpg. Misses are remembered
// (<name>.miss) so the network isn't asked again.
//
// Each system's list of available covers is fetched once (two GitHub API
// calls, kept for 30 days in <cacheDir>/<system>/.index) so a game whose exact
// name has no cover can still get the closest one: same title, preferably the
// same region. Games without a database name are looked up by file name. If the
// list can't be fetched, exact names are tried directly.
class BoxArtCache : public QObject {
    Q_OBJECT

public:
    explicit BoxArtCache(QString cacheDir, QObject *parent = nullptr);

    // Local file path if cached, otherwise empty. `name` is the game's database
    // name, or its file name (without extension) when it has none.
    QString cachedPath(const QString &systemId, const QString &name) const;
    bool isKnownMissing(const QString &systemId, const QString &name) const;

    // Fetches in the background; emits ready() on success.
    // `fileName` (the game's file name without extension) is tried when `name` has no cover.
    void request(qint64 gameId, const QString &systemId, const QString &systemDatabaseName, const QString &name,
                 const QString &fileName = QString());

    // Names to try when the cover list isn't available: exact, then without extra tags.
    static QStringList candidateNames(const QString &databaseName);
    // A system's available covers (file names without .png), indexed for lookup.
    struct CoverList {
        QSet<QString> names;
        QMultiHash<QString, QString> byTitle; // DatFile::looseKey -> names
        static CoverList from(const QStringList &names);
    };
    // The cover for a game: its exact name, without extra tags, then the
    // closest title, preferring its region. Empty if none.
    static QString pickThumbnail(const CoverList &covers, const QString &name);

signals:
    void ready(qint64 gameId, const QString &localPath);

private:
    struct Job {
        qint64 gameId;
        QString systemId;
        QString repo;
        QString name;
        QString fileName;
        QStringList candidates; // thumbnail names left to try
        int links = 0;          // symbolic links followed (the repos link duplicates)
    };
    struct Index {
        enum State { Missing, Loading, Ready, Failed } state = Missing;
        CoverList covers;
        QList<Job> waiting;
    };

    void pump();
    void fetch(Job job);
    void loadIndex(const QString &systemId, const QString &repo);
    void indexLoaded(const QString &systemId, const QStringList &names, bool ok);
    void enqueueResolved(Job job);
    void finishMiss(const Job &job);
    QString basePath(const QString &systemId, const QString &name) const;

    QString m_cacheDir;
    QNetworkAccessManager m_network;
    QQueue<Job> m_queue;
    QSet<QString> m_pending; // system/name keys queued or in flight
    QHash<QString, Index> m_indexes; // by system id
    int m_active = 0;
};

} // namespace gt
