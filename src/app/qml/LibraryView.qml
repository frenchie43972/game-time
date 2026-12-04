import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts

Item {
    id: root

    FileDialog {
        id: fileDialog
        title: "Open a game"
        nameFilters: GameController.romNameFilters
        onAccepted: GameController.openRom(selectedFile.toString())
    }

    property string systemId: "all"
    readonly property var entry: SystemCatalog.find(systemId)
    readonly property bool isSystem: entry !== null && entry.maker !== undefined
    readonly property int margin: width < 600 ? 16 : 32

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: root.margin
        spacing: 20

        // Header
        RowLayout {
            Layout.fillWidth: true
            spacing: 16

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2
                Text {
                    Layout.fillWidth: true
                    text: root.entry ? root.entry.name : ""
                    color: Theme.text
                    font.pixelSize: root.width < 600 ? 22 : 28
                    font.weight: Font.Bold
                    elide: Text.ElideRight
                }
                Text {
                    text: root.isSystem ? root.entry.maker + " · " + root.entry.year
                                        : "Your collection"
                    color: Theme.textMuted
                    font.pixelSize: 13
                }
            }

            Text {
                text: "0 games"
                color: Theme.textMuted
                font.pixelSize: 13
            }
        }

        // Empty state (replaced by the game grid in Phase 2)
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: 12
            color: Theme.surface
            border.width: 1
            border.color: Theme.border

            ColumnLayout {
                anchors.centerIn: parent
                width: Math.min(parent.width - 48, 440)
                spacing: 14

                // Cartridge illustration
                Rectangle {
                    Layout.alignment: Qt.AlignHCenter
                    Layout.bottomMargin: 6
                    width: 72; height: 64; radius: 8
                    color: Theme.surfaceRaised
                    border.width: 2
                    border.color: root.isSystem ? root.entry.color : Theme.accent
                    Rectangle {
                        width: 48; height: 26; radius: 3
                        anchors.horizontalCenter: parent.horizontalCenter
                        y: 10
                        color: root.isSystem ? root.entry.color : Theme.accent
                        opacity: 0.85
                    }
                    Row {
                        anchors.horizontalCenter: parent.horizontalCenter
                        anchors.bottom: parent.bottom
                        anchors.bottomMargin: 7
                        spacing: 4
                        Repeater {
                            model: 6
                            Rectangle { width: 4; height: 8; radius: 1; color: Theme.border }
                        }
                    }
                }

                Text {
                    Layout.fillWidth: true
                    text: "No games yet"
                    color: Theme.text
                    font.pixelSize: 20
                    font.weight: Font.DemiBold
                    horizontalAlignment: Text.AlignHCenter
                }
                Text {
                    Layout.fillWidth: true
                    text: "Add a folder with your ROMs and Game Time will identify each game, "
                          + "fetch its box art, and sort it under the right system."
                    color: Theme.textMuted
                    font.pixelSize: 14
                    wrapMode: Text.WordWrap
                    horizontalAlignment: Text.AlignHCenter
                    lineHeight: 1.2
                }

                Button {
                    id: addButton
                    Layout.alignment: Qt.AlignHCenter
                    Layout.topMargin: 6
                    text: GameController.loading ? "Starting…" : "Open game file…"
                    enabled: GameController.coreCount > 0 && !GameController.loading
                    onClicked: fileDialog.open()
                    font.pixelSize: 14
                    font.weight: Font.DemiBold
                    leftPadding: 20
                    rightPadding: 20
                    contentItem: Text {
                        text: addButton.text
                        font: addButton.font
                        color: Theme.accentText
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    background: Rectangle {
                        implicitHeight: 40
                        radius: Theme.radius
                        color: Theme.accent
                        opacity: addButton.enabled ? 1 : 0.45
                    }
                }
                Text {
                    Layout.fillWidth: true
                    text: "Folder scanning arrives in Phase 2. For now, open a game file or drag one onto this window."
                    color: Theme.textMuted
                    font.pixelSize: 12
                    wrapMode: Text.WordWrap
                    horizontalAlignment: Text.AlignHCenter
                }
                Text {
                    Layout.fillWidth: true
                    Layout.topMargin: 4
                    text: GameController.coreCount > 0
                          ? "Installed cores: " + GameController.coresSummary
                          : "No cores found. Put core DLLs (e.g. mesen_libretro.dll) in a “cores” folder next to GameTime.exe."
                    color: GameController.coreCount > 0 ? Theme.textMuted : Theme.accent
                    font.pixelSize: 12
                    wrapMode: Text.WordWrap
                    horizontalAlignment: Text.AlignHCenter
                }
            }
        }
    }
}
