#include "library/DiscProbe.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QtEndian>

namespace gt {

namespace {

constexpr int kSectorRaw = 2352;
constexpr int kSectorData = 2048;

// One data track inside an image file.
struct Track {
    QString file;
    int sectorSize = kSectorData; // bytes per sector in the file
    int dataOffset = 0;           // where the 2048 user bytes start inside a sector
    bool audio = false;
};

// Reads 2048-byte logical sectors from a track.
class SectorReader {
public:
    explicit SectorReader(const Track &t)
        : m_track(t)
        , m_file(t.file)
    {
        m_ok = m_file.open(QIODevice::ReadOnly);
    }
    bool ok() const { return m_ok; }

    QByteArray read(qint64 lba, int count = 1)
    {
        QByteArray out;
        for (int i = 0; i < count; ++i) {
            if (!m_file.seek((lba + i) * m_track.sectorSize + m_track.dataOffset))
                return {};
            const QByteArray s = m_file.read(kSectorData);
            if (s.size() != kSectorData)
                return {};
            out += s;
        }
        return out;
    }

private:
    Track m_track;
    QFile m_file;
    bool m_ok = false;
};

Track trackForMode(const QString &file, const QString &mode)
{
    Track t;
    t.file = file;
    const QString m = mode.toUpper();
    if (m == u"AUDIO") {
        t.audio = true;
        t.sectorSize = kSectorRaw;
    } else if (m == u"MODE1/2352") {
        t.sectorSize = kSectorRaw;
        t.dataOffset = 16;
    } else if (m == u"MODE2/2352") {
        t.sectorSize = kSectorRaw;
        t.dataOffset = 24;
    } else if (m == u"MODE2/2336") {
        t.sectorSize = 2336;
        t.dataOffset = 8;
    }
    return t;
}

// Tracks of a cue sheet, in order.
QList<Track> parseCue(const QString &cuePath)
{
    QFile f(cuePath);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    static const QRegularExpression fileRe(QStringLiteral("^\\s*FILE\\s+\"?(.*?)\"?\\s+\\w+\\s*$"),
                                           QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression trackRe(QStringLiteral("^\\s*TRACK\\s+\\d+\\s+(\\S+)"),
                                            QRegularExpression::CaseInsensitiveOption);
    const QDir dir = QFileInfo(cuePath).absoluteDir();
    QList<Track> tracks;
    QString currentFile;
    bool fileHasTrack = false;
    while (!f.atEnd()) {
        const QString line = QString::fromUtf8(f.readLine());
        if (const auto m = fileRe.match(line); m.hasMatch()) {
            currentFile = dir.absoluteFilePath(m.captured(1));
            fileHasTrack = false;
        } else if (const auto t = trackRe.match(line); t.hasMatch() && !currentFile.isEmpty()) {
            // Only the first track of a file starts at its beginning; that's all we need.
            if (!fileHasTrack)
                tracks << trackForMode(currentFile, t.captured(1));
            fileHasTrack = true;
        }
    }
    return tracks;
}

// A raw (2352) or cooked (2048) single-track image without a cue sheet.
Track guessIsoTrack(const QString &path)
{
    QFile f(path);
    Track t;
    t.file = path;
    if (!f.open(QIODevice::ReadOnly))
        return t;
    static const QByteArray sync("\x00\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\x00", 12);
    if (f.read(12) == sync) {
        f.seek(15);
        const QByteArray modeByte = f.read(1);
        const char mode = modeByte.isEmpty() ? 0 : modeByte.at(0);
        t.sectorSize = kSectorRaw;
        t.dataOffset = mode == 2 ? 24 : 16;
    }
    return t;
}

// ISO 9660: finds a file in the root directory and returns its contents.
QByteArray readIsoRootFile(SectorReader &reader, const QByteArray &wanted)
{
    const QByteArray pvd = reader.read(16);
    if (pvd.size() != kSectorData || pvd.mid(1, 5) != "CD001")
        return {};
    const char *root = pvd.constData() + 156;
    const quint32 rootLba = qFromLittleEndian<quint32>(root + 2);
    const quint32 rootSize = qFromLittleEndian<quint32>(root + 10);
    const QByteArray dir = reader.read(rootLba, int(qMin<quint32>((rootSize + kSectorData - 1) / kSectorData, 16)));

    for (qsizetype pos = 0; pos < dir.size();) {
        const quint8 len = quint8(dir[pos]);
        if (len == 0) { // records don't cross sector boundaries; skip to the next sector
            pos = (pos / kSectorData + 1) * kSectorData;
            continue;
        }
        const quint8 nameLen = quint8(dir[pos + 32]);
        QByteArray name = dir.mid(pos + 33, nameLen).toUpper();
        if (const qsizetype semi = name.indexOf(';'); semi >= 0)
            name.truncate(semi);
        if (name == wanted) {
            const quint32 lba = qFromLittleEndian<quint32>(dir.constData() + pos + 2);
            const quint32 size = qFromLittleEndian<quint32>(dir.constData() + pos + 10);
            return reader.read(lba, int((qMin<quint32>(size, 8192) + kSectorData - 1) / kSectorData)).left(size);
        }
        pos += len;
    }
    return {};
}

// ISO 9660: names in the root directory (upper case, without ";1").
QStringList isoRootNames(SectorReader &reader)
{
    QStringList names;
    const QByteArray pvd = reader.read(16);
    if (pvd.size() != kSectorData || pvd.mid(1, 5) != "CD001")
        return names;
    const char *root = pvd.constData() + 156;
    const quint32 rootLba = qFromLittleEndian<quint32>(root + 2);
    const quint32 rootSize = qFromLittleEndian<quint32>(root + 10);
    const QByteArray dir = reader.read(rootLba, int(qMin<quint32>((rootSize + kSectorData - 1) / kSectorData, 16)));
    for (qsizetype pos = 0; pos + 33 < dir.size();) {
        const quint8 len = quint8(dir[pos]);
        if (len == 0) {
            pos = (pos / kSectorData + 1) * kSectorData;
            continue;
        }
        QByteArray name = dir.mid(pos + 33, quint8(dir[pos + 32])).toUpper();
        if (const qsizetype semi = name.indexOf(';'); semi >= 0)
            name.truncate(semi);
        names << QString::fromLatin1(name);
        pos += len;
    }
    return names;
}

// When SYSTEM.CNF can't be read (only the start of the disc is available), the
// boot executable in the root folder is usually named after the serial: "SLUS_004.22".
QString psxSerialFromRootNames(const QStringList &names)
{
    static const QRegularExpression exe(QStringLiteral("^(S[CL][A-Z]{2})[_-](\\d{3})\\.(\\d{2})$"));
    for (const QString &name : names)
        if (const auto m = exe.match(name); m.hasMatch())
            return m.captured(1) + u'-' + m.captured(2) + m.captured(3);
    return {};
}

// PS1 boot executable name from SYSTEM.CNF: "BOOT = cdrom:\SLUS_005.94;1" -> "SLUS-00594".
QString psxSerialFromSystemCnf(const QByteArray &cnf)
{
    static const QRegularExpression boot(QStringLiteral("BOOT\\s*=\\s*cdrom\\d?:\\\\?(?:.*\\\\)?([A-Z]{4})[_-]?(\\d{3})\\.?(\\d{2})"),
                                         QRegularExpression::CaseInsensitiveOption);
    const auto m = boot.match(QString::fromLatin1(cnf));
    if (!m.hasMatch())
        return {};
    return m.captured(1).toUpper() + u'-' + m.captured(2) + m.captured(3);
}

// Sega CD header (first data sector): "SEGADISCSYSTEM", serial at 0x180 ("GM T-93175 -00").
QString segaCdSerial(const QByteArray &sector0)
{
    QString field = QString::fromLatin1(sector0.mid(0x180, 14)).trimmed();
    if (field.startsWith(QLatin1String("GM ")) || field.startsWith(QLatin1String("AI ")))
        field = field.mid(3);
    field = field.section(u' ', 0, 0);
    return field.trimmed();
}

DiscInfo probeTrack(const Track &track)
{
    DiscInfo info;
    SectorReader reader(track);
    if (!reader.ok())
        return info;

    const QByteArray first = reader.read(0);
    if (first.startsWith("SEGADISCSYSTEM") || first.startsWith("SEGA SEGASYSTEM")) {
        info.system = QStringLiteral("segacd");
        info.serial = segaCdSerial(first);
        return info;
    }

    const QByteArray pvd = reader.read(16);
    if (pvd.mid(1, 5) == "CD001" && pvd.mid(8, 11) == "PLAYSTATION") {
        info.system = QStringLiteral("psx");
        info.serial = psxSerialFromSystemCnf(readIsoRootFile(reader, "SYSTEM.CNF"));
        if (info.serial.isEmpty())
            info.serial = psxSerialFromRootNames(isoRootNames(reader));
        return info;
    }

    // PC Engine CD data tracks carry this string near the start.
    const QByteArray head = reader.read(0, 2);
    if (head.contains("PC Engine CD-ROM SYSTEM") || head.contains("NEC Home Electronics"))
        info.system = QStringLiteral("tgcd");
    return info;
}

// PSP-style eboot of a PS1 game: PARAM.SFO holds DISC_ID ("SLUS00594").
DiscInfo probePbp(const QString &path)
{
    DiscInfo info;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return info;
    const QByteArray header = f.read(40);
    if (header.size() < 40 || !header.startsWith(QByteArray("\0PBP", 4)))
        return info;
    info.system = QStringLiteral("psx");
    const quint32 sfoOffset = qFromLittleEndian<quint32>(header.constData() + 8);
    const quint32 sfoEnd = qFromLittleEndian<quint32>(header.constData() + 12);
    if (sfoEnd <= sfoOffset || sfoEnd - sfoOffset > 64 * 1024 || !f.seek(sfoOffset))
        return info;
    const QByteArray sfo = f.read(sfoEnd - sfoOffset);
    if (sfo.size() < 20 || !sfo.startsWith(QByteArray("\0PSF", 4)))
        return info;
    const quint32 keyTable = qFromLittleEndian<quint32>(sfo.constData() + 8);
    const quint32 dataTable = qFromLittleEndian<quint32>(sfo.constData() + 12);
    const quint32 count = qFromLittleEndian<quint32>(sfo.constData() + 16);
    for (quint32 i = 0; i < count && 20 + i * 16 + 16 <= quint32(sfo.size()); ++i) {
        const char *entry = sfo.constData() + 20 + i * 16;
        const quint16 keyOffset = qFromLittleEndian<quint16>(entry);
        const quint32 dataLen = qFromLittleEndian<quint32>(entry + 4);
        const quint32 dataOffset = qFromLittleEndian<quint32>(entry + 12);
        if (keyTable + keyOffset >= quint32(sfo.size()))
            break;
        const QByteArray key(sfo.constData() + keyTable + keyOffset);
        if (key == "DISC_ID" && dataTable + dataOffset + dataLen <= quint32(sfo.size())) {
            const QByteArray id = QByteArray(sfo.constData() + dataTable + dataOffset, dataLen).trimmed();
            const QString s = QString::fromLatin1(id.constData()); // stops at the NUL
            if (s.size() == 9)
                info.serial = s.left(4) + u'-' + s.mid(4);
        }
    }
    return info;
}

QStringList m3uEntries(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    const QDir dir = QFileInfo(path).absoluteDir();
    QStringList out;
    while (!f.atEnd()) {
        const QString line = QString::fromUtf8(f.readLine()).trimmed();
        if (!line.isEmpty() && !line.startsWith(u'#'))
            out << QDir::cleanPath(dir.absoluteFilePath(line));
    }
    return out;
}

} // namespace

DiscInfo probeDisc(const QString &path)
{
    const QString ext = QFileInfo(path).suffix().toLower();
    if (ext == u"m3u") {
        const QStringList entries = m3uEntries(path);
        return entries.isEmpty() ? DiscInfo{} : probeDisc(entries.constFirst());
    }
    if (ext == u"pbp")
        return probePbp(path);
    if (ext == u"cue") {
        DiscInfo found;
        const QList<Track> tracks = parseCue(path);
        for (const Track &t : tracks) {
            if (t.audio)
                continue; // PC Engine CDs start with an audio track
            found = probeTrack(t);
            break;
        }
        // An audio first track and no recognizable data track: almost always PC Engine CD.
        if (found.system.isEmpty() && !tracks.isEmpty() && tracks.constFirst().audio)
            found.system = QStringLiteral("tgcd");
        return found;
    }
    if (ext == u"iso" || ext == u"bin" || ext == u"img")
        return probeTrack(guessIsoTrack(path));
    return {}; // chd: compressed
}

QStringList referencedFiles(const QString &path)
{
    const QString ext = QFileInfo(path).suffix().toLower();
    if (ext == u"m3u")
        return m3uEntries(path);
    QStringList files;
    if (ext == u"cue")
        for (const Track &t : parseCue(path))
            if (!files.contains(t.file))
                files << QDir::cleanPath(t.file);
    return files;
}

} // namespace gt
