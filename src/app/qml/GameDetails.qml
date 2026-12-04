import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Details for the selected game: art, facts, and actions.
Rectangle {
    id: root

    property var gameId: 0
    property var game: ({})
    signal closeRequested()

    function refresh() { game = gameId > 0 ? Library.games.get(gameId) : ({}) }
    onGameIdChanged: refresh()
    Connections {
        target: Library.games
        function onGameChanged(id) { if (id === root.gameId) root.refresh() }
    }

    color: Theme.surface

    Rectangle {   // left divider
        width: 1
        height: parent.height
        color: Theme.border
    }

    Flickable {
        anchors.fill: parent
        anchors.leftMargin: 1
        contentHeight: column.implicitHeight + 40
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}

        ColumnLayout {
            id: column
            x: 20; y: 20
            width: root.width - 41
            spacing: 14

            RowLayout {
                Layout.fillWidth: true
                Text {
                    Layout.fillWidth: true
                    text: root.game.systemName || ""
                    color: Theme.textMuted
                    font.pixelSize: 12
                    font.letterSpacing: 1
                    font.capitalization: Font.AllUppercase
                    elide: Text.ElideRight
                }
                ToolButton {
                    text: "✕"
                    implicitWidth: 32; implicitHeight: 32
                    onClicked: root.closeRequested()
                    contentItem: Text { text: parent.text; color: Theme.textMuted; font.pixelSize: 14
                        horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                    background: Rectangle { radius: 16; color: parent.hovered ? Theme.surfaceRaised : "transparent" }
                }
            }

            // Box art
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: Math.min(width * 1.25, 360)
                radius: Theme.radius
                readonly property color sys: root.game.systemColor || Theme.border
                color: art.status === Image.Ready ? "transparent"
                       : Qt.tint(Theme.surfaceRaised, Qt.rgba(sys.r, sys.g, sys.b, 0.12))
                Image {
                    id: art
                    anchors.fill: parent
                    anchors.margins: status === Image.Ready ? 0 : 12
                    source: root.game.boxArt || ""
                    fillMode: Image.PreserveAspectFit
                    asynchronous: true
                    cache: false
                }
                Text {
                    visible: art.status !== Image.Ready
                    anchors.centerIn: parent
                    width: parent.width - 32
                    text: root.game.databaseName ? "No box art found" : "Not identified — box art needs a known game"
                    color: Theme.textMuted
                    font.pixelSize: 12
                    wrapMode: Text.WordWrap
                    horizontalAlignment: Text.AlignHCenter
                }
            }

            Text {
                Layout.fillWidth: true
                text: root.game.title || ""
                color: Theme.text
                font.pixelSize: 20
                font.weight: Font.Bold
                wrapMode: Text.WordWrap
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                AppButton {
                    Layout.fillWidth: true
                    primary: true
                    text: GameController.loading ? "Starting…" : "▶  Play"
                    enabled: !GameController.loading
                    onClicked: Library.play(root.gameId)
                }
                AppButton {
                    text: root.game.favorite ? "★" : "☆"
                    font.pixelSize: 16
                    leftPadding: 12; rightPadding: 12
                    ToolTip.visible: hovered
                    ToolTip.delay: 400
                    ToolTip.text: root.game.favorite ? "Remove from favorites" : "Add to favorites"
                    onClicked: Library.setFavorite(root.gameId, !root.game.favorite)
                }
            }

            GridLayout {
                Layout.fillWidth: true
                Layout.topMargin: 4
                columns: 2
                columnSpacing: 16
                rowSpacing: 8

                component Label_: Text { color: Theme.textMuted; font.pixelSize: 12 }
                component Value_: Text { color: Theme.text; font.pixelSize: 13; Layout.fillWidth: true; wrapMode: Text.WrapAnywhere }

                Label_ { text: "Region" }
                Value_ { text: root.game.region || "Unknown" }
                Label_ { text: "Played" }
                Value_ { text: Library.formatPlaytime(root.game.playSeconds || 0) }
                Label_ { text: "Last played" }
                Value_ { text: Library.formatLastPlayed(root.game.lastPlayed || 0) }
                Label_ { text: "Sessions" }
                Value_ { text: root.game.playCount || 0 }
                Label_ { text: "Database" }
                Value_ { text: root.game.databaseName || "Not identified"; wrapMode: Text.WordWrap }
                Label_ { text: "File" }
                Value_ { text: root.game.fileName || "" }
            }

            AppButton {
                text: "Show in folder"
                onClicked: Library.showInFolder(root.game.path)
            }

            // This game's own settings (override the global ones).
            Text {
                Layout.topMargin: 8
                text: "Game settings"
                color: Theme.text
                font.pixelSize: 14
                font.weight: Font.DemiBold
            }
            Text {
                Layout.fillWidth: true
                text: "Override the global settings for this game. Core options can be changed in the game (" + Input.keyFor("game_menu") + ")."
                color: Theme.textMuted
                font.pixelSize: 12
                wrapMode: Text.WordWrap
            }
            GameSettingsPanel {
                Layout.fillWidth: true
                Layout.preferredHeight: implicitHeight
                romPath: root.game.path || ""
            }
        }
    }
}
