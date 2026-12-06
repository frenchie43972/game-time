import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts

// The game grid for the selected system or collection, with a details panel.
Item {
    id: root

    property string systemId: "all"
    readonly property var entry: SystemCatalog.find(systemId)
    readonly property bool isSystem: entry !== null && entry.maker !== undefined
    readonly property int margin: width < 600 ? 12 : 24
    readonly property bool noFolders: Library.folders.length === 0
    readonly property bool wideDetails: width >= 1100

    property var selectedId: 0

    onSystemIdChanged: selectedId = 0
    onSelectedIdChanged: if (selectedId > 0 && !wideDetails) detailsDrawer.open()

    function playSelected() { if (selectedId > 0) Library.play(selectedId) }

    // Close the details panel once a game starts, so it isn't still open on return.
    Connections {
        target: GameController
        function onRunningChanged() {
            if (GameController.running) {
                detailsDrawer.close()
                root.selectedId = 0
            }
        }
    }

    FileDialog {
        id: fileDialog
        title: "Open a game"
        nameFilters: GameController.romNameFilters
        onAccepted: GameController.openRom(selectedFile.toString())
    }
    FolderDialog {
        id: folderDialog
        title: "Choose a folder with your games"
        onAccepted: Library.addFolder(selectedFolder.toString())
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 12

            // Header
            RowLayout {
                Layout.fillWidth: true
                Layout.leftMargin: root.margin
                Layout.rightMargin: root.margin
                Layout.topMargin: root.margin
                spacing: 16

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    Text {
                        Layout.fillWidth: true
                        text: root.entry ? root.entry.name : ""
                        color: Theme.text
                        font.pixelSize: root.width < 600 ? 22 : 28
                        font.weight: Font.Bold
                        elide: Text.ElideRight
                    }
                    Text {
                        text: root.isSystem ? root.entry.maker + " · " + root.entry.year : "Your collection"
                        color: Theme.textMuted
                        font.pixelSize: 13
                    }
                }

                Text {
                    text: Library.games.count === 1 ? "1 game" : Library.games.count + " games"
                    color: Theme.textMuted
                    font.pixelSize: 13
                }
            }

            // Scan progress
            ColumnLayout {
                Layout.fillWidth: true
                Layout.leftMargin: root.margin
                Layout.rightMargin: root.margin
                visible: Library.busy
                spacing: 4
                Text { text: Library.busyText; color: Theme.textMuted; font.pixelSize: 12 }
                ProgressBar {
                    id: progress
                    Layout.fillWidth: true
                    from: 0
                    to: Math.max(1, Library.scanTotal)
                    value: Library.scanDone
                    indeterminate: Library.scanTotal === 0
                    background: Rectangle { implicitHeight: 4; radius: 2; color: Theme.surfaceRaised }
                    contentItem: Item {
                        implicitHeight: 4
                        Rectangle {
                            width: progress.indeterminate ? parent.width * 0.3 : progress.visualPosition * parent.width
                            height: parent.height
                            radius: 2
                            color: Theme.accent
                            SequentialAnimation on x {
                                running: progress.indeterminate && progress.visible
                                loops: Animation.Infinite
                                NumberAnimation { from: 0; to: progress.width * 0.7; duration: 900; easing.type: Easing.InOutQuad }
                                NumberAnimation { from: progress.width * 0.7; to: 0; duration: 900; easing.type: Easing.InOutQuad }
                            }
                        }
                    }
                }
            }

            // Grid
            GridView {
                id: grid
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.leftMargin: root.margin - 6
                Layout.rightMargin: root.margin - 6
                visible: count > 0
                clip: true
                focus: true
                boundsBehavior: Flickable.StopAtBounds
                cacheBuffer: 600
                keyNavigationEnabled: true

                readonly property int columns: Math.max(2, Math.floor(width / (root.width < 600 ? 150 : 190)))
                cellWidth: Math.floor(width / columns)
                cellHeight: Math.round((cellWidth - 16) * 1.3) + 64

                model: Library.games
                delegate: GameTile {
                    width: grid.cellWidth
                    height: grid.cellHeight
                    selected: gameId === root.selectedId
                    onClicked: {
                        grid.currentIndex = index
                        grid.forceActiveFocus()
                        root.selectedId = gameId
                    }
                    onDoubleClicked: Library.play(gameId)
                }

                onCurrentIndexChanged: if (currentItem && activeFocus) root.selectedId = currentItem.gameId
                Keys.onReturnPressed: root.playSelected()
                Keys.onEnterPressed: root.playSelected()

                ScrollBar.vertical: ScrollBar {}
            }

            // Empty states
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.margins: root.margin
                visible: grid.count === 0
                radius: 12
                color: Theme.surface
                border.width: 1
                border.color: Theme.border

                ColumnLayout {
                    anchors.centerIn: parent
                    width: Math.min(parent.width - 48, 460)
                    spacing: 14

                    Text {
                        Layout.fillWidth: true
                        text: root.noFolders ? "No games yet"
                              : Library.games.search !== "" ? "No games match “" + Library.games.search + "”"
                              : root.systemId === "favorites" ? "No favorites yet"
                              : root.systemId === "recent" ? "Nothing played yet"
                              : Library.busy ? "Looking for games…"
                              : "No games for this system"
                        color: Theme.text
                        font.pixelSize: 20
                        font.weight: Font.DemiBold
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.WordWrap
                    }
                    Text {
                        Layout.fillWidth: true
                        text: root.noFolders
                              ? "Add a folder with your ROMs. Game Time finds the games in it, names them, "
                                + "and fetches their box art."
                              : root.systemId === "favorites" ? "Select a game and press ☆ to add it here."
                              : root.systemId === "recent" ? "Games you play show up here."
                              : Library.games.search !== "" ? "Try a shorter search."
                              : "Add a folder that has games for this system, or check Settings → Game folders."
                        color: Theme.textMuted
                        font.pixelSize: 14
                        wrapMode: Text.WordWrap
                        horizontalAlignment: Text.AlignHCenter
                        lineHeight: 1.2
                    }
                    RowLayout {
                        Layout.alignment: Qt.AlignHCenter
                        Layout.topMargin: 6
                        spacing: 10
                        visible: root.noFolders
                        AppButton { primary: true; text: "Add ROM folder…"; onClicked: folderDialog.open() }
                        AppButton {
                            text: "Open game file…"
                            enabled: GameController.coreCount > 0 && !GameController.loading
                            onClicked: fileDialog.open()
                        }
                    }
                    Text {
                        Layout.fillWidth: true
                        Layout.topMargin: 4
                        visible: GameController.coreCount === 0
                        text: "No cores found. Put core DLLs (e.g. mesen_libretro.dll) in a “cores” folder next to GameTime.exe."
                        color: Theme.accent
                        font.pixelSize: 12
                        wrapMode: Text.WordWrap
                        horizontalAlignment: Text.AlignHCenter
                    }
                }
            }
        }

        // Inline details panel on wide windows
        GameDetails {
            Layout.preferredWidth: 340
            Layout.fillHeight: true
            visible: root.wideDetails && root.selectedId > 0
            gameId: visible ? root.selectedId : 0
            onCloseRequested: root.selectedId = 0
        }
    }

    // Slide-in details on narrow windows
    Drawer {
        id: detailsDrawer
        edge: Qt.RightEdge
        width: Math.min(360, root.width * 0.9)
        height: Overlay.overlay ? Overlay.overlay.height : root.height
        interactive: !root.wideDetails && visible
        background: Rectangle { color: Theme.surface }
        onClosed: if (!root.wideDetails) root.selectedId = 0

        GameDetails {
            anchors.fill: parent
            gameId: root.selectedId
            onCloseRequested: detailsDrawer.close()
        }
    }
    onWideDetailsChanged: if (wideDetails) detailsDrawer.close()
}
