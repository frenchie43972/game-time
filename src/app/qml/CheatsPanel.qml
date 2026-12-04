import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts

// In-game cheat menu (F9): the game's cheat list, .cht import, and memory search.
// The game is paused while it's open.
FocusScope {
    id: root

    property bool opened: false
    property bool wasPaused: false
    property int tab: 0          // 0 = cheats, 1 = memory search
    property int editIndex: -1   // cheat being edited, -1 = adding a new one
    signal closed()

    visible: opened

    function open() {
        if (opened || !Cheats.available)
            return
        wasPaused = GameController.paused
        GameController.setPaused(true)
        opened = true
        forceActiveFocus()
        if (tab === 1)
            Cheats.refreshCandidates()
    }
    function close() {
        if (!opened)
            return
        opened = false
        clearForm()
        GameController.setPaused(wasPaused)
        closed()
    }
    function clearForm() {
        editIndex = -1
        descField.text = ""
        codeField.text = ""
        formError.text = ""
    }
    function submitForm() {
        const error = editIndex >= 0 ? Cheats.updateCheat(editIndex, descField.text, codeField.text)
                                     : Cheats.addCheat(descField.text, codeField.text)
        if (error === "")
            clearForm()
        else
            formError.text = error
    }

    Connections {
        target: Cheats
        function onAvailableChanged() { if (!Cheats.available) root.close() }
    }

    Keys.onPressed: event => {
        if (event.key === Qt.Key_Escape || event.key === Qt.Key_F9) {
            root.close()
            event.accepted = true
        }
    }

    FileDialog {
        id: chtDialog
        title: "Import cheats"
        nameFilters: ["Cheat files (*.cht)", "All files (*)"]
        currentFolder: Cheats.cheatsFolder
        onAccepted: Cheats.importCht(selectedFile)
    }

    component Field: TextField {
        id: field
        selectByMouse: true
        placeholderTextColor: Theme.textMuted
        color: Theme.text
        font.pixelSize: 13
        leftPadding: 10
        background: Rectangle {
            implicitHeight: 34
            radius: Theme.radius
            color: Theme.bg
            border.width: 1
            border.color: field.activeFocus ? Theme.accent : Theme.border
        }
    }

    component TabButton: AppButton {
        property int index
        primary: root.tab === index
        onClicked: {
            root.tab = index
            if (index === 1)
                Cheats.refreshCandidates()
        }
    }

    component Muted: Text {
        color: Theme.textMuted
        font.pixelSize: 12
        wrapMode: Text.WordWrap
        Layout.fillWidth: true
    }

    // Dim the game; clicking outside the card closes the menu.
    Rectangle {
        anchors.fill: parent
        color: "#b3000000"
        MouseArea {
            anchors.fill: parent
            onClicked: root.close()
        }
    }

    Rectangle {
        id: card
        anchors.centerIn: parent
        width: Math.min(parent.width - 32, 760)
        height: Math.min(parent.height - 32, 680)
        radius: 12
        color: Theme.surface
        border.width: 1
        border.color: Theme.border

        MouseArea { anchors.fill: parent } // keep clicks inside the card

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 20
            spacing: 14

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Text {
                    text: "Cheats"
                    color: Theme.text
                    font.pixelSize: 20
                    font.weight: Font.DemiBold
                }
                Text {
                    Layout.fillWidth: true
                    text: GameController.title
                    color: Theme.textMuted
                    font.pixelSize: 13
                    elide: Text.ElideRight
                }
                TabButton { text: "Codes"; index: 0 }
                TabButton { text: "Memory search"; index: 1 }
                AppButton { text: "Close"; onClicked: root.close() }
            }

            // --- Codes ---------------------------------------------------------
            ColumnLayout {
                visible: root.tab === 0
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 10

                GridLayout {
                    Layout.fillWidth: true
                    columns: 2
                    columnSpacing: 8
                    rowSpacing: 8
                    Field {
                        id: descField
                        Layout.fillWidth: true
                        Layout.columnSpan: 2
                        placeholderText: "Description (optional)"
                        onAccepted: root.submitForm()
                    }
                    Field {
                        id: codeField
                        Layout.fillWidth: true
                        placeholderText: "Code: Game Genie, GameShark, Action Replay or raw. Join several with +"
                        font.family: "Consolas"
                        onAccepted: root.submitForm()
                    }
                    RowLayout {
                        spacing: 8
                        AppButton {
                            primary: true
                            text: root.editIndex >= 0 ? "Save" : "Add cheat"
                            onClicked: root.submitForm()
                        }
                        AppButton {
                            visible: root.editIndex >= 0
                            text: "Cancel"
                            onClicked: root.clearForm()
                        }
                        AppButton {
                            visible: root.editIndex < 0
                            text: "Import .cht…"
                            onClicked: chtDialog.open()
                        }
                    }
                }
                Text {
                    id: formError
                    visible: text !== ""
                    color: Theme.accent
                    font.pixelSize: 12
                }

                Muted {
                    visible: Cheats.cheats.length === 0
                    Layout.topMargin: 12
                    text: "No cheats for this game yet. Type a code above, import a libretro .cht file, "
                          + "or find one yourself with Memory search.\n\n"
                          + "Codes are decoded by the emulator core, so the formats it knows work: Game Genie on NES, "
                          + "SNES and Genesis; Pro Action Replay on SNES and Genesis; GameShark on PS1 and Game Boy. "
                          + "RAM:<address>=<value> (hex) writes system RAM directly."
                }

                ListView {
                    id: list
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: 6
                    boundsBehavior: Flickable.StopAtBounds
                    ScrollBar.vertical: ScrollBar {}
                    model: Cheats.cheats

                    delegate: Rectangle {
                        required property var modelData
                        required property int index
                        width: list.width - 10
                        height: 52
                        radius: Theme.radius
                        color: root.editIndex === index ? Theme.surfaceRaised : Theme.bg
                        border.width: 1
                        border.color: Theme.border

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 8
                            anchors.rightMargin: 8
                            spacing: 8
                            Switch {
                                checked: modelData.enabled
                                onToggled: Cheats.setCheatEnabled(index, checked)
                            }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2
                                Text {
                                    Layout.fillWidth: true
                                    text: modelData.description
                                    color: Theme.text
                                    font.pixelSize: 13
                                    elide: Text.ElideRight
                                }
                                Text {
                                    Layout.fillWidth: true
                                    text: modelData.code
                                    color: Theme.textMuted
                                    font.pixelSize: 11
                                    font.family: "Consolas"
                                    elide: Text.ElideRight
                                }
                            }
                            AppButton {
                                text: "Edit"
                                onClicked: {
                                    root.editIndex = index
                                    descField.text = modelData.description
                                    codeField.text = modelData.code
                                    formError.text = ""
                                    codeField.forceActiveFocus()
                                }
                            }
                            AppButton {
                                text: "Delete"
                                onClicked: {
                                    if (root.editIndex === index)
                                        root.clearForm()
                                    else if (root.editIndex > index)
                                        root.editIndex--
                                    Cheats.removeCheat(index)
                                }
                            }
                        }
                    }
                }
            }

            // --- Memory search -------------------------------------------------
            ColumnLayout {
                visible: root.tab === 1
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 10

                Muted {
                    visible: Cheats.ramSize === 0
                    text: "This core doesn't give access to the system's RAM, so memory search isn't available for this game."
                }
                Muted {
                    visible: Cheats.ramSize < 0
                    text: "Reading memory…"
                }

                // Not searching yet
                ColumnLayout {
                    visible: Cheats.ramSize > 0 && !Cheats.searchActive
                    Layout.fillWidth: true
                    spacing: 10
                    Muted {
                        text: "Find where the game keeps a number, like lives or health:\n"
                              + "1. Start a search.  2. Close this menu and play until the number changes.  "
                              + "3. Come back and keep only addresses that changed the same way (or that equal the "
                              + "number on screen). Repeat until a few are left, then turn one into a cheat.\n\n"
                              + "System RAM: " + Cheats.ramSize.toLocaleString(Qt.locale(), 'f', 0) + " bytes."
                    }
                    RowLayout {
                        spacing: 8
                        AppButton { text: "Start 8-bit search"; primary: true; enabled: !Cheats.searchBusy; onClicked: Cheats.startSearch(1) }
                        AppButton { text: "Start 16-bit search"; enabled: !Cheats.searchBusy; onClicked: Cheats.startSearch(2) }
                    }
                }

                // Searching
                ColumnLayout {
                    visible: Cheats.ramSize > 0 && Cheats.searchActive
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: 10

                    Text {
                        Layout.fillWidth: true
                        color: Theme.text
                        font.pixelSize: 14
                        text: Cheats.candidateCount.toLocaleString(Qt.locale(), 'f', 0)
                              + (Cheats.candidateCount === 1 ? " address" : " addresses")
                              + "  ·  " + (Cheats.searchBytes === 2 ? "16-bit" : "8-bit")
                              + "  ·  " + Cheats.searchFilters + (Cheats.searchFilters === 1 ? " filter" : " filters")
                    }
                    Flow {
                        Layout.fillWidth: true
                        spacing: 8
                        AppButton { text: "Changed"; enabled: !Cheats.searchBusy; onClicked: Cheats.filterSearch(1, "") }
                        AppButton { text: "Unchanged"; enabled: !Cheats.searchBusy; onClicked: Cheats.filterSearch(2, "") }
                        AppButton { text: "Increased"; enabled: !Cheats.searchBusy; onClicked: Cheats.filterSearch(3, "") }
                        AppButton { text: "Decreased"; enabled: !Cheats.searchBusy; onClicked: Cheats.filterSearch(4, "") }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        Field {
                            id: valueField
                            Layout.preferredWidth: 140
                            placeholderText: "Value (12, 0x0C)"
                            onAccepted: equalButton.clicked()
                        }
                        AppButton {
                            id: equalButton
                            text: "Equal to value"
                            enabled: !Cheats.searchBusy
                            onClicked: searchError.text = Cheats.filterSearch(0, valueField.text)
                        }
                        Text {
                            id: searchError
                            Layout.fillWidth: true
                            color: Theme.accent
                            font.pixelSize: 12
                            elide: Text.ElideRight
                        }
                        AppButton { text: "Refresh"; enabled: !Cheats.searchBusy; onClicked: Cheats.refreshCandidates() }
                        AppButton { text: "New search"; onClicked: { searchError.text = ""; Cheats.endSearch() } }
                    }

                    Muted {
                        visible: Cheats.candidateCount > Cheats.candidates.length
                        text: "Showing the first " + Cheats.candidates.length + ". Keep filtering to narrow it down."
                    }
                    Muted {
                        visible: Cheats.candidateCount === 0
                        text: "Nothing matched. Start a new search."
                    }

                    RowLayout {
                        visible: Cheats.candidates.length > 0
                        Layout.fillWidth: true
                        Layout.leftMargin: 10
                        spacing: 8
                        Muted { text: "Address"; Layout.preferredWidth: 90; Layout.fillWidth: false }
                        Muted { text: "Last search"; Layout.preferredWidth: 90; Layout.fillWidth: false }
                        Muted { text: "Now"; Layout.preferredWidth: 70; Layout.fillWidth: false }
                        Muted { text: "Hold at" }
                    }

                    ListView {
                        id: candidates
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        spacing: 4
                        boundsBehavior: Flickable.StopAtBounds
                        ScrollBar.vertical: ScrollBar {}
                        model: Cheats.candidates

                        delegate: Rectangle {
                            required property var modelData
                            width: candidates.width - 10
                            height: 42
                            radius: Theme.radius
                            color: Theme.bg

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 10
                                anchors.rightMargin: 6
                                spacing: 8
                                Text {
                                    Layout.preferredWidth: 90
                                    text: modelData.addressText
                                    color: Theme.text
                                    font.family: "Consolas"
                                    font.pixelSize: 13
                                }
                                Text {
                                    Layout.preferredWidth: 90
                                    text: modelData.last
                                    color: Theme.textMuted
                                    font.pixelSize: 13
                                }
                                Text {
                                    Layout.preferredWidth: 70
                                    text: modelData.now
                                    color: modelData.now !== modelData.last ? Theme.accent : Theme.text
                                    font.pixelSize: 13
                                }
                                Field {
                                    id: holdValue
                                    Layout.preferredWidth: 80
                                    text: modelData.now
                                }
                                Field {
                                    id: holdName
                                    Layout.fillWidth: true
                                    placeholderText: "Name (e.g. Infinite lives)"
                                }
                                AppButton {
                                    text: "Add cheat"
                                    onClicked: {
                                        const error = Cheats.addSearchCheat(modelData.address, holdValue.text, holdName.text)
                                        searchError.text = error
                                        if (error === "")
                                            holdName.text = ""
                                    }
                                }
                            }
                        }
                    }
                }
                Item { Layout.fillHeight: true; visible: !Cheats.searchActive || Cheats.ramSize <= 0 }
            }
        }
    }
}
