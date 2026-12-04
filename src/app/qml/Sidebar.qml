import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root

    property string currentId: "all"
    signal selected(string id)

    color: Theme.surface

    Flickable {
        anchors.fill: parent
        contentHeight: column.implicitHeight + 24
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}

        ColumnLayout {
            id: column
            x: 12
            y: 12
            width: root.width - 24
            spacing: 2

            SectionLabel { text: "LIBRARY" }

            Repeater {
                model: SystemCatalog.collections
                delegate: SidebarItem {
                    required property var modelData
                    label: modelData.name
                    glyph: modelData.glyph
                    count: SystemCatalog.collectionCount(modelData.id)
                    selected: root.currentId === modelData.id
                    onClicked: root.selected(modelData.id)
                }
            }

            SectionLabel { text: "SYSTEMS"; Layout.topMargin: 20 }

            Repeater {
                model: Library.systems
                delegate: SidebarItem {
                    required property var modelData
                    label: modelData.name
                    detail: modelData.maker + " · " + modelData.year
                    dotColor: modelData.color
                    count: modelData.count
                    opacity: modelData.count > 0 || selected ? 1 : 0.55
                    selected: root.currentId === modelData.id
                    onClicked: root.selected(modelData.id)
                }
            }
        }
    }

    // Right-hand divider
    Rectangle {
        anchors.right: parent.right
        width: 1
        height: parent.height
        color: Theme.border
    }
}
