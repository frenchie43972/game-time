#include "library/BoxArtCache.h"

#include "library/DatFile.h"
#include "library/GameNames.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QNetworkReply>
#include <QSaveFile>
#include <QUrl>

#include <memory>

Q_DECLARE_LOGGING_CATEGORY(lcLibrary)

namespace gt {

namespace {
constexpr int kMaxConcurrent = 4;
constexpr int kMaxWidth = 400; // stored size; plenty for tiles and the details panel
constexpr qint64 kIndexMaxAgeSecs = 30ll * 24 * 3600;
const char kBaseUrl[] = "https://raw.githubusercontent.com/libretro-thumbnails/";
const char kApiUrl[] = "https://api.github.com/repos/libretro-thumbnails/";

QNetworkRequest apiRequest(const QString &url)
{
    QNetworkRequest request{QUrl(url)};
    request.setRawHeader("User-Agent", "GameTime");
    request.setRawHeader("Accept", "application/vnd.github+json");
    return request;
}
} // namespace

BoxArtCache::BoxArtCache(QString cacheDir, QObject *parent)
    : QObject(parent)
    , m_cacheDir(std::move(cacheDir))
{
    m_network.setTransferTimeout(30000);
}

QString BoxArtCache::basePath(const QString &systemId, const QString &name) const
{
    return QStringLiteral("%1/%2/%3").arg(m_cacheDir, systemId, names::thumbnailFileName(name));
}

QString BoxArtCache::cachedPath(const QString &systemId, const QString &name) const
{
    if (name.isEmpty())
        return {};
    const QString path = basePath(systemId, name) + QStringLiteral(".jpg");
    return QFile::exists(path) ? path : QString();
}

bool BoxArtCache::isKnownMissing(const QString &systemId, const QString &name) const
{
    return QFile::exists(basePath(systemId, name) + QStringLiteral(".miss"));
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

BoxArtCache::CoverList BoxArtCache::CoverList::from(const QStringList &names)
{
    CoverList list;
    list.names = QSet<QString>(names.cbegin(), names.cend());
    for (const QString &n : names)
        list.byTitle.insert(DatFile::looseKey(n), n);
    return list;
}

QString BoxArtCache::pickThumbnail(const CoverList &covers, const QString &name)
{
    const QSet<QString> &available = covers.names;
    for (const QString &candidate : candidateNames(name)) {
        const QString file = names::thumbnailFileName(candidate);
        if (available.contains(file))
            return file;
    }
    const QString key = DatFile::looseKey(name);
    if (key.isEmpty())
        return {};
    const QString region = names::region(name);
    QString best;
    int bestScore = -1;
    for (auto it = covers.byTitle.constFind(key); it != covers.byTitle.cend() && it.key() == key; ++it) {
        const QString &file = it.value();
        const QString lower = file.toLower();
        const QString r = names::region(file);
        int score = 10;
        if (!region.isEmpty() && r == region)
            score += 20;
        else if (r.contains(u"USA") || r.contains(u"World"))
            score += 10;
        if (lower.contains(u"(beta") || lower.contains(u"(proto") || lower.contains(u"(demo")
            || lower.contains(u"(sample") || lower.contains(u"(hack"))
            score -= 25; // a real box from another region beats a prototype's
        if (score > bestScore || (score == bestScore && (file.size() < best.size()
                                                         || (file.size() == best.size() && file < best)))) {
            best = file;
            bestScore = score;
        }
    }
    return best;
}

void BoxArtCache::request(qint64 gameId, const QString &systemId, const QString &systemDatabaseName,
                          const QString &name, const QString &fileName)
{
    if (name.isEmpty() || systemDatabaseName.isEmpty())
        return;
    const QString key = systemId + u'/' + name;
    if (m_pending.contains(key) || !cachedPath(systemId, name).isEmpty() || isKnownMissing(systemId, name))
        return;

    m_pending.insert(key);
    QString repo = systemDatabaseName;
    repo.replace(u' ', u'_');
    Job job{gameId, systemId, repo, name, fileName == name ? QString() : fileName, {}};

    Index &index = m_indexes[systemId];
    switch (index.state) {
    case Index::Ready:
    case Index::Failed:
        enqueueResolved(std::move(job));
        break;
    case Index::Loading:
        index.waiting.append(std::move(job));
        break;
    case Index::Missing:
        index.waiting.append(std::move(job));
        loadIndex(systemId, repo);
        break;
    }
}

// Picks the thumbnail name(s) to download for a job and queues it.
void BoxArtCache::enqueueResolved(Job job)
{
    const Index &index = m_indexes[job.systemId];
    if (index.state == Index::Ready) {
        QString file = pickThumbnail(index.covers, job.name);
        if (file.isEmpty() && !job.fileName.isEmpty())
            file = pickThumbnail(index.covers, job.fileName);
        if (file.isEmpty()) {
            finishMiss(job);
            return;
        }
        job.candidates = {file};
    } else {
        job.candidates.clear();
        for (const QString &c : candidateNames(job.name))
            job.candidates << names::thumbnailFileName(c);
    }
    m_queue.enqueue(std::move(job));
    pump();
}

void BoxArtCache::finishMiss(const Job &job)
{
    const QString base = basePath(job.systemId, job.name);
    QDir().mkpath(QFileInfo(base).absolutePath());
    QFile marker(base + QStringLiteral(".miss"));
    marker.open(QIODevice::WriteOnly);
    m_pending.remove(job.systemId + u'/' + job.name);
}

void BoxArtCache::loadIndex(const QString &systemId, const QString &repo)
{
    Index &index = m_indexes[systemId];
    index.state = Index::Loading;

    const QString file = QStringLiteral("%1/%2/.index").arg(m_cacheDir, systemId);
    const QFileInfo info(file);
    if (info.exists() && info.lastModified().secsTo(QDateTime::currentDateTime()) < kIndexMaxAgeSecs) {
        QFile in(file);
        if (in.open(QIODevice::ReadOnly | QIODevice::Text)) {
            const QStringList names = QString::fromUtf8(in.readAll()).split(u'\n', Qt::SkipEmptyParts);
            if (!names.isEmpty()) {
                indexLoaded(systemId, names, true);
                return;
            }
        }
    }

    // The repository's top folder, then the Named_Boxarts folder inside it.
    QNetworkReply *top = m_network.get(apiRequest(QString::fromLatin1(kApiUrl) + repo + QStringLiteral("/git/trees/master")));
    connect(top, &QNetworkReply::finished, this, [this, top, systemId, repo, file] {
        top->deleteLater();
        QString sha;
        if (top->error() == QNetworkReply::NoError)
            for (const QJsonValue &v : QJsonDocument::fromJson(top->readAll())[u"tree"].toArray())
                if (v[u"path"].toString() == u"Named_Boxarts")
                    sha = v[u"sha"].toString();
        if (sha.isEmpty()) {
            qCDebug(lcLibrary, "Cover list for %s unavailable: %s", qPrintable(repo), qPrintable(top->errorString()));
            indexLoaded(systemId, {}, false);
            return;
        }
        QNetworkReply *tree = m_network.get(apiRequest(QString::fromLatin1(kApiUrl) + repo + QStringLiteral("/git/trees/") + sha));
        connect(tree, &QNetworkReply::finished, this, [this, tree, systemId, file] {
            tree->deleteLater();
            QStringList names;
            if (tree->error() == QNetworkReply::NoError)
                for (const QJsonValue &v : QJsonDocument::fromJson(tree->readAll())[u"tree"].toArray()) {
                    const QString path = v[u"path"].toString();
                    if (path.endsWith(QStringLiteral(".png")))
                        names << path.chopped(4);
                }
            if (names.isEmpty()) {
                indexLoaded(systemId, {}, false);
                return;
            }
            QDir().mkpath(QFileInfo(file).absolutePath());
            QSaveFile out(file);
            if (out.open(QIODevice::WriteOnly | QIODevice::Text)) {
                out.write(names.join(u'\n').toUtf8());
                out.commit();
            }
            indexLoaded(systemId, names, true);
        });
    });
}

void BoxArtCache::indexLoaded(const QString &systemId, const QStringList &names, bool ok)
{
    Index &index = m_indexes[systemId];
    index.state = ok ? Index::Ready : Index::Failed;
    index.covers = CoverList::from(names);
    const QList<Job> waiting = std::exchange(index.waiting, {});
    for (const Job &job : waiting)
        enqueueResolved(job);
}

void BoxArtCache::pump()
{
    while (m_active < kMaxConcurrent && !m_queue.isEmpty())
        fetch(m_queue.dequeue());
}

void BoxArtCache::fetch(Job job)
{
    ++m_active;
    const QString file = job.candidates.takeFirst();
    const QUrl url(QString::fromLatin1(kBaseUrl) + job.repo + QStringLiteral("/master/Named_Boxarts/")
                   + QString::fromLatin1(QUrl::toPercentEncoding(file + QStringLiteral(".png"))));

    QNetworkReply *reply = m_network.get(QNetworkRequest(url));
    connect(reply, &QNetworkReply::finished, this, [this, reply, job]() mutable {
        reply->deleteLater();
        --m_active;

        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QString key = job.systemId + u'/' + job.name;
        const QString base = basePath(job.systemId, job.name);

        if (reply->error() == QNetworkReply::NoError) {
            const QByteArray data = reply->readAll();
            // Duplicate covers are symbolic links in the repositories; raw
            // downloads give the link's target ("Other Name.png") as text.
            if (data.size() < 512 && data.trimmed().endsWith(".png") && job.links < 3) {
                const QString target = QFileInfo(QString::fromUtf8(data.trimmed())).completeBaseName();
                if (!target.isEmpty()) {
                    ++job.links;
                    job.candidates.prepend(target);
                    m_queue.prepend(job);
                    pump();
                    return;
                }
            }
            QImage image;
            if (image.loadFromData(data)) {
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
            finishMiss(job); // remember it so we don't ask again
        } else {
            if (reply->error() != QNetworkReply::NoError)
                qCDebug(lcLibrary, "Box art download failed for %s: %s", qPrintable(job.name),
                        qPrintable(reply->errorString()));
            m_pending.remove(key);
        }
        pump();
    });
}

} // namespace gt
