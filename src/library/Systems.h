#pragma once

#include <QList>
#include <QString>
#include <QStringList>

namespace gt {

// How a system's games are stored, which decides how they're found and identified.
enum class MediaKind {
    Cartridge, // one ROM file, identified by CRC32
    Disc,      // cue/bin, iso, chd, pbp, m3u; identified by the serial on the disc
    Arcade,    // MAME-style romset zip, identified by the romset name
};

// A console Game Time knows about.
struct SystemInfo {
    QString id;           // "nes"
    QString name;         // "Nintendo Entertainment System"
    QString shortName;    // "NES"
    QString maker;
    int year = 0;
    QString color;        // accent color in the UI
    MediaKind media = MediaKind::Cartridge;
    // File types that belong to this system only. Shared types (cue, chd, bin,
    // iso, zip...) are listed in ambiguousExtensions() and sorted by content.
    QStringList extensions;
    QString core;         // core DLL base name: "snes9x" -> snes9x_libretro.dll
    // Database name used by libretro-database and libretro-thumbnails.
    // Empty when games are identified by file name only.
    QString databaseName;
    // Where the DAT lives in libretro-database: "metadat/no-intro", "metadat/redump", "dat".
    QString databaseFolder;

    QString datPath() const { return databaseFolder + u'/' + databaseName; }
};

const QList<SystemInfo> &systems();
const SystemInfo *systemById(const QString &id);
// Only for extensions that belong to exactly one system.
const SystemInfo *systemForExtension(const QString &extension);
// Extensions that could be several systems' games; the scanner looks inside.
QStringList ambiguousExtensions();
// Every extension the scanner looks at.
QStringList allGameExtensions();

} // namespace gt
