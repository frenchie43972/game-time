import QtQuick

// Short status messages ("Saved state 1", errors). Text comes from GameController.toast.
Rectangle {
    id: root

    property string text: GameController.toast
    property string shownText   // keeps the last message visible while fading out

    onTextChanged: if (text !== "") shownText = text

    width: Math.min(label.implicitWidth + 32, (parent ? parent.width : 600) - 32)
    height: label.implicitHeight + 16
    radius: Theme.radius
    color: "#e6202432"
    border.width: 1
    border.color: Theme.border
    opacity: text !== "" ? 1 : 0
    visible: opacity > 0

    Behavior on opacity { NumberAnimation { duration: 180 } }

    Text {
        id: label
        anchors.centerIn: parent
        width: Math.min(implicitWidth, root.width - 32)
        text: root.shownText
        color: Theme.text
        font.pixelSize: 13
        wrapMode: Text.WordWrap
        horizontalAlignment: Text.AlignHCenter
    }
}
