import QtQuick

// Full-window game screen with small overlays (pause, fast-forward, key hints).
Rectangle {
    id: root
    color: "black"

    GameView {
        id: view
        anchors.fill: parent
        focus: true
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
                text: "P  resume    ·    Esc  back to library"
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
            text: "Arrows  D-pad  ·  Z / X  B / A  ·  A / S  Y / X  ·  Q / W  L / R  ·  E / R  L2 / R2  ·  Enter  Start  ·  Shift  Select\n"
                  + "F2 / F4  save / load state  ·  F6 / F7  slot  ·  Tab  fast-forward  ·  F8  next disc  ·  F9  cheats  ·  P  pause  ·  "
                  + "F3  scaling  ·  F11  full screen  ·  Esc  library"
        }

        SequentialAnimation on opacity {
            running: true
            PauseAnimation { duration: 6000 }
            NumberAnimation { to: 0; duration: 800 }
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
