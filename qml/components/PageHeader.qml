// The big expressive title at the top of a page, with a subtitle and room for buttons and chips under it.
import QtQuick
import "."

Column {
    id: root
    property string title
    property string subtitle: ""
    default property alias actions: actionRow.data
    spacing: 8
    MText { text: root.title; role: "displaySmall"; font.weight: Font.Medium; width: parent.width }
    MText { visible: root.subtitle !== ""; text: root.subtitle; role: "bodyLarge"; color: Style.c.onSurfaceVariant; width: parent.width }
    Item { width: 1; height: 8; visible: actionRow.children.length > 0 }
    Flow { id: actionRow; width: parent.width; spacing: 8 }
}
