#include "library/Systems.h"

namespace gt {

namespace {
SystemInfo cart(const char *id, const char *name, const char *shortName, const char *maker, int year,
                const char *color, QStringList ext, const char *core, const char *db)
{
    return {id, name, shortName, maker, year, color, MediaKind::Cartridge, std::move(ext), core, db,
            QStringLiteral("metadat/no-intro")};
}
SystemInfo disc(const char *id, const char *name, const char *shortName, const char *maker, int year,
                const char *color, QStringList ext, const char *core, const char *db)
{
    return {id, name, shortName, maker, year, color, MediaKind::Disc, std::move(ext), core, db,
            QStringLiteral("metadat/redump")};
}
} // namespace

const QList<SystemInfo> &systems()
{
    static const QList<SystemInfo> list = {
        cart("nes", "Nintendo Entertainment System", "NES", "Nintendo", 1985, "#e4002b",
             {"nes", "unf", "unif", "fds"}, "mesen", "Nintendo - Nintendo Entertainment System"),
        cart("snes", "Super Nintendo", "SNES", "Nintendo", 1991, "#7b5cd6",
             {"sfc", "smc", "swc", "fig"}, "snes9x", "Nintendo - Super Nintendo Entertainment System"),
        cart("n64", "Nintendo 64", "N64", "Nintendo", 1996, "#2aa84a",
             {"z64", "n64", "v64"}, "mupen64plus_next", "Nintendo - Nintendo 64"),
        cart("genesis", "Sega Genesis", "Genesis", "Sega", 1989, "#1e88e5",
             {"md", "gen", "smd"}, "genesis_plus_gx", "Sega - Mega Drive - Genesis"),
        disc("segacd", "Sega CD", "Sega CD", "Sega", 1992, "#26a69a",
             {}, "genesis_plus_gx", "Sega - Mega-CD - Sega CD"),
        cart("mastersystem", "Sega Master System", "SMS", "Sega", 1986, "#ef5350",
             {"sms"}, "genesis_plus_gx", "Sega - Master System - Mark III"),
        cart("gamegear", "Sega Game Gear", "Game Gear", "Sega", 1991, "#5c6bc0",
             {"gg"}, "genesis_plus_gx", "Sega - Game Gear"),
        cart("tg16", "TurboGrafx-16", "TG-16", "NEC", 1989, "#ff8f00",
             {"pce"}, "mednafen_pce_fast", "NEC - PC Engine - TurboGrafx 16"),
        disc("tgcd", "TurboGrafx-CD", "TG-CD", "NEC", 1989, "#ffb300",
             {}, "mednafen_pce_fast", "NEC - PC Engine CD - TurboGrafx-CD"),
        disc("psx", "PlayStation", "PS1", "Sony", 1995, "#9aa3b5",
             {"pbp"}, "swanstation", "Sony - PlayStation"),
        {"neogeo", "Neo Geo", "Neo Geo", "SNK", 1990, "#d4af37", MediaKind::Arcade,
         {}, "fbneo", "SNK - Neo Geo", "dat"},
    };
    return list;
}

const SystemInfo *systemById(const QString &id)
{
    for (const SystemInfo &s : systems())
        if (s.id == id)
            return &s;
    return nullptr;
}

const SystemInfo *systemForExtension(const QString &extension)
{
    const QString ext = extension.toLower();
    for (const SystemInfo &s : systems())
        if (s.extensions.contains(ext))
            return &s;
    return nullptr;
}

QStringList ambiguousExtensions()
{
    // Discs (PS1 / Sega CD / TurboGrafx-CD), Genesis .bin carts, Neo Geo zips.
    return {"cue", "chd", "iso", "m3u", "bin", "zip"};
}

QStringList allGameExtensions()
{
    QStringList all;
    for (const SystemInfo &s : systems())
        all += s.extensions;
    return all + ambiguousExtensions();
}

} // namespace gt
