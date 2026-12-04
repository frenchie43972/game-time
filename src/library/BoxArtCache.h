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
class BoxArtCache : public QObject {
    Q_OBJECT

public:
    explicit BoxArtCache(QString cacheDir, QObject *parent = nullptr);

    // Local file path if cached, otherwise empty.
    QString cachedPath(const QString &systemId, const QString &databaseName) const;
    bool isKnownMissing(const QString &systemId, const QString &databaseName) const;

    // Fetches in the background; emits ready() on success.
    void request(qint64 gameId, const QString &systemId, const QString &systemDatabaseName,
                 const QString &databaseName);

    static QStringList candidateNames(const QString &databaseName);

signals:
    void ready(qint64 gameId, const QString &localPath);

private:
    struct Job {
        qint64 gameId;
        QString systemId;
        QString repo;
        QString databaseName;
        QStringList candidates;
    };

    void pump();
    void fetch(Job job);
    QString basePath(const QString &systemId, const QString &databaseName) const;

    QString m_cacheDir;
    QNetworkAccessManager m_network;
    QQueue<Job> m_queue;
    QSet<QString> m_pending; // system/name keys queued or in flight
    int m_active = 0;
};

} // namespace gt
