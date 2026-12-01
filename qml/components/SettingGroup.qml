// A card of settings with a small coloured title, like Kernora's settings pages.
import QtQuick
import "."

Column {
    id: root
    property string title: ""
    default property alias rows: card.data
    width: parent ? parent.width : 600
    spacing: 8
    MText { visible: root.title !== ""; x: 16; text: root.title; role: "titleSmall"; color: Style.c.primary }
    Rectangle {
        width: parent.width
        height: card.implicitHeight + 8
        radius: 24
        color: Style.c.surfaceContainer
        Column { id: card; y: 4; width: parent.width }
    }
}
