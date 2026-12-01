// A small pill to filter what a page shows.
import QtQuick
import "."

Rectangle {
    id: root
    property alias text: input.text
    property string placeholder: "Filter"
    width: 300; height: 48; radius: 24
    color: Style.c.surfaceContainerHigh
    Icon { id: fi; x: 14; anchors.verticalCenter: parent.verticalCenter; name: "filter_list"; size: 20; color: Style.c.onSurfaceVariant }
    TextInput {
        id: input
        anchors.left: fi.right; anchors.leftMargin: 10; anchors.right: clear.left; anchors.rightMargin: 4
        anchors.verticalCenter: parent.verticalCenter
        font.family: Style.font; font.pixelSize: 15
        color: Style.c.onSurface
        clip: true
        selectByMouse: true
        selectionColor: Style.alpha(Style.c.primary, 0.35)
        MText { visible: !input.text && !input.activeFocus; text: root.placeholder; role: "bodyLarge"; color: Style.c.onSurfaceVariant; anchors.verticalCenter: parent.verticalCenter }
        Keys.onEscapePressed: { text = ""; focus = false }
    }
    IconButton { id: clear; anchors.right: parent.right; anchors.rightMargin: 4; anchors.verticalCenter: parent.verticalCenter; size: 36; icon: "close"; visible: input.text !== ""; onClicked: input.text = "" }
}
