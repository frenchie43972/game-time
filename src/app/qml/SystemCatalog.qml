pragma Singleton
import QtQuick

// Collections shown in the sidebar, plus lookup of a sidebar entry by id.
// Systems come from the C++ library (Library.systems).
QtObject {
    readonly property var collections: [
        { id: "all",       name: "All games",       glyph: "▦" },
        { id: "favorites", name: "Favorites",       glyph: "★" },
        { id: "recent",    name: "Recently played", glyph: "◷" }
    ]

    function isCollection(id) {
        for (const c of collections) if (c.id === id) return true
        return false
    }

    function find(id) {
        for (const s of Library.systems) if (s.id === id) return s
        for (const c of collections) if (c.id === id) return c
        return null
    }

    function collectionCount(id) {
        return id === "favorites" ? Library.favoriteCount
             : id === "recent" ? Library.recentCount
             : Library.totalCount
    }
}
