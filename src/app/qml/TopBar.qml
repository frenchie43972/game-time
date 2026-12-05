import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ToolBar {
    id: root

    property bool compact: false
    property bool showSearch: true
    signal menuRequested()
    signal settingsRequested()
    signal couchRequested()
    signal helpRequested()

    implicitHeight: 56

    background: Rectangle {
        color: Theme.surface
        Rectangle {
            anchors.bottom: parent.bottom
            width: parent.width
            height: 1
            color: Theme.border
        }
    }

    component IconButton: ToolButton {
        id: btn
        implicitWidth: 40
        implicitHeight: 40
        font.pixelSize: 18
        contentItem: Text {
            text: btn.text
            font: btn.font
            color: Theme.text
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
        background: Rectangle {
            radius: Theme.radius
            color: btn.down ? Theme.surfaceRaised : btn.hovered ? Qt.rgba(1, 1, 1, 0.06) : "transparent"
        }
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 12
        anchors.rightMargin: 12
        spacing: 12

        IconButton {
            visible: root.compact
            text: "☰"
            Accessible.name: "Open menu"
            onClicked: root.menuRequested()
        }

        // Logo
        Row {
            spacing: 10
            Rectangle {
                width: 22; height: 22; radius: 5
                anchors.verticalCenter: parent.verticalCenter
                color: Theme.accent
                Rectangle {   // cartridge label notch
                    width: 12; height: 4; radius: 1
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: 5
                    color: Theme.accentText
                    opacity: 0.6
                }
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: "GAME TIME"
                color: Theme.text
                font.pixelSize: 16
                font.weight: Font.Bold
                font.letterSpacing: 3
            }
        }

        Item { Layout.fillWidth: true }

        TextField {
            id: search
            visible: root.showSearch
            text: Library.games.search
            onTextEdited: Library.games.search = text
            Keys.onEscapePressed: { text = ""; Library.games.search = "" }
            selectByMouse: true
            Layout.preferredWidth: Math.min(320, root.width * 0.38)
            placeholderText: "Search games"
            placeholderTextColor: Theme.textMuted
            color: Theme.text
            font.pixelSize: 14
            leftPadding: 12
            background: Rectangle {
                implicitHeight: 36
                radius: Theme.radius
                color: Theme.bg
                border.width: 1
                border.color: search.activeFocus ? Theme.accent : Theme.border
            }
        }

        IconButton {
            text: "🎮"
            Accessible.name: "Couch mode"
            ToolTip.visible: hovered
            ToolTip.delay: 500
            ToolTip.text: "Couch mode: full screen for gamepads (F12, or Start on a pad)"
            onClicked: root.couchRequested()
        }

        IconButton {
            text: "?"
            font.weight: Font.Bold
            Accessible.name: "Help"
            ToolTip.visible: hovered
            ToolTip.delay: 500
            ToolTip.text: "Help: manual and controls (F1)"
            onClicked: root.helpRequested()
        }

        IconButton {
            text: "⚙"
            Accessible.name: "Settings"
            ToolTip.visible: hovered
            ToolTip.delay: 500
            ToolTip.text: "Settings"
            onClicked: root.settingsRequested()
        }
    }
}
