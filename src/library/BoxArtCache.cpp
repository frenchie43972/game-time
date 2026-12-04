#include "library/BoxArtCache.h"

#include "library/GameNames.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QLoggingCategory>
#include <QNetworkReply>
#include <QSaveFile>
#include <QUrl>

Q_DECLARE_LOGGING_CATEGORY(lcLibrary)

namespace gt {

namespace {
constexpr int kMaxConcurrent = 4;
constexpr int kMaxWidth = 400; // stored size; plenty for tiles and the details panel
const char kBaseUrl[] = "https://raw.githubusercontent.com/libretro-thumbnails/";
} // namespace

BoxArtCache::BoxArtCache(QString cacheDir, QObject *parent)
    : QObject(parent)
    , m_cacheDir(std::move(cacheDir))
{
    m_network.setTransferTimeout(20000);
}

QString BoxArtCache::basePath(const QString &systemId, const QString &databaseName) const
{
    return QStringLiteral("%1/%2/%3").arg(m_cacheDir, systemId, names::thumbnailFileName(databaseName));
}

QString BoxArtCache::cachedPath(const QString &systemId, const QString &databaseName) const
{
    if (databaseName.isEmpty())
        return {};
    const QString path = basePath(systemId, databaseName) + QStringLiteral(".jpg");
    return QFile::exists(path) ? path : QString();
}

bool BoxArtCache::isKnownMissing(const QString &systemId, const QString &databaseName) const
{
    return QFile::exists(basePath(systemId, databaseName) + QStringLiteral(".miss"));
}

QStringList BoxArtCache::candidateNames(const QString &databaseName)
{
    // Exact name first, then without revision/extra tags ("(Rev 1)", "(Beta)", ...).
    QStringList names{databaseName};
    const QString shorter = names::withoutExtraTags(databaseName);
    if (shorter != databaseName)
        names << shorter;
    return names;
}

void BoxArtCache::request(qint64 gameId, const QString &systemId, const QString &systemDatabaseName,
                          const QString &databaseName)
{
    if (databaseName.isEmpty() || systemDatabaseName.isEmpty())
        return;
    const QString key = systemId + u'/' + databaseName;
    if (m_pending.contains(key) || !cachedPath(systemId, databaseName).isEmpty()
        || isKnownMissing(systemId, databaseName))
        return;

    m_pending.insert(key);
    QString repo = systemDatabaseName;
    repo.replace(u' ', u'_');
    m_queue.enqueue({gameId, systemId, repo, databaseName, candidateNames(databaseName)});
    pump();
}

void BoxArtCache::pump()
{
    while (m_active < kMaxConcurrent && !m_queue.isEmpty())
        fetch(m_queue.dequeue());
}

void BoxArtCache::fetch(Job job)
{
    ++m_active;
    const QString name = names::thumbnailFileName(job.candidates.takeFirst());
    const QUrl url(QString::fromLatin1(kBaseUrl) + job.repo + QStringLiteral("/master/Named_Boxarts/")
                   + QString::fromLatin1(QUrl::toPercentEncoding(name + QStringLiteral(".png"))));

    QNetworkReply *reply = m_network.get(QNetworkRequest(url));
    connect(reply, &QNetworkReply::finished, this, [this, reply, job]() mutable {
        reply->deleteLater();
        --m_active;

        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QString key = job.systemId + u'/' + job.databaseName;
        const QString base = basePath(job.systemId, job.databaseName);

        if (reply->error() == QNetworkReply::NoError) {
            QImage image;
            if (image.loadFromData(reply->readAll())) {
                if (image.width() > kMaxWidth)
                    image = image.scaledToWidth(kMaxWidth, Qt::SmoothTransformation);
                QDir().mkpath(QFileInfo(base).absolutePath());
                QSaveFile out(base + QStringLiteral(".jpg"));
                if (out.open(QIODevice::WriteOnly) && image.convertToFormat(QImage::Format_RGB32).save(&out, "JPG", 88)
                    && out.commit()) {
                    m_pending.remove(key);
                    emit ready(job.gameId, base + QStringLiteral(".jpg"));
                    pump();
                    return;
                }
            }
        } else if (status == 404 && !job.candidates.isEmpty()) {
            m_queue.prepend(job); // try the next candidate name
            pump();
            return;
        }

        if (status == 404) {
            // Remember the miss so we don't ask again.
            QDir().mkpath(QFileInfo(base).absolutePath());
            QFile marker(base + QStringLiteral(".miss"));
            marker.open(QIODevice::WriteOnly);
        } else if (reply->error() != QNetworkReply::NoError) {
            qCDebug(lcLibrary, "Box art download failed for %s: %s", qPrintable(job.databaseName),
                    qPrintable(reply->errorString()));
        }
        m_pending.remove(key);
        pump();
    });
}

} // namespace gt
