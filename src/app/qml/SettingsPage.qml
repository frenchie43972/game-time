import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts

// Settings: game folders, video, audio, controls and storage.
Item {
    id: root

    signal backRequested()

    readonly property int margin: width < 600 ? 16 : 32

    FolderDialog {
        id: folderDialog
        title: "Choose a folder with your games"
        onAccepted: Library.addFolder(selectedFolder.toString())
    }

    FileDialog {
        id: biosDialog
        title: "Choose BIOS files"
        fileMode: FileDialog.OpenFiles
        nameFilters: ["BIOS files (*.bin *.pce *.zip *.rom)", "All files (*)"]
        onAccepted: Library.importBios(selectedFiles)
    }

    component Section: ColumnLayout {
        property alias title: heading.text
        property alias description: desc.text
        default property alias content: body.data
        Layout.fillWidth: true
        spacing: 10
        Text {
            id: heading
            color: Theme.text
            font.pixelSize: 17
            font.weight: Font.DemiBold
        }
        Text {
            id: desc
            Layout.fillWidth: true
            visible: text !== ""
            color: Theme.textMuted
            font.pixelSize: 13
            wrapMode: Text.WordWrap
        }
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: body.implicitHeight + 32
            radius: 10
            color: Theme.surface
            border.width: 1
            border.color: Theme.border
            ColumnLayout {
                id: body
                x: 16; y: 16
                width: parent.width - 32
                spacing: 12
            }
        }
    }

    component SettingRow: RowLayout {
        property alias label: lbl.text
        property alias hint: hintText.text
        Layout.fillWidth: true
        spacing: 16
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2
            Text { id: lbl; color: Theme.text; font.pixelSize: 14 }
            Text {
                id: hintText
                Layout.fillWidth: true
                visible: text !== ""
                color: Theme.textMuted
                font.pixelSize: 12
                wrapMode: Text.WordWrap
            }
        }
    }

    Flickable {
        anchors.fill: parent
        contentHeight: column.implicitHeight + root.margin * 2
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}

        ColumnLayout {
            id: column
            x: root.margin
            y: root.margin
            width: Math.min(root.width - root.margin * 2, 760)
            spacing: 28

            RowLayout {
                spacing: 12
                AppButton { text: "←  Library"; onClicked: root.backRequested() }
                Text {
                    text: "Settings"
                    color: Theme.text
                    font.pixelSize: 26
                    font.weight: Font.Bold
                }
            }

            Section {
                title: "Game folders"
                description: "Game Time looks through these folders (and their subfolders) for games. "
                             + "Games are named using the No-Intro and Redump databases, which are downloaded once."

                Repeater {
                    model: Library.folders
                    delegate: RowLayout {
                        required property var modelData
                        Layout.fillWidth: true
                        spacing: 12
                        Text {
                            Layout.fillWidth: true
                            text: modelData.path
                            color: modelData.available ? Theme.text : Theme.textMuted
                            font.pixelSize: 13
                            elide: Text.ElideMiddle
                        }
                        Text {
                            visible: !modelData.available
                            text: "Not reachable"
                            color: Theme.accent
                            font.pixelSize: 12
                        }
                        AppButton { text: "Remove"; onClicked: Library.removeFolder(modelData.id) }
                    }
                }
                Text {
                    visible: Library.folders.length === 0
                    text: "No folders yet."
                    color: Theme.textMuted
                    font.pixelSize: 13
                }
                Text {
                    visible: Library.busy
                    text: Library.busyText
                    color: Theme.textMuted
                    font.pixelSize: 12
                }
                Flow {
                    Layout.fillWidth: true
                    spacing: 10
                    AppButton { primary: true; text: "Add folder…"; onClicked: folderDialog.open() }
                    AppButton {
                        text: "Rescan"
                        enabled: Library.folders.length > 0 && !Library.busy
                        onClicked: Library.rescan()
                    }
                    AppButton {
                        text: "Update game databases"
                        enabled: Library.folders.length > 0 && !Library.busy
                        onClicked: Library.updateDatabases()
                    }
                }
            }

            Section {
                title: "BIOS files"
                description: "Some systems need a BIOS dumped from your own console. Add the files here: "
                             + "Game Time checks them and gives them the names the emulators expect."

                Repeater {
                    model: Library.bios
                    delegate: RowLayout {
                        required property var modelData
                        Layout.fillWidth: true
                        spacing: 12

                        Rectangle {
                            Layout.alignment: Qt.AlignTop
                            Layout.topMargin: 5
                            width: 10; height: 10; radius: 5
                            color: modelData.color
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2
                            Text {
                                text: modelData.system + "  ·  " + modelData.description
                                color: Theme.text
                                font.pixelSize: 14
                            }
                            Text {
                                Layout.fillWidth: true
                                text: modelData.state === "missing" ? "Accepted files: " + modelData.accepted
                                      : modelData.state === "unverified"
                                        ? modelData.file + " is present but isn't a known good dump. It may still work."
                                        : modelData.file
                                color: Theme.textMuted
                                font.pixelSize: 12
                                wrapMode: Text.WordWrap
                            }
                        }
                        Rectangle {
                            Layout.alignment: Qt.AlignTop
                            implicitWidth: stateText.implicitWidth + 16
                            implicitHeight: 24
                            radius: 12
                            color: modelData.state === "ready" ? "#1f3d2b"
                                   : modelData.state === "unverified" ? "#3d351f" : Theme.surfaceRaised
                            Text {
                                id: stateText
                                anchors.centerIn: parent
                                text: modelData.state === "ready" ? "✓ Ready"
                                      : modelData.state === "unverified" ? "Unverified" : "Missing"
                                color: modelData.state === "ready" ? "#6fdc8c"
                                       : modelData.state === "unverified" ? "#f2c94c" : Theme.textMuted
                                font.pixelSize: 12
                                font.weight: Font.DemiBold
                            }
                        }
                    }
                }
                Flow {
                    Layout.fillWidth: true
                    spacing: 10
                    AppButton { primary: true; text: "Add BIOS files…"; onClicked: biosDialog.open() }
                    AppButton { text: "Open BIOS folder"; onClicked: Library.openBiosFolder() }
                    AppButton { text: "Check again"; onClicked: Library.refreshBios() }
                }
            }

            Section {
                title: "Video"
                SettingRow {
                    label: "Scaling"
                    hint: "Whole-number scaling keeps pixels sharp and even. Press F3 in a game to switch."
                    ComboBox {
                        Layout.preferredWidth: 200
                        model: ["Whole-number scaling", "Fit to window", "Stretch"]
                        currentIndex: GameController.scaleMode
                        onActivated: index => GameController.scaleMode = index
                    }
                }
                SettingRow {
                    label: "Picture filter"
                    hint: "Scanlines and CRT look best at 3x or larger. Games can have their own filter (game settings)."
                    ComboBox {
                        Layout.preferredWidth: 200
                        model: GameSettings.filterNames
                        currentIndex: GameSettings.filter
                        onActivated: index => GameSettings.filter = index
                    }
                }
                SettingRow {
                    label: "Full screen when a game starts"
                    hint: "The window goes back to normal when you return to the library."
                    Switch {
                        checked: GameController.fullscreenOnStart
                        onToggled: GameController.fullscreenOnStart = checked
                    }
                }
            }

            Section {
                title: "Audio"
                SettingRow {
                    label: "Volume"
                    Slider {
                        id: volume
                        Layout.preferredWidth: 200
                        from: 0; to: 100; stepSize: 1
                        value: GameController.volume
                        onMoved: GameController.volume = value
                    }
                    Text {
                        Layout.preferredWidth: 36
                        text: Math.round(volume.value) + "%"
                        color: Theme.textMuted
                        font.pixelSize: 13
                    }
                }
            }

            Section {
                title: "Rewind"
                description: "Hold " + (Input.keyFor("rewind") || "the rewind key") + " (or Back + LB on a gamepad) to play the game backwards. "
                             + "Uses some memory; systems with very large save states (PS1) may not rewind."
                SettingRow {
                    label: "Rewind"
                    Switch {
                        checked: GameSettings.rewind
                        onToggled: GameSettings.rewind = checked
                    }
                }
                SettingRow {
                    label: "How far back"
                    enabled: GameSettings.rewind
                    Slider {
                        id: rewindLength
                        Layout.preferredWidth: 200
                        from: 5; to: 120; stepSize: 5
                        value: GameSettings.rewindSeconds
                        onMoved: GameSettings.rewindSeconds = value
                    }
                    Text {
                        Layout.preferredWidth: 36
                        text: Math.round(rewindLength.value) + " s"
                        color: Theme.textMuted
                        font.pixelSize: 13
                    }
                }
            }

            Section {
                title: "Controls"
                description: "Keyboard and gamepad buttons for player 1, and hotkeys. A second gamepad plays as player 2."
                SettingRow {
                    label: "Ask before leaving a game"
                    hint: "Esc (or Back + Start) asks whether to save a state first. Off: it goes straight back to the library."
                    Switch {
                        checked: GameController.confirmLeave
                        onToggled: GameController.confirmLeave = checked
                    }
                }
                ControlsSettings {}
            }

            Section {
                title: "Storage"
                description: "Saves, save states, BIOS files, box art and the game library are kept here."
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12
                    Text {
                        Layout.fillWidth: true
                        text: Library.dataDir
                        color: Theme.text
                        font.pixelSize: 13
                        elide: Text.ElideMiddle
                    }
                    AppButton { text: "Open folder"; onClicked: Library.openDataFolder() }
                }
            }
        }
    }
}
