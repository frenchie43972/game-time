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
                             + "Games are named using the No-Intro databases, which are downloaded once."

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
                title: "Controls"
                description: "Keyboard layout for player 1. Remapping and gamepads come in a later phase."
                GridLayout {
                    Layout.fillWidth: true
                    columns: root.width < 600 ? 2 : 4
                    columnSpacing: 16
                    rowSpacing: 8
                    Repeater {
                        model: GameController.keyBindings
                        delegate: RowLayout {
                            required property var modelData
                            Layout.fillWidth: true
                            Layout.columnSpan: 2
                            spacing: 12
                            Text {
                                Layout.preferredWidth: 140
                                text: modelData.action
                                color: Theme.textMuted
                                font.pixelSize: 13
                                elide: Text.ElideRight
                            }
                            Rectangle {
                                implicitWidth: keyText.implicitWidth + 16
                                implicitHeight: 24
                                radius: 5
                                color: Theme.surfaceRaised
                                border.width: 1
                                border.color: Theme.border
                                Text {
                                    id: keyText
                                    anchors.centerIn: parent
                                    text: modelData.keys
                                    color: Theme.text
                                    font.pixelSize: 12
                                }
                            }
                            Item { Layout.fillWidth: true }
                        }
                    }
                }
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
