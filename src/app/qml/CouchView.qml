import QtQuick
import QtQuick.Controls

// Couch mode: full screen, big tiles, driven by a gamepad or the arrow keys.
// ← ↑ → ↓ pick a game, Enter / A plays, LB / RB (Page Up / Down) change shelf,
// Y (F) favorites, Esc / B leaves couch mode.
FocusScope {
    id: root

    signal exitRequested()

    // Shelves: collections, then systems that have games.
    readonly property var shelves: {
        const list = []
        list.push({ id: "all", name: "All games", count: Library.totalCount })
        if (Library.recentCount > 0) list.push({ id: "recent", name: "Recently played", count: Library.recentCount })
        if (Library.favoriteCount > 0) list.push({ id: "favorites", name: "Favorites", count: Library.favoriteCount })
        for (const s of Library.systems)
            if (s.count > 0) list.push({ id: s.id, name: s.name, count: s.count, color: s.color })
        return list
    }
    property int shelf: 0
    readonly property var current: grid.currentItem ? Library.games.get(grid.currentItem.gameId) : ({})

    function showShelf(index) {
        shelf = (index + shelves.length) % Math.max(1, shelves.length)
        const id = shelves.length > 0 ? shelves[shelf].id : "all"
        Library.games.search = ""
        if (SystemCatalog.isCollection(id)) {
            Library.games.systemFilter = ""
            Library.games.collection = id
        } else {
            Library.games.collection = "all"
            Library.games.systemFilter = id
        }
        grid.currentIndex = 0
        grid.positionViewAtBeginning()
    }
    function playCurrent() {
        if (grid.currentItem) Library.play(grid.currentItem.gameId)
    }
    function toggleFavorite() {
        if (grid.currentItem) Library.setFavorite(grid.currentItem.gameId, !grid.currentItem.favorite)
    }

    onVisibleChanged: if (visible) grid.forceActiveFocus()
    Component.onCompleted: { showShelf(0); grid.forceActiveFocus() }

    Connections {
        target: Input
        enabled: root.visible
        function onPadButtonInUi(control) {
            if (control === "north") root.toggleFavorite()
            else if (control === "start") root.playCurrent()
        }
    }

    Rectangle { anchors.fill: parent; color: "#0a0c11" }

    // Shelf tabs
    ListView {
        id: tabs
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.topMargin: 32
        anchors.leftMargin: 48
        anchors.rightMargin: 48
        height: 52
        orientation: ListView.Horizontal
        spacing: 12
        interactive: false
        model: root.shelves
        currentIndex: root.shelf
        highlightFollowsCurrentItem: true
        preferredHighlightBegin: width / 2 - 120
        preferredHighlightEnd: width / 2 + 120
        highlightRangeMode: ListView.ApplyRange
        delegate: Rectangle {
            required property var modelData
            required property int index
            readonly property bool active: index === root.shelf
            height: 44
            width: label.implicitWidth + 40
            radius: 22
            color: active ? Theme.accent : Theme.surfaceRaised
            Text {
                id: label
                anchors.centerIn: parent
                text: parent.modelData.name + "  " + parent.modelData.count
                color: parent.active ? Theme.accentText : Theme.text
                font.pixelSize: 18
                font.weight: Font.DemiBold
            }
            MouseArea { anchors.fill: parent; onClicked: root.showShelf(parent.index) }
        }
    }

    GridView {
        id: grid
        anchors.top: tabs.bottom
        anchors.bottom: details.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: 40
        focus: true
        clip: true
        keyNavigationEnabled: true
        keyNavigationWraps: false
        highlightFollowsCurrentItem: true
        preferredHighlightBegin: height * 0.15
        preferredHighlightEnd: height * 0.85
        highlightRangeMode: GridView.ApplyRange
        highlightMoveDuration: 120
        boundsBehavior: Flickable.StopAtBounds
        cacheBuffer: 800

        readonly property int columns: Math.max(3, Math.floor(width / 260))
        cellWidth: Math.floor(width / columns)
        cellHeight: Math.round(cellWidth * 1.32)

        model: Library.games
        delegate: Item {
            id: tile
            required property int index
            required property var gameId
            required property string title
            required property color systemColor
            required property string boxArt
            required property bool favorite
            readonly property bool current: GridView.isCurrentItem
            width: grid.cellWidth
            height: grid.cellHeight
            z: current ? 2 : 1

            Component.onCompleted: if (boxArt === "") Library.requestBoxArt(gameId)

            Rectangle {
                anchors.fill: parent
                anchors.margins: 12
                radius: 14
                scale: tile.current ? 1.06 : 1.0
                Behavior on scale { NumberAnimation { duration: 120 } }
                color: tile.current ? Theme.surfaceRaised : Theme.surface
                border.width: tile.current ? 4 : 0
                border.color: Theme.accent

                Image {
                    id: art
                    anchors.fill: parent
                    anchors.margins: 12
                    anchors.bottomMargin: 56
                    source: tile.boxArt
                    fillMode: Image.PreserveAspectFit
                    asynchronous: true
                    sourceSize.width: 400
                }
                Rectangle {
                    anchors.fill: art
                    visible: art.status !== Image.Ready
                    radius: 10
                    color: Qt.tint(Theme.surfaceRaised, Qt.rgba(tile.systemColor.r, tile.systemColor.g, tile.systemColor.b, 0.2))
                    Text {
                        anchors.fill: parent
                        anchors.margins: 16
                        text: tile.title
                        color: Theme.text
                        font.pixelSize: 20
                        font.weight: Font.DemiBold
                        wrapMode: Text.WordWrap
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }
                Text {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    anchors.margins: 14
                    height: 32
                    text: (tile.favorite ? "★ " : "") + tile.title
                    color: Theme.text
                    font.pixelSize: 17
                    font.weight: tile.current ? Font.DemiBold : Font.Normal
                    elide: Text.ElideRight
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
                MouseArea {
                    anchors.fill: parent
                    onClicked: { grid.currentIndex = tile.index; grid.forceActiveFocus() }
                    onDoubleClicked: Library.play(tile.gameId)
                }
            }
        }

        Keys.onPressed: event => {
            switch (event.key) {
            case Qt.Key_Return: case Qt.Key_Enter: case Qt.Key_Space: root.playCurrent(); break
            case Qt.Key_PageUp: case Qt.Key_Q: root.showShelf(root.shelf - 1); break
            case Qt.Key_PageDown: case Qt.Key_W: root.showShelf(root.shelf + 1); break
            case Qt.Key_F: root.toggleFavorite(); break
            case Qt.Key_Escape: case Qt.Key_Backspace: root.exitRequested(); break
            default: return
            }
            event.accepted = true
        }
    }

    Text {
        anchors.centerIn: grid
        visible: grid.count === 0
        text: Library.totalCount === 0 ? "No games yet. Add a game folder in Settings." : "Nothing here"
        color: Theme.textMuted
        font.pixelSize: 22
    }

    // Selected game + button guide
    Item {
        id: details
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 40
        height: 64

        Column {
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width * 0.55
            spacing: 4
            Text {
                width: parent.width
                text: root.current.title || ""
                color: Theme.text
                font.pixelSize: 24
                font.weight: Font.Bold
                elide: Text.ElideRight
            }
            Text {
                text: root.current.systemName
                      ? root.current.systemName + "   ·   " + Library.formatPlaytime(root.current.playSeconds || 0) + " played"
                      : ""
                color: Theme.textMuted
                font.pixelSize: 15
            }
        }
        Text {
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            text: "Ⓐ / Enter  Play     Ⓑ / Esc  Exit     LB RB / PgUp PgDn  Shelf     Ⓨ / F  Favorite"
            color: Theme.textMuted
            font.pixelSize: 15
        }
    }
}
