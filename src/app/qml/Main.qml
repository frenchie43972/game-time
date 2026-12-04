import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: window

    // Below the breakpoint the sidebar moves into a slide-out drawer.
    readonly property bool compact: width < Theme.compactBreakpoint
    readonly property bool inGame: GameController.running
    property string currentId: "all"

    width: 1280
    height: 800
    minimumWidth: 360
    minimumHeight: 480
    visible: true
    title: inGame ? GameController.title + " — Game Time" : "Game Time"
    color: Theme.bg

    onCompactChanged: if (!compact) drawer.close()
    onActiveChanged: if (!active) GameController.releaseAllKeys()

    Connections {
        target: GameController
        function onFullscreenToggleRequested() {
            window.visibility = window.visibility === Window.FullScreen ? Window.Windowed : Window.FullScreen
        }
    }

    header: TopBar {
        visible: !window.inGame
        compact: window.compact
        onMenuRequested: drawer.open()
    }

    footer: Rectangle {
        visible: !window.inGame
        implicitHeight: 26
        color: Theme.surface
        Rectangle { width: parent.width; height: 1; color: Theme.border }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            anchors.left: parent.left
            anchors.leftMargin: 12
            text: "v%1  ·  Qt %2  ·  SDL %3  ·  %4"
                  .arg(AppInfo.version).arg(AppInfo.qtVersion).arg(AppInfo.sdlVersion)
                  .arg(GameController.coreCount === 1 ? "1 core" : GameController.coreCount + " cores")
            color: Theme.textMuted
            font.pixelSize: 11
        }
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0
        visible: !window.inGame

        Sidebar {
            visible: !window.compact
            Layout.preferredWidth: Theme.sidebarWidth
            Layout.fillHeight: true
            currentId: window.currentId
            onSelected: id => window.currentId = id
        }

        LibraryView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            systemId: window.currentId
        }
    }

    Loader {
        anchors.fill: parent
        active: window.inGame
        sourceComponent: GamePage {}
    }

    // Drop a game file anywhere on the window to play it.
    DropArea {
        anchors.fill: parent
        keys: ["text/uri-list"]
        onDropped: drop => {
            if (drop.hasUrls && drop.urls.length > 0)
                GameController.openRom(drop.urls[0].toString())
        }
    }

    Toast {
        anchors.horizontalCenter: parent.horizontalCenter
        y: 16
        z: 100
    }

    Drawer {
        id: drawer
        width: Math.min(300, window.width * 0.85)
        height: window.height
        interactive: window.compact && !window.inGame
        background: Rectangle { color: Theme.surface }

        Sidebar {
            anchors.fill: parent
            currentId: window.currentId
            onSelected: id => {
                window.currentId = id
                drawer.close()
            }
        }
    }
}
