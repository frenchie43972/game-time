pragma Singleton
import QtQuick

// Systems and collections shown in the sidebar.
// Temporary: this moves to C++ in Phase 2, alongside core and BIOS mapping.
QtObject {
    readonly property var collections: [
        { id: "all",       name: "All games",       glyph: "▦" },
        { id: "favorites", name: "Favorites",       glyph: "★" },
        { id: "recent",    name: "Recently played", glyph: "◷" }
    ]

    readonly property var systems: [
        { id: "nes",     name: "Nintendo Entertainment System", shortName: "NES",     maker: "Nintendo", year: 1985, color: "#e4002b" },
        { id: "snes",    name: "Super Nintendo",                shortName: "SNES",    maker: "Nintendo", year: 1991, color: "#7b5cd6" },
        { id: "n64",     name: "Nintendo 64",                   shortName: "N64",     maker: "Nintendo", year: 1996, color: "#2aa84a" },
        { id: "psx",     name: "PlayStation",                   shortName: "PS1",     maker: "Sony",     year: 1995, color: "#9aa3b5" },
        { id: "genesis", name: "Sega Genesis",                  shortName: "Genesis", maker: "Sega",     year: 1989, color: "#1e88e5" },
        { id: "tg16",    name: "TurboGrafx-16",                 shortName: "TG-16",   maker: "NEC",      year: 1989, color: "#ff8f00" },
        { id: "neogeo",  name: "Neo Geo",                       shortName: "Neo Geo", maker: "SNK",      year: 1990, color: "#d4af37" }
    ]

    function find(id) {
        for (const s of systems) if (s.id === id) return s
        for (const c of collections) if (c.id === id) return c
        return null
    }
}
