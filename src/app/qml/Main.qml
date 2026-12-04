import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: window

    // Below the breakpoint the sidebar moves into a slide-out drawer.
    readonly property bool compact: width < Theme.compactBreakpoint
    property string currentId: "all"

    width: 1280
    height: 800
    minimumWidth: 360
    minimumHeight: 480
    visible: true
    title: "Game Time"
    color: Theme.bg

    onCompactChanged: if (!compact) drawer.close()

    header: TopBar {
        compact: window.compact
        onMenuRequested: drawer.open()
    }

    footer: Rectangle {
        implicitHeight: 26
        color: Theme.surface
        Rectangle { width: parent.width; height: 1; color: Theme.border }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            anchors.left: parent.left
            anchors.leftMargin: 12
            text: "v%1  ·  Qt %2  ·  SDL %3  ·  No cores loaded"
                  .arg(AppInfo.version).arg(AppInfo.qtVersion).arg(AppInfo.sdlVersion)
            color: Theme.textMuted
            font.pixelSize: 11
        }
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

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

    Drawer {
        id: drawer
        width: Math.min(300, window.width * 0.85)
        height: window.height
        interactive: window.compact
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
