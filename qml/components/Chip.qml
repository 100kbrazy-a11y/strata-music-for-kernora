// Filter / assist chip. Selected filter chips get a check and the secondary container colour.
import QtQuick
import "."

Item {
    id: root
    property string text
    property string icon: ""
    property bool selected: false
    property bool filter: true
    property bool closable: false
    property var cs: Style.c
    signal clicked()
    signal closed()
    implicitHeight: 32
    implicitWidth: row.implicitWidth + 24 + (lead.visible ? 0 : 0)

    Rectangle {
        anchors.fill: parent
        radius: mouse.pressed ? 6 : 8
        Behavior on radius { enabled: Style.motion; SpringAnimation { spring: Style.springFast.s; damping: Style.springFast.d; epsilon: 0.2 } }
        color: root.selected ? root.cs.secondaryContainer : "transparent"
        border.width: root.selected ? 0 : 1
        border.color: root.cs.outlineVariant
        Behavior on color { ColorAnimation { duration: Style.fast } }
        StateLayer { id: layer; radius: parent.radius; color: root.selected ? root.cs.onSecondaryContainer : root.cs.onSurfaceVariant; hovered: mouse.containsMouse; pressed: mouse.pressed }
        Row {
            id: row
            anchors.centerIn: parent
            spacing: 6
            Icon {
                id: lead
                visible: (root.filter && root.selected) || root.icon !== ""
                name: root.filter && root.selected ? "check" : root.icon
                size: 18
                color: root.selected ? root.cs.onSecondaryContainer : root.cs.primary
                anchors.verticalCenter: parent.verticalCenter
            }
            MText {
                text: root.text
                role: "labelLarge"
                color: root.selected ? root.cs.onSecondaryContainer : root.cs.onSurfaceVariant
                anchors.verticalCenter: parent.verticalCenter
            }
            Icon {
                visible: root.closable
                name: "close"; size: 18
                color: root.cs.onSurfaceVariant
                anchors.verticalCenter: parent.verticalCenter
                MouseArea { anchors.fill: parent; anchors.margins: -6; onClicked: root.closed() }
            }
        }
    }
    MouseArea { id: mouse; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onPressed: (m) => layer.ripple(m.x, m.y); onClicked: root.clicked(); z: -1 }
}
