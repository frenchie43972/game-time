#pragma once

#include <QHash>
#include <QList>
#include <QIODevice>
#include <QString>

namespace gt {

struct DatEntry {
    QString name;   // No-Intro game name: "Legend of Zelda, The (USA) (Rev 1)"
    QString region;
};

// A clrmamepro-format DAT file (No-Intro, Redump, or arcade, as published by
// libretro-database), indexed by ROM CRC32, disc serial, ROM file name and game name.
class DatFile {
public:
    bool load(const QString &path);
    bool parse(QIODevice &device);

    const DatEntry *find(quint32 crc) const;
    // Disc serial, in any punctuation: "SLUS-00594", "SLUS_005.94", "slus00594".
    const DatEntry *findBySerial(const QString &serial) const;
    // ROM file name without extension, e.g. an arcade romset: "mslug" (from "mslug.neo").
    const DatEntry *findByRomName(const QString &baseName) const;
    // Exact game name, case-insensitive: "Crash Bandicoot (USA)".
    const DatEntry *findByName(const QString &name) const;
    // Same title and disc number, ignoring punctuation, articles and tags; the
    // preferred region wins, then USA. "Final Fantasy VII (Disc 2)" finds
    // "Final Fantasy VII (USA) (Disc 2)".
    const DatEntry *findByLooseName(const QString &name, const QString &preferredRegion = QString()) const;
    qsizetype size() const { return m_entries.size(); }

    static QString normalizeSerial(const QString &serial);
    static QString looseKey(const QString &name);

private:
    const DatEntry *at(const QHash<QString, qsizetype> &index, const QString &key) const;

    QList<DatEntry> m_entries;
    QHash<quint32, qsizetype> m_byCrc;
    QHash<QString, qsizetype> m_bySerial;
    QHash<QString, qsizetype> m_byRomName;
    QHash<QString, qsizetype> m_byName;
    QMultiHash<QString, qsizetype> m_byLooseName;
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
