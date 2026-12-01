// The play/pause button: a soft square while paused that blooms into a slowly turning cookie while music plays.
import QtQuick
import Strata.Core
import "."

Item {
    id: root
    property real size: 56
    property color color: Style.c.primary
    property color iconColor: Style.c.onPrimary
    property bool playing: Player.playing
    signal clicked()
    width: size; height: size
    MaterialShape {
        id: s
        anchors.fill: parent
        shape: "squircle"
        shapeTo: "cookie9"
        morph: root.playing ? 1 : 0
        color: root.color
        Behavior on morph { SpringAnimation { spring: 3.5; damping: 0.28; epsilon: 0.005 } }
        Behavior on color { ColorAnimation { duration: 500 } }
        scale: mouse.pressed ? 0.88 : mouse.containsMouse ? 1.05 : 1
        Behavior on scale { SpringAnimation { spring: 6; damping: 0.28; epsilon: 0.002 } }
        RotationAnimation on rotation { from: 0; to: 360; duration: 16000; loops: Animation.Infinite; running: root.playing && Style.motion }
    }
    Icon {
        anchors.centerIn: parent
        name: root.playing ? "pause" : "play_arrow"
        fill: true
        size: root.size * 0.5
        color: root.iconColor
        scale: mouse.pressed ? 0.9 : 1
        Behavior on scale { SpringAnimation { spring: 6; damping: 0.3; epsilon: 0.002 } }
    }
    MouseArea { id: mouse; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: root.clicked() }
}
