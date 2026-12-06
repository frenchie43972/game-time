import QtQuick
import QtQuick.Controls

// Button in the app's style. `primary` uses the accent color.
Button {
    id: btn

    property bool primary: false

    font.pixelSize: 13
    font.weight: primary ? Font.DemiBold : Font.Normal
    leftPadding: 16
    rightPadding: 16
    hoverEnabled: true
    Keys.onReturnPressed: clicked()
    Keys.onEnterPressed: clicked()

    contentItem: Text {
        text: btn.text
        font: btn.font
        color: btn.primary ? Theme.accentText : Theme.text
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
    background: Rectangle {
        implicitHeight: 36
        implicitWidth: 64
        radius: Theme.radius
        opacity: btn.enabled ? 1 : 0.45
        color: btn.primary ? (btn.down ? Qt.darker(Theme.accent, 1.15) : btn.hovered ? Qt.lighter(Theme.accent, 1.08) : Theme.accent)
                           : (btn.down ? Theme.border : btn.hovered ? Theme.surfaceRaised : Theme.surface)
        // A clear ring when reached with the keyboard or a gamepad.
        border.width: btn.visualFocus ? 2 : btn.primary ? 0 : 1
        border.color: btn.visualFocus ? (btn.primary ? Theme.text : Theme.accent) : Theme.border
    }
}
