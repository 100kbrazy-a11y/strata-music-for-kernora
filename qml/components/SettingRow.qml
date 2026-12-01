// One setting: its name and an explanation on the left, the control on the right (like Kernora's settings).
import QtQuick
import "."

Item {
    id: root
    property string title
    property string help: ""
    property string icon: ""
    default property alias control: holder.data
    property bool clickable: false
    signal clicked()
    width: parent ? parent.width : 400
    implicitHeight: Math.max(72, texts.implicitHeight + 28)
    Rectangle { anchors.fill: parent; radius: 16; color: "transparent"; StateLayer { radius: 16; hovered: root.clickable && m.containsMouse; pressed: root.clickable && m.pressed } }
    MouseArea { id: m; anchors.fill: parent; enabled: root.clickable; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: root.clicked() }
    Icon { id: ic; visible: root.icon !== ""; x: 20; anchors.verticalCenter: parent.verticalCenter; name: root.icon; color: Style.c.onSurfaceVariant }
    Column {
        id: texts
        anchors.left: ic.visible ? ic.right : parent.left
        anchors.leftMargin: ic.visible ? 16 : 20
        anchors.right: holder.left
        anchors.rightMargin: 16
        anchors.verticalCenter: parent.verticalCenter
        spacing: 2
        MText { width: parent.width; text: root.title; role: "bodyLarge"; wrapMode: Text.Wrap; elide: Text.ElideNone }
        MText { visible: root.help !== ""; width: parent.width; text: root.help; role: "bodyMedium"; color: Style.c.onSurfaceVariant; wrapMode: Text.Wrap; elide: Text.ElideNone }
    }
    Item {
        id: holder
        anchors.right: parent.right
        anchors.rightMargin: 20
        anchors.verticalCenter: parent.verticalCenter
        width: childrenRect.width
        height: childrenRect.height
    }
}
