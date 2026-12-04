#pragma once

#include <QHash>
#include <QIODevice>
#include <QString>

namespace gt {

struct DatEntry {
    QString name;   // No-Intro game name: "Legend of Zelda, The (USA) (Rev 1)"
    QString region;
};

// A clrmamepro-format DAT file (as published by No-Intro / libretro-database),
// indexed by ROM CRC32.
class DatFile {
public:
    bool load(const QString &path);
    bool parse(QIODevice &device);

    const DatEntry *find(quint32 crc) const;
    qsizetype size() const { return m_byCrc.size(); }

private:
    QHash<quint32, DatEntry> m_byCrc;
};

// CRC-32 (zlib polynomial), incremental.
quint32 crc32Update(quint32 crc, const char *data, qsizetype size);

// Hashes a ROM file. If it starts with a known copier header (iNES, SNES SMC),
// also returns the CRC of the data after the header: DATs may list either.
struct RomHash {
    quint32 full = 0;
    quint32 headerless = 0;
    bool hasHeader = false;
};
bool hashRom(const QString &path, RomHash &out);

} // namespace gt
