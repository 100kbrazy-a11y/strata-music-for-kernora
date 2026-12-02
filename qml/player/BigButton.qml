// A wide tonal skip button for the player's button group; it squashes when pressed.
import QtQuick
import Strata.Core
import "../components"

Item {
    id: root
    property string icon
    property var cs: Theme.cover
    signal clicked()
    width: 84; height: 72
    Rectangle {
        anchors.fill: parent
        radius: m.pressed ? 18 : height / 2
        color: root.cs.secondaryContainer
        Behavior on radius { enabled: Style.motion; SpringAnimation { spring: Style.springFast.s; damping: Style.springFast.d; epsilon: 0.2 } }
        scale: m.pressed ? 0.92 : 1
        Behavior on scale { enabled: Style.motion; SpringAnimation { spring: Style.springFast.s; damping: Style.springFast.d; epsilon: 0.002 } }
        StateLayer { radius: parent.radius; color: root.cs.onSecondaryContainer; hovered: m.containsMouse; pressed: m.pressed }
        Icon { anchors.centerIn: parent; name: root.icon; fill: true; size: 36; color: root.cs.onSecondaryContainer }
    }
    MouseArea { id: m; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: root.clicked() }
}
