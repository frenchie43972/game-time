import QtQuick

// Full-window game screen with small overlays (pause, fast-forward, key hints).
Rectangle {
    id: root
    color: "black"

    GameView {
        id: view
        anchors.fill: parent
        focus: true
        drawFrame: !filter.visible
    }
    PictureFilter {   // scanlines / CRT
        id: filter
        view: view
        filter: GameSettings.effectiveFilter
    }
    Component.onCompleted: view.forceActiveFocus()

    // Clicking the game area gives it keyboard focus back.
    MouseArea {
        anchors.fill: parent
        onPressed: mouse => { view.forceActiveFocus(); mouse.accepted = false }
    }

    component Badge: Rectangle {
        property alias text: badgeText.text
        width: badgeText.implicitWidth + 20
        height: 28
        radius: 6
        color: "#cc000000"
        Text {
            id: badgeText
            anchors.centerIn: parent
            color: Theme.text
            font.pixelSize: 12
            font.weight: Font.DemiBold
        }
    }

    Row {
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.margins: 16
        spacing: 8

        Badge {
            visible: GameController.fastForward
            text: "▶▶  Fast-forward"
        }
        Badge {
            visible: Input.rewinding
            text: "◀◀  Rewind"
        }
        Badge {
            visible: Input.rewinding
            text: "◀◀  Rewind"
        }
        Badge {
            text: "Slot " + GameController.slot
            opacity: slotFlash.running ? 1 : 0
            visible: opacity > 0
            Behavior on opacity { NumberAnimation { duration: 300 } }
            Timer { id: slotFlash; interval: 1500 }
            Connections {
                target: GameController
                function onSlotChanged() { slotFlash.restart() }
            }
        }
    }

    // Pause overlay
    Rectangle {
        anchors.fill: parent
        color: "#a6000000"
        visible: GameController.paused

        Column {
            anchors.centerIn: parent
            spacing: 10
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "PAUSED"
                color: Theme.text
                font.pixelSize: 34
                font.weight: Font.Bold
                font.letterSpacing: 6
            }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: Input.keyFor("pause") + "  resume    ·    " + Input.keyFor("game_menu") + "  game settings    ·    "
                      + Input.keyFor("quit") + "  back to library"
                color: Theme.textMuted
                font.pixelSize: 14
            }
        }
    }

    // Controls hint, shown briefly when the game starts.
    Rectangle {
        id: hint
        anchors.bottom: parent.bottom
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottomMargin: 16
        width: Math.min(hintText.implicitWidth + 28, root.width - 32)
        height: hintText.height + 16
        radius: 8
        color: "#cc000000"

        Text {
            id: hintText
            anchors.centerIn: parent
            width: Math.min(implicitWidth, root.width - 60)
            wrapMode: Text.WordWrap
            horizontalAlignment: Text.AlignHCenter
            color: Theme.textMuted
            font.pixelSize: 12
            lineHeight: 1.3
            text: Input.hint + (Input.gamepads.length > 0
                  ? "\nGamepad: hold Back for hotkeys (LB rewind, RB fast-forward, B menu, Start library)" : "")
        }

        SequentialAnimation on opacity {
            running: true
            PauseAnimation { duration: 6000 }
            NumberAnimation { to: 0; duration: 800 }
        }
    }

    // In-game menu: resume, save / load, this game's settings, core options.
    Connections {
        target: Input
        function onGameMenuRequested() { menu.open = !menu.open }
    }
    Rectangle {
        id: menu
        property bool open: false
        property bool wasPaused: false
        anchors.fill: parent
        color: "#b3000000"
        visible: open
        z: 10

        onOpenChanged: {
            Input.uiNavigation = open
            if (open) {
                wasPaused = GameController.paused
                if (!wasPaused) GameController.togglePause()
                panel.forceActiveFocus()
            } else {
                if (!wasPaused && GameController.paused) GameController.togglePause()
                view.forceActiveFocus()
            }
        }
        Component.onDestruction: Input.uiNavigation = false

        MouseArea { anchors.fill: parent; onClicked: menu.open = false }

        Rectangle {
            anchors.centerIn: parent
            width: Math.min(560, root.width - 32)
            height: Math.min(panel.implicitHeight + title.height + 40, root.height - 32)
            radius: 12
            color: Theme.surface
            border.width: 1
            border.color: Theme.border
            MouseArea { anchors.fill: parent }   // clicks inside don't close the menu

            Text {
                id: title
                x: 20; y: 16
                width: parent.width - 40
                text: GameController.title
                color: Theme.text
                font.pixelSize: 17
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }
            GameSettingsPanel {
                id: panel
                anchors.top: title.bottom
                anchors.topMargin: 8
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                anchors.margins: 12
                romPath: GameSettings.currentRomPath
                inGame: true
                onCloseRequested: menu.open = false
            }
        }
    }

    // Cheat menu (F9)
    CheatsPanel {
        id: cheatsPanel
        anchors.fill: parent
        onClosed: view.forceActiveFocus()
        Connections {
            target: GameController
            function onCheatsRequested() { cheatsPanel.open() }
        }
    }
}
