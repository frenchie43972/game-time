#pragma once

#include <QByteArray>
#include <QList>
#include <QString>

namespace gt {

// Games stored inside .zip and .7z files.
//
// Zip listings are read directly from the zip's central directory (fast, and
// it carries each file's CRC32, so cartridges can be identified without
// unpacking). Everything else goes through Windows' own tar.exe (libarchive),
// which reads zip and 7z.

struct ArchiveEntry {
    QString name;     // path inside the archive, '/' separators
    qint64 size = 0;  // uncompressed
    quint32 crc = 0;
    bool hasCrc = false;
};

// What's inside an archive, from the point of view of playing it.
struct ArchiveGame {
    QString system; // Systems id, empty if nothing playable was recognized
    QString member; // the file to start (a cue, m3u or cartridge ROM)
    quint32 crc = 0;
    bool hasCrc = false;
    QString serial; // discs: read from the start of the data track
};

bool isArchiveExtension(const QString &extension); // "zip", "7z"
QString tarExecutable();

QList<ArchiveEntry> listArchive(const QString &path, QString *error = nullptr);
// Unpacks the whole archive into destDir (created if needed).
bool extractArchive(const QString &archive, const QString &destDir, QString *error = nullptr);
// The first maxBytes of one member, without unpacking the rest.
QByteArray readArchiveMember(const QString &archive, const QString &member, qint64 maxBytes);

// Looks inside an archive for a game: a cartridge ROM by extension, or a disc
// image (probed from the first few MB of its data track).
ArchiveGame inspectArchive(const QString &path);
ArchiveGame inspectArchive(const QString &path, const QList<ArchiveEntry> &entries);

// The file to hand to the core after unpacking an archive into dir.
QString pickGameFile(const QString &dir, const QString &preferredMember = QString());

// Unpacks an archive into the cache (reused while the archive is unchanged) and
// returns the folder. Old unpacked games are removed when the cache grows past
// maxCacheBytes.
QString unpackToCache(const QString &archive, const QString &cacheDir, QString *error = nullptr,
                      qint64 maxCacheBytes = 8ll * 1024 * 1024 * 1024);

} // namespace gt
