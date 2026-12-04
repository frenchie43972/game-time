import QtQuick
import QtQuick.Controls

// A game's own settings as a list of rows: ↑ / ↓ to move, ← / → to change,
// Enter for actions. Works with a keyboard, a gamepad (through Input's
// interface keys) or the mouse. Used as the in-game menu and on the game's
// details panel.
FocusScope {
    id: root

    property string romPath: ""
    property bool inGame: false          // adds resume / states / core options / quit
    signal closeRequested()

    readonly property var scaleNames: ["Whole-number scaling", "Fit to window", "Stretch"]
    readonly property var rewindLengths: [5, 10, 20, 30, 60, 120]
    property var rows: []

    implicitHeight: list.contentHeight

    function globalLabel(text) { return "Global setting (" + text + ")" }

    function rebuild() {
        const o = romPath !== "" ? GameSettings.overridesFor(romPath) : ({})
        const r = []
        if (inGame) {
            r.push({ kind: "action", id: "resume", label: "Resume" })
            r.push({ kind: "action", id: "save", label: "Save state  (slot " + GameController.slot + ")" })
            r.push({ kind: "action", id: "load", label: "Load state  (slot " + GameController.slot + ")" })
            r.push({ kind: "header", label: "This game's settings" })
        }
        r.push({ kind: "choice", id: "scaleMode", label: "Scaling",
                 choices: [globalLabel(scaleNames[GameController.scaleMode])].concat(scaleNames),
                 index: (o.scaleMode ?? -1) + 1 })
        r.push({ kind: "choice", id: "filter", label: "Picture filter",
                 choices: [globalLabel(GameSettings.filterNames[GameSettings.filter])].concat(GameSettings.filterNames),
                 index: (o.filter ?? -1) + 1 })
        r.push({ kind: "choice", id: "rewind", label: "Rewind",
                 choices: [globalLabel(GameSettings.rewind ? "On" : "Off"), "Off", "On"],
                 index: (o.rewind ?? -1) + 1 })
        const secs = o.rewindSeconds ?? -1
        r.push({ kind: "choice", id: "rewindSeconds", label: "Rewind length",
                 choices: [globalLabel(GameSettings.rewindSeconds + " s")].concat(rewindLengths.map(s => s + " s")),
                 index: secs < 0 ? 0 : Math.max(1, rewindLengths.indexOf(secs) + 1) })

        if (inGame) {
            const opts = GameSettings.coreOptions
            if (opts.length > 0)
                r.push({ kind: "header", label: "Core options (" + GameController.coreName + ") — some apply after a reset" })
            for (const opt of opts) {
                r.push({ kind: "core", id: opt.key, label: opt.description, choices: opt.values,
                         index: Math.max(0, opt.values.indexOf(opt.value)), overridden: opt.overridden })
            }
        }
        if (o.any)
            r.push({ kind: "action", id: "reset", label: "Use global settings for this game" })
        if (inGame)
            r.push({ kind: "action", id: "quit", label: "Back to library" })

        const keep = list.currentIndex
        rows = r
        list.currentIndex = Math.min(Math.max(keep, firstSelectable()), r.length - 1)
        if (rows[list.currentIndex] && rows[list.currentIndex].kind === "header")
            move(1)
    }

    function firstSelectable() {
        for (let i = 0; i < rows.length; ++i)
            if (rows[i].kind !== "header") return i
        return 0
    }

    function move(step) {
        let i = list.currentIndex
        do { i += step } while (i >= 0 && i < rows.length && rows[i].kind === "header")
        if (i >= 0 && i < rows.length) list.currentIndex = i
    }

    function change(row, step) {
        if (!row || (row.kind !== "choice" && row.kind !== "core")) return
        const n = row.choices.length
        const index = (row.index + step + n) % n
        if (row.kind === "core") {
            GameSettings.setCoreOption(row.id, row.choices[index])
        } else if (row.id === "rewindSeconds") {
            GameSettings.setOverride(romPath, row.id, index === 0 ? -1 : rewindLengths[index - 1])
        } else {
            GameSettings.setOverride(romPath, row.id, index - 1)
        }
    }

    function activate(row) {
        if (!row) return
        if (row.kind !== "action") { change(row, 1); return }
        switch (row.id) {
        case "resume": root.closeRequested(); break
        case "save": GameController.saveState(); root.closeRequested(); break
        case "load": GameController.loadState(); root.closeRequested(); break
        case "reset": GameSettings.clearOverrides(romPath); break
        case "quit": root.closeRequested(); GameController.closeGame(); break
        }
    }

    onRomPathChanged: rebuild()
    onInGameChanged: rebuild()
    Component.onCompleted: rebuild()
    Connections {
        target: GameSettings
        function onOverridesChanged(path) { if (path === root.romPath) root.rebuild() }
        function onCoreOptionsChanged() { if (root.inGame) root.rebuild() }
        function onGlobalsChanged() { root.rebuild() }
    }
    Connections {
        target: GameController
        function onSlotChanged() { root.rebuild() }
        function onScaleModeChanged() { root.rebuild() }
    }

    ListView {
        id: list
        anchors.fill: parent
        focus: true
        clip: true
        interactive: contentHeight > height
        boundsBehavior: Flickable.StopAtBounds
        model: root.rows
        keyNavigationEnabled: false
        highlightMoveDuration: 0
        ScrollBar.vertical: ScrollBar {}

        Keys.onPressed: event => {
            const row = root.rows[currentIndex]
            switch (event.key) {
            case Qt.Key_Up: root.move(-1); break
            case Qt.Key_Down: root.move(1); break
            case Qt.Key_Left: root.change(row, -1); break
            case Qt.Key_Right: root.change(row, 1); break
            case Qt.Key_Return: case Qt.Key_Enter: case Qt.Key_Space: root.activate(row); break
            case Qt.Key_Escape: case Qt.Key_Backspace: root.closeRequested(); break
            default: return
            }
            event.accepted = true
        }

        delegate: Item {
            id: rowItem
            required property var modelData
            required property int index
            readonly property bool current: ListView.isCurrentItem && root.activeFocus
            readonly property bool header: modelData.kind === "header"
            width: ListView.view.width
            height: header ? 34 : 40

            Text {
                visible: rowItem.header
                anchors.bottom: parent.bottom
                anchors.bottomMargin: 6
                x: 12
                width: parent.width - 24
                text: rowItem.modelData.label
                color: Theme.textMuted
                font.pixelSize: 11
                font.letterSpacing: 1
                font.capitalization: Font.AllUppercase
                elide: Text.ElideRight
            }

            Rectangle {
                visible: !rowItem.header
                anchors.fill: parent
                anchors.topMargin: 2
                anchors.bottomMargin: 2
                radius: 6
                color: rowItem.current ? Theme.surfaceRaised : mouse.containsMouse ? Qt.rgba(1, 1, 1, 0.04) : "transparent"
                border.width: rowItem.current ? 1 : 0
                border.color: Theme.accent

                MouseArea {
                    id: mouse
                    anchors.fill: parent
                    hoverEnabled: true
                    onClicked: {
                        list.currentIndex = rowItem.index
                        root.forceActiveFocus()
                        if (rowItem.modelData.kind === "action") root.activate(rowItem.modelData)
                    }
                }

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    x: 12
                    width: rowItem.modelData.kind === "action" ? parent.width - 24 : parent.width * 0.45
                    text: (rowItem.modelData.overridden ? "• " : "") + rowItem.modelData.label
                    color: rowItem.modelData.id === "quit" ? Theme.accent : Theme.text
                    font.pixelSize: 13
                    font.weight: rowItem.modelData.kind === "action" ? Font.DemiBold : Font.Normal
                    elide: Text.ElideRight
                }

                Row {
                    visible: rowItem.modelData.kind === "choice" || rowItem.modelData.kind === "core"
                    anchors.right: parent.right
                    anchors.rightMargin: 6
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 4
                    component Arrow: Text {
                        signal clicked()
                        width: 24; height: 28
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                        color: arrowMouse.containsMouse ? Theme.text : Theme.textMuted
                        font.pixelSize: 16
                        MouseArea {
                            id: arrowMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            onClicked: parent.clicked()
                        }
                    }
                    Arrow {
                        text: "‹"
                        onClicked: { list.currentIndex = rowItem.index; root.change(rowItem.modelData, -1) }
                    }
                    Text {
                        width: Math.min(220, rowItem.width * 0.45)
                        anchors.verticalCenter: parent.verticalCenter
                        horizontalAlignment: Text.AlignHCenter
                        text: rowItem.modelData.choices ? rowItem.modelData.choices[rowItem.modelData.index] ?? "" : ""
                        color: rowItem.modelData.index === 0 && rowItem.modelData.kind === "choice" ? Theme.textMuted : Theme.text
                        font.pixelSize: 13
                        elide: Text.ElideRight
                    }
                    Arrow {
                        text: "›"
                        onClicked: { list.currentIndex = rowItem.index; root.change(rowItem.modelData, 1) }
                    }
                }
            }
        }
    }
}
