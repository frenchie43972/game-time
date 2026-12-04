#include "library/DatDownloader.h"

#include "library/LibraryScanner.h"

#include <QDir>
#include <QFile>
#include <QLoggingCategory>
#include <QNetworkReply>
#include <QSaveFile>
#include <QTimer>
#include <QUrl>

Q_DECLARE_LOGGING_CATEGORY(lcLibrary)

namespace gt {

namespace {
const char kBaseUrl[] = "https://raw.githubusercontent.com/libretro/libretro-database/master/";
}

DatDownloader::DatDownloader(QString datDir, QObject *parent)
    : QObject(parent)
    , m_datDir(std::move(datDir))
{
    m_network.setTransferTimeout(60000);
}

void DatDownloader::download(const QStringList &datPaths, bool force)
{
    QDir().mkpath(m_datDir);
    m_downloaded = m_failed = 0;

    QStringList needed;
    for (const QString &path : datPaths) {
        const QString name = path.section(u'/', -1);
        if (!name.isEmpty() && (force || !QFile::exists(m_datDir + u'/' + LibraryScanner::datFileName(name))))
            needed << path;
    }

    m_remaining = int(needed.size());
    if (needed.isEmpty()) {
        QTimer::singleShot(0, this, [this] { emit finished(0, 0); });
        return;
    }

    for (const QString &path : needed) {
        const QString fileName = LibraryScanner::datFileName(path.section(u'/', -1));
        const QString remote = LibraryScanner::datFileName(path);
        const QUrl url(QString::fromLatin1(kBaseUrl) + QString::fromLatin1(QUrl::toPercentEncoding(remote, "/")));
        QNetworkReply *reply = m_network.get(QNetworkRequest(url));
        connect(reply, &QNetworkReply::finished, this, [this, reply, fileName] {
            reply->deleteLater();
            bool ok = false;
            if (reply->error() == QNetworkReply::NoError) {
                QSaveFile out(m_datDir + u'/' + fileName);
                ok = out.open(QIODevice::WriteOnly) && out.write(reply->readAll()) > 0 && out.commit();
            }
            if (ok) {
                ++m_downloaded;
                qCInfo(lcLibrary, "Downloaded game database %s", qPrintable(fileName));
            } else {
                ++m_failed;
                qCWarning(lcLibrary, "Couldn't download %s: %s", qPrintable(fileName), qPrintable(reply->errorString()));
            }
            if (--m_remaining == 0)
                emit finished(m_downloaded, m_failed);
        });
    }
}

} // namespace gt
