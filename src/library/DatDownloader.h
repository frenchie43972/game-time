#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QStringList>

namespace gt {

// Downloads DAT files (No-Intro, Redump, arcade) from libretro-database on GitHub into a folder.
class DatDownloader : public QObject {
    Q_OBJECT

public:
    explicit DatDownloader(QString datDir, QObject *parent = nullptr);

    // Downloads each DAT, given by its path in libretro-database without ".dat"
    // ("metadat/redump/Sony - PlayStation"), skipping ones already present unless
    // force is true, then emits finished(). Saved as "<last part>.dat". Failures are tolerated.
    void download(const QStringList &datPaths, bool force);
    bool isBusy() const { return m_remaining > 0; }

signals:
    void finished(int downloaded, int failed);

private:
    QString m_datDir;
    QNetworkAccessManager m_network;
    int m_remaining = 0;
    int m_downloaded = 0;
    int m_failed = 0;
};

} // namespace gt
