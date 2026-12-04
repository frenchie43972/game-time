import QtQuick
import QtQuick.Controls

// One game in the library grid: box art (or a placeholder), title and system.
Item {
    id: root

    required property int index
    required property var gameId
    required property string title
    required property string systemName
    required property color systemColor
    required property string region
    required property bool favorite
    required property string boxArt

    property bool selected: false
    signal clicked()
    signal doubleClicked()

    Component.onCompleted: if (boxArt === "") Library.requestBoxArt(gameId)

    Rectangle {
        id: card
        anchors.fill: parent
        anchors.margins: 6
        radius: Theme.radius + 2
        color: root.selected ? Theme.surfaceRaised : mouse.containsMouse ? Qt.rgba(1, 1, 1, 0.04) : "transparent"
        border.width: root.selected ? 2 : 0
        border.color: Theme.accent

        // Art area
        Item {
            id: artArea
            x: 8; y: 8
            width: parent.width - 16
            height: parent.height - 16 - caption.height

            Rectangle {   // placeholder until (or unless) box art arrives
                anchors.fill: parent
                visible: art.status !== Image.Ready
                radius: Theme.radius
                color: Qt.tint(Theme.surfaceRaised, Qt.rgba(root.systemColor.r, root.systemColor.g, root.systemColor.b, 0.12))
                border.width: 1
                border.color: Theme.border
                Rectangle {   // system-colored label strip
                    anchors.top: parent.top
                    anchors.topMargin: 14
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: parent.width * 0.6
                    height: 6
                    radius: 3
                    color: root.systemColor
                    opacity: 0.8
                }
                Text {
                    anchors.fill: parent
                    anchors.margins: 12
                    text: root.title
                    color: Theme.text
                    opacity: 0.85
                    font.pixelSize: 14
                    font.weight: Font.DemiBold
                    wrapMode: Text.WordWrap
                    elide: Text.ElideRight
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }

            Image {
                id: art
                anchors.fill: parent
                source: root.boxArt
                fillMode: Image.PreserveAspectFit
                verticalAlignment: Image.AlignBottom
                asynchronous: true
                cache: false
                sourceSize.width: 400
                smooth: true
            }

            Rectangle {   // favorite badge
                visible: root.favorite
                anchors.top: parent.top
                anchors.right: parent.right
                anchors.margins: 6
                width: 26; height: 26; radius: 13
                color: Qt.rgba(0, 0, 0, 0.6)
                Text {
                    anchors.centerIn: parent
                    text: "★"
                    color: "#ffc940"
                    font.pixelSize: 15
                }
            }
        }

        Column {
            id: caption
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.margins: 8
            anchors.bottomMargin: 10
            spacing: 2
            topPadding: 8

            Text {
                width: parent.width
                text: root.title
                color: Theme.text
                font.pixelSize: 13
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }
            Text {
                width: parent.width
                text: root.region !== "" ? root.systemName + " · " + root.region : root.systemName
                color: Theme.textMuted
                font.pixelSize: 11
                elide: Text.ElideRight
            }
        }
    }

    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton
        onClicked: root.clicked()
        onDoubleClicked: root.doubleClicked()
    }
}
