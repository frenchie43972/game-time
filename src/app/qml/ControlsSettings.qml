import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Settings > Controls: keyboard and gamepad bindings. Click a binding, then
// press the key or pad button to use for it.
ColumnLayout {
    id: root
    Layout.fillWidth: true
    spacing: 12

    property string keyCaptureAction: ""   // action waiting for a key

    // Pads connected
    Text {
        Layout.fillWidth: true
        text: Input.gamepads.length === 0
              ? "No gamepad connected. Plug one in at any time; the first is player 1, the second player 2."
              : Input.gamepads.join("   ·   ")
        color: Input.gamepads.length === 0 ? Theme.textMuted : Theme.text
        font.pixelSize: 13
        wrapMode: Text.WordWrap
    }
    Text {
        Layout.fillWidth: true
        text: "On a gamepad, hotkeys need Back (Select / Share) held. In menus and the library the pad moves "
              + "the selection: A to choose, B to go back."
        color: Theme.textMuted
        font.pixelSize: 12
        wrapMode: Text.WordWrap
    }

    component BindingButton: Button {
        id: btn
        property bool capturing: false
        property string binding: ""
        signal cleared()
        implicitWidth: 130
        implicitHeight: 28
        hoverEnabled: true
        contentItem: Text {
            text: btn.capturing ? "Press…" : btn.binding === "" ? "—" : btn.binding
            color: btn.capturing ? Theme.accent : btn.binding === "" ? Theme.textMuted : Theme.text
            font.pixelSize: 12
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
        background: Rectangle {
            radius: 5
            color: btn.capturing ? Theme.bg : btn.hovered ? Theme.border : Theme.surfaceRaised
            border.width: 1
            border.color: btn.capturing ? Theme.accent : Theme.border
        }
        ToolTip.visible: hovered && !capturing
        ToolTip.delay: 600
        ToolTip.text: "Click, then press the new button. Right-click to clear."
        TapHandler {
            acceptedButtons: Qt.RightButton
            onTapped: btn.cleared()
        }
    }

    // Header row
    RowLayout {
        Layout.fillWidth: true
        spacing: 12
        Text { Layout.fillWidth: true; text: "Action"; color: Theme.textMuted; font.pixelSize: 11; font.capitalization: Font.AllUppercase }
        Text { Layout.preferredWidth: 130; text: "Keyboard"; color: Theme.textMuted; font.pixelSize: 11; font.capitalization: Font.AllUppercase }
        Text { Layout.preferredWidth: 130; text: "Gamepad"; color: Theme.textMuted; font.pixelSize: 11; font.capitalization: Font.AllUppercase }
    }

    Repeater {
        model: Input.bindings
        delegate: ColumnLayout {
            id: row
            required property var modelData
            required property int index
            Layout.fillWidth: true
            spacing: 4

            Text {
                visible: row.modelData.hotkey && (row.index === 0 || !Input.bindings[row.index - 1].hotkey)
                Layout.topMargin: 10
                text: "Hotkeys"
                color: Theme.text
                font.pixelSize: 14
                font.weight: Font.DemiBold
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 12
                Text {
                    Layout.fillWidth: true
                    text: row.modelData.label
                    color: Theme.text
                    font.pixelSize: 13
                    elide: Text.ElideRight
                }
                BindingButton {
                    Layout.preferredWidth: 130
                    binding: row.modelData.key
                    capturing: root.keyCaptureAction === row.modelData.id
                    onClicked: {
                        Input.cancelPadCapture()
                        root.keyCaptureAction = row.modelData.id
                        keyCatcher.forceActiveFocus()
                    }
                    onCleared: Input.clearKey(row.modelData.id)
                }
                BindingButton {
                    Layout.preferredWidth: 130
                    binding: row.modelData.pad
                    capturing: Input.padCaptureAction === row.modelData.id
                    onClicked: {
                        root.keyCaptureAction = ""
                        Input.capturePad(row.modelData.id)
                    }
                    onCleared: Input.clearPad(row.modelData.id)
                }
            }
        }
    }

    Text {
        Layout.fillWidth: true
        Layout.topMargin: 6
        text: "Also: Ctrl+R resets the game, Alt+Enter toggles full screen."
        color: Theme.textMuted
        font.pixelSize: 12
    }

    Flow {
        Layout.fillWidth: true
        spacing: 10
        AppButton {
            text: "Cancel"
            visible: root.keyCaptureAction !== "" || Input.padCaptureAction !== ""
            onClicked: { root.keyCaptureAction = ""; Input.cancelPadCapture() }
        }
        AppButton { text: "Restore default controls"; onClicked: Input.resetDefaults() }
    }

    // Takes the next key press while a keyboard binding is being changed.
    Item {
        id: keyCatcher
        width: 0; height: 0
        Keys.priority: Keys.BeforeItem
        Keys.onPressed: event => {
            if (root.keyCaptureAction === "") return
            if (event.isAutoRepeat) { event.accepted = true; return }
            Input.bindKey(root.keyCaptureAction, event.key)
            root.keyCaptureAction = ""
            event.accepted = true
        }
        onActiveFocusChanged: if (!activeFocus) root.keyCaptureAction = ""
    }
}
