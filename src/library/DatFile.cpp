#include "library/DatFile.h"

#include <QFile>
#include <QRegularExpression>

#include <array>

namespace gt {

bool DatFile::load(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return false;
    return parse(file);
}

bool DatFile::parse(QIODevice &device)
{
    static const QRegularExpression quoted(QStringLiteral("^(\\w+)\\s+\"(.*)\"$"));
    static const QRegularExpression crcRe(QStringLiteral("\\bcrc\\s+([0-9A-Fa-f]{8})\\b"));
    static const QRegularExpression nameRe(QStringLiteral("\\bname\\s+\"([^\"]*)\""));
    static const QRegularExpression serialRe(QStringLiteral("\\bserial\\s+\"([^\"]*)\""));

    m_entries.clear();
    m_byCrc.clear();
    m_bySerial.clear();
    m_byRomName.clear();
    m_byName.clear();
    m_byLooseName.clear();

    bool inGame = false;
    DatEntry current;
    QStringList serials;
    QStringList romNames;
    QList<quint32> crcs;

    const auto finish = [&] {
        if (current.name.isEmpty())
            return;
        const qsizetype index = m_entries.size();
        m_entries.append(current);
        m_byName.insert(current.name.toLower(), index);
        m_byLooseName.insert(looseKey(current.name), index);
        for (const quint32 crc : std::as_const(crcs))
            m_byCrc.insert(crc, index); // first game listing a CRC wins (see insert order below)
        for (const QString &serial : std::as_const(serials))
            if (!m_bySerial.contains(serial))
                m_bySerial.insert(serial, index);
        for (const QString &rom : std::as_const(romNames))
            if (!m_byRomName.contains(rom))
                m_byRomName.insert(rom, index);
    };

    while (!device.atEnd()) {
        const QString line = QString::fromUtf8(device.readLine()).trimmed();
        if (line.startsWith(QLatin1String("game ("))) {
            inGame = true;
            current = {};
            serials.clear();
            romNames.clear();
            crcs.clear();
            continue;
        }
        if (!inGame)
            continue;
        if (line == u')') {
            inGame = false;
            finish();
            continue;
        }
        if (line.startsWith(QLatin1String("rom ("))) {
            if (const auto m = crcRe.match(line); m.hasMatch()) {
                const quint32 crc = m.captured(1).toUInt(nullptr, 16);
                if (!m_byCrc.contains(crc))
                    crcs << crc;
            }
            if (const auto m = nameRe.match(line); m.hasMatch()) {
                QString rom = m.captured(1);
                const qsizetype dot = rom.lastIndexOf(u'.');
                if (dot > 0)
                    rom.truncate(dot);
                romNames << rom.toLower();
            }
            if (const auto m = serialRe.match(line); m.hasMatch())
                serials << normalizeSerial(m.captured(1));
            continue;
        }
        const auto m = quoted.match(line);
        if (!m.hasMatch())
            continue;
        const QString key = m.captured(1);
        if (key == u"name" && current.name.isEmpty())
            current.name = m.captured(2);
        else if (key == u"region")
            current.region = m.captured(2);
        else if (key == u"serial")
            for (const QString &part : m.captured(2).split(u',', Qt::SkipEmptyParts))
                serials << normalizeSerial(part);
    }
    return true;
}

const DatEntry *DatFile::find(quint32 crc) const
{
    const auto it = m_byCrc.constFind(crc);
    return it == m_byCrc.cend() ? nullptr : &m_entries[*it];
}

const DatEntry *DatFile::at(const QHash<QString, qsizetype> &index, const QString &key) const
{
    const auto it = index.constFind(key);
    return it == index.cend() ? nullptr : &m_entries[*it];
}

const DatEntry *DatFile::findBySerial(const QString &serial) const
{
    const QString key = normalizeSerial(serial);
    return key.isEmpty() ? nullptr : at(m_bySerial, key);
}

const DatEntry *DatFile::findByRomName(const QString &baseName) const
{
    return at(m_byRomName, baseName.toLower());
}

const DatEntry *DatFile::findByName(const QString &name) const
{
    return at(m_byName, name.toLower());
}

const DatEntry *DatFile::findByLooseName(const QString &name, const QString &preferredRegion) const
{
    const QString key = looseKey(name);
    if (key.isEmpty() || key.startsWith(u'#'))
        return nullptr;
    const DatEntry *best = nullptr;
    int bestScore = -1;
    for (auto it = m_byLooseName.constFind(key); it != m_byLooseName.cend() && it.key() == key; ++it) {
        const DatEntry &e = m_entries[*it];
        const QString lower = e.name.toLower();
        int score = 10;
        if (!preferredRegion.isEmpty() && e.region.contains(preferredRegion))
            score += 20;
        else if (e.region.contains(u"USA"))
            score += 10;
        if (lower.contains(u"(beta") || lower.contains(u"(proto") || lower.contains(u"(demo") || lower.contains(u"(sample"))
            score -= 8;
        if (score > bestScore || (score == bestScore && best && e.name.size() < best->name.size())) {
            best = &e;
            bestScore = score;
        }
    }
    return best;
}

// "Legend of Zelda, The - Ocarina of Time (USA) (Disc 2) [!]" -> "legendofzeldaocarinaoftime#2"
QString DatFile::looseKey(const QString &name)
{
    static const QRegularExpression disc(QStringLiteral("\\((?:Disc|CD)\\s*(\\d+)"), QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression tags(QStringLiteral("\\([^)]*\\)|\\[[^\\]]*\\]"));
    // "The" and "and" are dropped: "&" is lost with the punctuation, so
    // "Sonic and Knuckles" and "Sonic & Knuckles" must end up the same.
    static const QRegularExpression theWord(QStringLiteral("\\b(?:the|and)\\b"), QRegularExpression::CaseInsensitiveOption);
    QString title = name;
    const auto d = disc.match(title);
    title.remove(tags);
    title.remove(theWord);
    QString key;
    for (const QChar c : std::as_const(title))
        if (c.isLetterOrNumber())
            key += c.toLower();
    if (d.hasMatch() && d.captured(1).toInt() > 1)
        key += u'#' + QString::number(d.captured(1).toInt());
    return key;
}

QString DatFile::normalizeSerial(const QString &serial)
{
    QString out;
    for (const QChar c : serial)
        if (c.isLetterOrNumber())
            out += c.toUpper();
    return out;
}

// --- CRC-32 ------------------------------------------------------------------

namespace {
const std::array<quint32, 256> &crcTable()
{
    static const std::array<quint32, 256> table = [] {
        std::array<quint32, 256> t{};
        for (quint32 i = 0; i < 256; ++i) {
            quint32 c = i;
            for (int k = 0; k < 8; ++k)
                c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            t[i] = c;
        }
        return t;
    }();
    return table;
}
} // namespace

quint32 crc32Update(quint32 crc, const char *data, qsizetype size)
{
    const auto &table = crcTable();
    crc = ~crc;
    for (qsizetype i = 0; i < size; ++i)
        crc = table[(crc ^ quint8(data[i])) & 0xFF] ^ (crc >> 8);
    return ~crc;
}

bool hashRom(const QString &path, RomHash &out)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return false;

    const qint64 size = file.size();
    const QByteArray start = file.peek(4);
    qint64 headerSize = 0;
    if (start == QByteArrayLiteral("NES\x1A"))
        headerSize = 16; // iNES / NES 2.0
    else if (size % 1024 == 512)
        headerSize = 512; // SNES copier (SMC/SWC) header

    out = {};
    out.hasHeader = headerSize > 0;

    qint64 offset = 0;
    QByteArray chunk;
    while (!(chunk = file.read(1 << 20)).isEmpty()) {
        out.full = crc32Update(out.full, chunk.constData(), chunk.size());
        if (headerSize > 0) {
            const qint64 skip = qBound<qint64>(0, headerSize - offset, chunk.size());
            out.headerless = crc32Update(out.headerless, chunk.constData() + skip, chunk.size() - skip);
        }
        offset += chunk.size();
    }
    if (headerSize == 0)
        out.headerless = out.full;
    return true;
}

} // namespace gt
