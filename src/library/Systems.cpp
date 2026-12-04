#include "library/Systems.h"

namespace gt {

const QList<SystemInfo> &systems()
{
    // Ambiguous extensions (.bin, .iso, .zip) are deliberately left out until
    // Phase 3 adds content-based detection.
    static const QList<SystemInfo> list = {
        {"nes", "Nintendo Entertainment System", "NES", "Nintendo", 1985, "#e4002b",
         {"nes", "unf", "unif", "fds"}, "Nintendo - Nintendo Entertainment System"},
        {"snes", "Super Nintendo", "SNES", "Nintendo", 1991, "#7b5cd6",
         {"sfc", "smc", "swc", "fig"}, "Nintendo - Super Nintendo Entertainment System"},
        {"n64", "Nintendo 64", "N64", "Nintendo", 1996, "#2aa84a",
         {"z64", "n64", "v64"}, "Nintendo - Nintendo 64"},
        {"psx", "PlayStation", "PS1", "Sony", 1995, "#9aa3b5",
         {"cue", "chd", "m3u", "pbp"}, ""},
        {"genesis", "Sega Genesis", "Genesis", "Sega", 1989, "#1e88e5",
         {"md", "gen", "smd"}, "Sega - Mega Drive - Genesis"},
        {"tg16", "TurboGrafx-16", "TG-16", "NEC", 1989, "#ff8f00",
         {"pce", "sgx"}, "NEC - PC Engine - TurboGrafx 16"},
        {"neogeo", "Neo Geo", "Neo Geo", "SNK", 1990, "#d4af37", {}, ""},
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

QStringList allGameExtensions()
{
    QStringList all;
    for (const SystemInfo &s : systems())
        all += s.extensions;
    return all;
}

} // namespace gt
