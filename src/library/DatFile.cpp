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

    m_byCrc.clear();
    bool inGame = false;
    DatEntry current;

    while (!device.atEnd()) {
        const QString line = QString::fromUtf8(device.readLine()).trimmed();
        if (line.startsWith(QLatin1String("game ("))) {
            inGame = true;
            current = {};
            continue;
        }
        if (!inGame)
            continue;
        if (line == u')') {
            inGame = false;
            continue;
        }
        if (line.startsWith(QLatin1String("rom ("))) {
            const auto m = crcRe.match(line);
            if (m.hasMatch() && !current.name.isEmpty()) {
                const quint32 crc = m.captured(1).toUInt(nullptr, 16);
                if (!m_byCrc.contains(crc))
                    m_byCrc.insert(crc, current);
            }
            continue;
        }
        const auto m = quoted.match(line);
        if (!m.hasMatch())
            continue;
        if (m.captured(1) == u"name" && current.name.isEmpty())
            current.name = m.captured(2);
        else if (m.captured(1) == u"region")
            current.region = m.captured(2);
    }
    return true;
}

const DatEntry *DatFile::find(quint32 crc) const
{
    const auto it = m_byCrc.constFind(crc);
    return it == m_byCrc.cend() ? nullptr : &it.value();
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
