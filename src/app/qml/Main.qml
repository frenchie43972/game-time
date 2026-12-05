import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: window

    // Below the breakpoint the sidebar moves into a slide-out drawer.
    readonly property bool compact: width < Theme.compactBreakpoint
    readonly property bool inGame: GameController.running
    property string currentId: "all"
    property string page: "library"   // or "settings"
    property int windowedVisibility: Window.Windowed
    property bool couchMode: false
    property int couchRestoreVisibility: Window.Windowed

    // Couch mode: full screen library for the gamepad (F12, or Start / Guide on a pad).
    function setCouchMode(on) {
        if (on === couchMode) return
        if (on) {
            couchRestoreVisibility = visibility
            couchMode = true
            visibility = Window.FullScreen
        } else {
            couchMode = false
            visibility = couchRestoreVisibility === Window.FullScreen ? Window.Windowed : couchRestoreVisibility
            select(currentId)   // back to the sidebar's selection
        }
    }

    // Dark defaults for stock controls (combo boxes, sliders, dialogs).
    palette {
        window: Theme.bg
        windowText: Theme.text
        base: Theme.surface
        alternateBase: Theme.surfaceRaised
        text: Theme.text
        button: Theme.surfaceRaised
        buttonText: Theme.text
        highlight: Theme.accent
        highlightedText: Theme.accentText
        light: Theme.border
        mid: Theme.border
        dark: Theme.bg
        placeholderText: Theme.textMuted
        toolTipBase: Theme.surfaceRaised
        toolTipText: Theme.text
    }

    function select(id) {
        currentId = id
        page = "library"
        if (SystemCatalog.isCollection(id)) {
            Library.games.systemFilter = ""
            Library.games.collection = id
        } else {
            Library.games.collection = "all"
            Library.games.systemFilter = id
        }
    }

    // Optional full screen while playing; the previous window state comes back afterwards.
    onInGameChanged: {
        if (couchMode) return   // already full screen
        if (inGame && GameController.fullscreenOnStart && visibility !== Window.FullScreen) {
            windowedVisibility = visibility
            visibility = Window.FullScreen
        } else if (!inGame && GameController.fullscreenOnStart && visibility === Window.FullScreen) {
            visibility = windowedVisibility
        }
    }

    width: 1280
    height: 800
    minimumWidth: 360
    minimumHeight: 480
    visible: true
    title: inGame ? GameController.title + " — Game Time" : "Game Time"
    color: Theme.bg

    onCompactChanged: if (!compact) drawer.close()
    onActiveChanged: if (!active) Input.releaseKeyboard()

    Connections {
        target: Input
        function onPadButtonInUi(control) {
            if (!window.inGame && !window.couchMode && (control === "start" || control === "guide"))
                window.setCouchMode(true)
        }
    }
    Shortcut {
        sequence: "F1"
        enabled: !window.inGame && !window.couchMode
        onActivated: window.page = window.page === "help" ? "library" : "help"
    }
    Shortcut {
        sequence: "F12"
        enabled: !window.inGame
        onActivated: window.setCouchMode(!window.couchMode)
    }

    Connections {
        target: GameController
        function onFullscreenToggleRequested() {
            window.visibility = window.visibility === Window.FullScreen ? Window.Windowed : Window.FullScreen
        }
    }

    header: TopBar {
        visible: !window.inGame && !window.couchMode
        compact: window.compact
        showSearch: window.page === "library"
        onMenuRequested: drawer.open()
        onSettingsRequested: window.page = window.page === "settings" ? "library" : "settings"
        onCouchRequested: window.setCouchMode(true)
        onHelpRequested: window.page = window.page === "help" ? "library" : "help"
    }

    footer: Rectangle {
        visible: !window.inGame && !window.couchMode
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
        visible: !window.inGame && !window.couchMode

        Sidebar {
            visible: !window.compact
            Layout.preferredWidth: Theme.sidebarWidth
            Layout.fillHeight: true
            currentId: window.page === "library" ? window.currentId : ""
            onSelected: id => window.select(id)
        }

        LibraryView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: window.page === "library"
            systemId: window.currentId
        }

        SettingsPage {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: window.page === "settings"
            onBackRequested: window.page = "library"
        }

        HelpPage {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: window.page === "help"
            onBackRequested: window.page = "library"
            onControlsRequested: window.page = "settings"
        }
    }

    Loader {
        anchors.fill: parent
        active: window.couchMode
        visible: !window.inGame
        sourceComponent: CouchView { onExitRequested: window.setCouchMode(false) }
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
            currentId: window.page === "library" ? window.currentId : ""
            onSelected: id => {
                window.select(id)
                drawer.close()
            }
        }
    }
}
