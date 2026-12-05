import QtCore
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts

// Help: the user manual (docs/MANUAL.md, built into the app), with the
// player's current controls first since those can be changed.
Item {
    id: root

    signal backRequested()
    signal controlsRequested()

    readonly property int margin: width < 600 ? 16 : 32
    property string saveMessage: ""

    // Current controls as a Markdown section, added to the end of the PDF.
    function controlsMarkdown() {
        const rows = Input.bindings.map(b => "| " + b.label + " | " + (b.key || "none") + " | " + (b.pad || "none") + " |")
        return "## Your controls\n\nThe controls set up in this copy of Game Time when this manual was saved.\n\n"
               + "| Action | Keyboard | Gamepad |\n|---|---|---|\n" + rows.join("\n") + "\n"
    }

    FileDialog {
        id: pdfDialog
        title: "Save the manual as PDF"
        fileMode: FileDialog.SaveFile
        defaultSuffix: "pdf"
        nameFilters: ["PDF files (*.pdf)"]
        currentFolder: StandardPaths.writableLocation(StandardPaths.DocumentsLocation)
        onAccepted: {
            const ok = AppInfo.saveManualPdf(selectedFile.toString(), root.controlsMarkdown())
            root.saveMessage = ok ? "Saved: " + decodeURIComponent(selectedFile.toString().replace(/^file:\/\/\//, ""))
                                  : "Couldn't save the PDF there."
        }
    }

    Flickable {
        id: flick
        anchors.fill: parent
        contentHeight: column.implicitHeight + root.margin * 2
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}

        ColumnLayout {
            id: column
            x: root.margin
            y: root.margin
            width: Math.min(root.width - root.margin * 2, 820)
            spacing: 24

            Flow {
                Layout.fillWidth: true
                spacing: 12
                AppButton { text: "←  Library"; onClicked: root.backRequested() }
                Text {
                    text: "Help"
                    color: Theme.text
                    font.pixelSize: 26
                    font.weight: Font.Bold
                    height: 36
                    verticalAlignment: Text.AlignVCenter
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 8
                Flow {
                    Layout.fillWidth: true
                    spacing: 10
                    AppButton { primary: true; text: "Save as PDF…"; onClicked: pdfDialog.open() }
                    AppButton { text: "Change controls"; onClicked: root.controlsRequested() }
                }
                Text {
                    Layout.fillWidth: true
                    visible: root.saveMessage !== ""
                    text: root.saveMessage
                    color: Theme.textMuted
                    font.pixelSize: 12
                    wrapMode: Text.WrapAnywhere
                }
            }

            // Current controls (live: reflects any remapping).
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 10
                Text {
                    text: "Your controls"
                    color: Theme.text
                    font.pixelSize: 17
                    font.weight: Font.DemiBold
                }
                Text {
                    Layout.fillWidth: true
                    text: "What each button does right now, including any you have changed. On a gamepad, hotkeys need Back held."
                    color: Theme.textMuted
                    font.pixelSize: 13
                    wrapMode: Text.WordWrap
                }
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: bindingList.implicitHeight + 16
                    radius: 10
                    color: Theme.surface
                    border.width: 1
                    border.color: Theme.border
                    ColumnLayout {
                        id: bindingList
                        x: 16; y: 8
                        width: parent.width - 32
                        spacing: 0
                        RowLayout {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 30
                            spacing: 12
                            Text { Layout.fillWidth: true; text: "Action"; color: Theme.textMuted; font.pixelSize: 12 }
                            Text { Layout.preferredWidth: Math.min(150, bindingList.width * 0.28); text: "Keyboard"; color: Theme.textMuted; font.pixelSize: 12 }
                            Text { Layout.preferredWidth: Math.min(170, bindingList.width * 0.3); text: "Gamepad"; color: Theme.textMuted; font.pixelSize: 12 }
                        }
                        Repeater {
                            model: Input.bindings
                            delegate: RowLayout {
                                required property var modelData
                                Layout.fillWidth: true
                                Layout.preferredHeight: 28
                                spacing: 12
                                Text {
                                    Layout.fillWidth: true
                                    text: modelData.label
                                    color: Theme.text
                                    font.pixelSize: 13
                                    font.weight: modelData.hotkey ? Font.Normal : Font.Medium
                                    elide: Text.ElideRight
                                }
                                Text {
                                    Layout.preferredWidth: Math.min(150, bindingList.width * 0.28)
                                    text: modelData.key || "—"
                                    color: modelData.key ? Theme.text : Theme.textMuted
                                    font.pixelSize: 13
                                    elide: Text.ElideRight
                                }
                                Text {
                                    Layout.preferredWidth: Math.min(170, bindingList.width * 0.3)
                                    text: modelData.pad || "—"
                                    color: modelData.pad ? Theme.text : Theme.textMuted
                                    font.pixelSize: 13
                                    elide: Text.ElideRight
                                }
                            }
                        }
                    }
                }
            }

            // The manual.
            Text {
                Layout.fillWidth: true
                text: AppInfo.manual()
                textFormat: Text.MarkdownText
                wrapMode: Text.WordWrap
                color: Theme.text
                linkColor: Theme.accent
                font.pixelSize: 14
                lineHeight: 1.15
                onLinkActivated: link => Qt.openUrlExternally(link)
            }
        }
    }
}
