import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ItemDelegate {
    id: root

    property string label
    property string detail
    property string glyph       // shown instead of the color dot when set
    property color dotColor: "transparent"
    property bool selected: false
    property int count: -1      // shown on the right when >= 0

    Layout.fillWidth: true
    implicitHeight: detail !== "" ? 48 : 40
    leftPadding: 12
    rightPadding: 12

    background: Rectangle {
        radius: Theme.radius
        color: root.selected ? Theme.surfaceRaised
                             : root.hovered ? Qt.rgba(1, 1, 1, 0.04) : "transparent"

        Rectangle {
            visible: root.selected
            width: 3
            height: parent.height - 16
            radius: 2
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            color: Theme.accent
        }
    }

    contentItem: RowLayout {
        spacing: 10

        Item {
            Layout.preferredWidth: 16
            Layout.preferredHeight: 16

            Rectangle {
                visible: root.glyph === ""
                anchors.centerIn: parent
                width: 10; height: 10; radius: 5
                color: root.dotColor
            }
            Text {
                visible: root.glyph !== ""
                anchors.centerIn: parent
                text: root.glyph
                color: root.selected ? Theme.accent : Theme.textMuted
                font.pixelSize: 14
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 1

            Text {
                Layout.fillWidth: true
                text: root.label
                color: Theme.text
                font.pixelSize: 14
                font.weight: root.selected ? Font.DemiBold : Font.Normal
                elide: Text.ElideRight
            }
            Text {
                Layout.fillWidth: true
                visible: root.detail !== ""
                text: root.detail
                color: Theme.textMuted
                font.pixelSize: 11
                elide: Text.ElideRight
            }
        }

        Text {
            visible: root.count >= 0
            text: root.count
            color: Theme.textMuted
            font.pixelSize: 12
        }
    }
}
