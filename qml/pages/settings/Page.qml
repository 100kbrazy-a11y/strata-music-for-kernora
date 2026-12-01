// The scrolling body of a settings page.
import QtQuick
import "../../components"

Flickable {
    id: root
    property string title
    default property alias content: col.data
    contentHeight: col.implicitHeight + 64
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    Column {
        id: col
        x: 28; y: 28
        width: root.width - 56
        spacing: 24
        MText { text: root.title; role: "headlineMedium"; font.weight: Font.Medium }
    }
}
