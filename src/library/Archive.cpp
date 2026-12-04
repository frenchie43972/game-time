#include "library/Archive.h"

#include "library/DiscProbe.h"
#include "library/Systems.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QTemporaryDir>

#include <algorithm>

namespace gt {

namespace {

quint16 le16(const char *p) { return quint16(quint8(p[0]) | quint8(p[1]) << 8); }
quint32 le32(const char *p) { return quint32(le16(p)) | quint32(le16(p + 2)) << 16; }

// Reads a zip's central directory. Returns false if it isn't a plain zip we
// understand (zip64, damaged), so the caller can fall back to tar.
bool listZip(const QString &path, QList<ArchiveEntry> &out)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return false;
    const qint64 size = file.size();
    const qint64 tailSize = std::min<qint64>(size, 65535 + 22);
    file.seek(size - tailSize);
    const QByteArray tail = file.read(tailSize);
    qsizetype eocd = -1;
    for (qsizetype i = tail.size() - 22; i >= 0; --i) {
        if (le32(tail.constData() + i) == 0x06054b50u) {
            eocd = i;
            break;
        }
    }
    if (eocd < 0)
        return false;
    const char *e = tail.constData() + eocd;
    const quint16 count = le16(e + 10);
    const quint32 cdSize = le32(e + 12);
    const quint32 cdOffset = le32(e + 16);
    if (cdOffset == 0xFFFFFFFFu || count == 0xFFFFu || qint64(cdOffset) + cdSize > size)
        return false; // zip64
    file.seek(cdOffset);
    const QByteArray cd = file.read(cdSize);
    if (cd.size() != qsizetype(cdSize))
        return false;

    qsizetype pos = 0;
    for (int i = 0; i < count; ++i) {
        if (pos + 46 > cd.size() || le32(cd.constData() + pos) != 0x02014b50u)
            return false;
        const char *h = cd.constData() + pos;
        const quint16 flags = le16(h + 8);
        const quint16 nameLen = le16(h + 28);
        const quint16 extraLen = le16(h + 30);
        const quint16 commentLen = le16(h + 32);
        if (pos + 46 + nameLen > cd.size())
            return false;
        const QByteArray rawName(h + 46, nameLen);
        ArchiveEntry entry;
        entry.name = (flags & 0x800) ? QString::fromUtf8(rawName) : QString::fromLatin1(rawName);
        entry.crc = le32(h + 16);
        entry.size = le32(h + 24);
        entry.hasCrc = true;
        if (le32(h + 24) == 0xFFFFFFFFu)
            return false; // zip64 sizes
        if (!entry.name.endsWith(u'/'))
            out.append(entry);
        pos += 46 + nameLen + extraLen + commentLen;
    }
    return true;
}

bool listWithTar(const QString &path, QList<ArchiveEntry> &out, QString *error)
{
    QProcess tar;
    tar.start(tarExecutable(), {QStringLiteral("-tvf"), path});
    if (!tar.waitForFinished(120000) || tar.exitCode() != 0) {
        if (error)
            *error = QString::fromLocal8Bit(tar.readAllStandardError()).trimmed();
        return false;
    }
    // -rw-r--r--  0 0      0   442938048 Apr 11  2012 Some Game (Track 1).bin
    static const QRegularExpression line(
        QStringLiteral("^(\\S)\\S*\\s+\\S+\\s+\\S+\\s+\\S+\\s+(\\d+)\\s+\\S+\\s+\\S+\\s+\\S+\\s(.+)$"));
    const QStringList lines = QString::fromUtf8(tar.readAllStandardOutput()).split(u'\n', Qt::SkipEmptyParts);
    for (QString raw : lines) {
        if (raw.endsWith(u'\r'))
            raw.chop(1);
        const auto m = line.match(raw);
        if (!m.hasMatch() || m.captured(1) == u"d")
            continue;
        out.append({m.captured(3).trimmed(), m.captured(2).toLongLong(), 0, false});
    }
    return true;
}

QString suffixOf(const QString &name)
{
    const qsizetype dot = name.lastIndexOf(u'.');
    return dot < 0 ? QString() : name.mid(dot + 1).toLower();
}

QString fileNameOf(const QString &name)
{
    return name.mid(name.lastIndexOf(u'/') + 1);
}

} // namespace

bool isArchiveExtension(const QString &extension)
{
    const QString ext = extension.toLower();
    return ext == u"zip" || ext == u"7z";
}

QString tarExecutable()
{
    // Windows 10+ ships bsdtar (libarchive), which reads zip and 7z. Use it by
    // full path: other tar.exe builds on PATH (Git's) can't read 7z.
    const QString root = qEnvironmentVariable("SystemRoot", QStringLiteral("C:/Windows"));
    return QDir(root).filePath(QStringLiteral("System32/tar.exe"));
}

QList<ArchiveEntry> listArchive(const QString &path, QString *error)
{
    QList<ArchiveEntry> entries;
    if (suffixOf(path) == u"zip" && listZip(path, entries))
        return entries;
    entries.clear();
    listWithTar(path, entries, error);
    return entries;
}

bool extractArchive(const QString &archive, const QString &destDir, QString *error)
{
    QDir().mkpath(destDir);
    QProcess tar;
    tar.start(tarExecutable(), {QStringLiteral("-xf"), archive, QStringLiteral("-C"), destDir});
    if (!tar.waitForStarted(10000)) {
        if (error)
            *error = QStringLiteral("Couldn't run %1").arg(tarExecutable());
        return false;
    }
    tar.waitForFinished(-1);
    if (tar.exitStatus() != QProcess::NormalExit || tar.exitCode() != 0) {
        if (error)
            *error = QString::fromLocal8Bit(tar.readAllStandardError()).trimmed();
        return false;
    }
    return true;
}

QByteArray readArchiveMember(const QString &archive, const QString &member, qint64 maxBytes)
{
    QProcess tar;
    tar.start(tarExecutable(), {QStringLiteral("-xOf"), archive, member});
    if (!tar.waitForStarted(10000))
        return {};
    QByteArray data;
    while (data.size() < maxBytes) {
        if (!tar.waitForReadyRead(60000))
            break;
        data += tar.read(maxBytes - data.size());
    }
    if (tar.state() != QProcess::NotRunning) {
        tar.kill();
        tar.waitForFinished(5000);
    }
    return data.left(maxBytes);
}

ArchiveGame inspectArchive(const QString &path)
{
    return inspectArchive(path, listArchive(path));
}

ArchiveGame inspectArchive(const QString &path, const QList<ArchiveEntry> &entries)
{
    ArchiveGame game;

    // Cartridges: a file whose type belongs to one system. Take the biggest.
    const ArchiveEntry *best = nullptr;
    const SystemInfo *bestSystem = nullptr;
    for (const ArchiveEntry &e : entries) {
        const SystemInfo *s = systemForExtension(suffixOf(e.name));
        if (s && s->media == MediaKind::Cartridge && (!best || e.size > best->size)) {
            best = &e;
            bestSystem = s;
        }
    }
    // N64 ROMs sometimes come with an odd extension (".rom"): recognize them by
    // their first four bytes (big-endian .z64, byte-swapped .v64, little-endian .n64).
    if (!best) {
        for (const ArchiveEntry &e : entries) {
            const QString ext = suffixOf(e.name);
            if (e.size < 1024 * 1024 || e.size > 128ll * 1024 * 1024 || systemForExtension(ext) || ext == u"iso"
                || ext == u"img" || ext == u"wav" || ext == u"chd" || ext == u"pbp" || ext == u"ecm")
                continue;
            const QByteArray head = readArchiveMember(path, e.name, 4);
            if (head == QByteArrayLiteral("\x80\x37\x12\x40") || head == QByteArrayLiteral("\x37\x80\x40\x12")
                || head == QByteArrayLiteral("\x40\x12\x37\x80")) {
                best = &e;
                bestSystem = systemById(QStringLiteral("n64"));
                break;
            }
        }
    }
    if (best && bestSystem) {
        game.system = bestSystem->id;
        game.member = best->name;
        game.crc = best->crc;
        game.hasCrc = best->hasCrc;
        return game;
    }

    // Discs: rebuild the cue sheet with just the start of each track in a temp
    // folder and let the disc probe look at that.
    const ArchiveEntry *sheet = nullptr;
    for (const ArchiveEntry &e : entries) {
        const QString ext = suffixOf(e.name);
        if (ext == u"m3u" || (ext == u"cue" && (!sheet || suffixOf(sheet->name) != u"m3u")))
            if (!sheet || ext == u"m3u" || e.name < sheet->name)
                sheet = &e;
    }
    QTemporaryDir temp;
    if (!temp.isValid())
        return game;
    constexpr qint64 kHead = 4ll * 1024 * 1024;
    QString probePath;
    if (sheet && suffixOf(sheet->name) == u"cue") {
        const QByteArray cue = readArchiveMember(path, sheet->name, 1 << 20);
        const QString cuePath = temp.filePath(fileNameOf(sheet->name));
        QFile out(cuePath);
        if (!out.open(QIODevice::WriteOnly))
            return game;
        out.write(cue);
        out.close();
        const QString folder = sheet->name.left(sheet->name.lastIndexOf(u'/') + 1);
        for (const QString &ref : referencedFiles(cuePath)) {
            const QString name = QFileInfo(ref).fileName();
            QFile track(temp.filePath(name));
            if (track.open(QIODevice::WriteOnly))
                track.write(readArchiveMember(path, folder + name, kHead));
        }
        probePath = cuePath;
        game.member = sheet->name;
    } else {
        const ArchiveEntry *image = nullptr;
        for (const ArchiveEntry &e : entries) {
            const QString ext = suffixOf(e.name);
            if ((ext == u"iso" || ext == u"bin" || ext == u"img" || ext == u"pbp" || ext == u"chd")
                && (!image || e.size > image->size))
                image = &e;
        }
        if (!image)
            return game;
        game.member = sheet ? sheet->name : image->name;
        if (suffixOf(image->name) == u"chd") {
            game.system = QStringLiteral("psx");
            return game;
        }
        probePath = temp.filePath(fileNameOf(image->name));
        QFile out(probePath);
        if (!out.open(QIODevice::WriteOnly))
            return game;
        out.write(readArchiveMember(path, image->name, kHead));
    }
    const DiscInfo disc = probeDisc(probePath);
    game.system = disc.system;
    game.serial = disc.serial;
    if (game.system.isEmpty())
        game.member.clear();
    return game;
}

QString pickGameFile(const QString &dir, const QString &preferredMember)
{
    if (!preferredMember.isEmpty()) {
        const QString preferred = QDir(dir).filePath(preferredMember);
        if (QFileInfo(preferred).isFile())
            return QFileInfo(preferred).absoluteFilePath();
    }
    // m3u > cue > a cartridge ROM > largest disc image.
    QString best;
    int bestRank = -1;
    qint64 bestSize = -1;
    QDirIterator it(dir, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QFileInfo fi(it.next());
        const QString ext = fi.suffix().toLower();
        int rank = -1;
        if (ext == u"m3u")
            rank = 4;
        else if (ext == u"cue")
            rank = 3;
        else if (systemForExtension(ext))
            rank = 2;
        else if (ext == u"chd" || ext == u"iso" || ext == u"bin" || ext == u"img")
            rank = 1;
        if (rank > bestRank || (rank == bestRank && rank >= 0 && fi.size() > bestSize)) {
            best = fi.absoluteFilePath();
            bestRank = rank;
            bestSize = fi.size();
        }
    }
    return bestRank < 0 ? QString() : best;
}

QString unpackToCache(const QString &archive, const QString &cacheDir, QString *error, qint64 maxCacheBytes)
{
    const QFileInfo fi(archive);
    const QByteArray key = QCryptographicHash::hash(
        (fi.absoluteFilePath().toLower() + u'|' + QString::number(fi.size()) + u'|'
         + QString::number(fi.lastModified().toSecsSinceEpoch())).toUtf8(),
        QCryptographicHash::Sha1).toHex().left(16);
    const QString dir = QDir(cacheDir).filePath(QString::fromLatin1(key));
    const QString marker = QDir(dir).filePath(QStringLiteral(".unpacked"));
    if (QFileInfo::exists(marker)) {
        QFile(marker).open(QIODevice::WriteOnly); // touch: most recently used
        return dir;
    }

    QDir(dir).removeRecursively();
    if (!extractArchive(archive, dir, error)) {
        QDir(dir).removeRecursively();
        return {};
    }
    QFile m(marker);
    if (m.open(QIODevice::WriteOnly))
        m.write(fi.absoluteFilePath().toUtf8());
    m.close();

    // Trim the cache: drop the least recently used games beyond the limit.
    struct Item { QString path; qint64 bytes; QDateTime used; };
    QList<Item> items;
    qint64 total = 0;
    for (const QFileInfo &sub : QDir(cacheDir).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        qint64 bytes = 0;
        QDirIterator files(sub.absoluteFilePath(), QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
        while (files.hasNext())
            bytes += QFileInfo(files.next()).size();
        items.append({sub.absoluteFilePath(), bytes,
                      QFileInfo(QDir(sub.absoluteFilePath()).filePath(QStringLiteral(".unpacked"))).lastModified()});
        total += bytes;
    }
    std::sort(items.begin(), items.end(), [](const Item &a, const Item &b) { return a.used < b.used; });
    for (const Item &item : items) {
        if (total <= maxCacheBytes)
            break;
        if (QDir(item.path) == QDir(dir))
            continue;
        QDir(item.path).removeRecursively();
        total -= item.bytes;
    }
    return dir;
}

} // namespace gt
