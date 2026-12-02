// An album (or playlist) tile: the cover as a soft square that blooms into a cookie when you point at it,
// with a play button that pops up.
import QtQuick
import Strata.Core
import "."

Item {
    id: root
    property string title
    property string subtitle
    property string cover
    property string hoverShape: "cookie12"
    property string baseShape: "squircle"
    property bool round: false
    signal clicked()
    signal play()
    signal menu(real x, real y)
    implicitWidth: 180
    implicitHeight: width + 64

    MaterialShape {
        id: art
        width: root.width; height: root.width
        shape: root.round ? "circle" : root.baseShape
        shapeTo: root.hoverShape
        morph: mouse.containsMouse && Style.motion ? 1 : 0
        Behavior on morph { enabled: Style.motion; SpringAnimation { spring: Style.springSlow.s; damping: Style.springSlow.d; epsilon: 0.005 } }
        source: root.cover
        color: Style.c.secondaryContainer
        scale: mouse.pressed ? 0.96 : 1
        Behavior on scale { enabled: Style.motion; SpringAnimation { spring: Style.springFast.s; damping: Style.springFast.d; epsilon: 0.002 } }
        Icon { visible: !art.loaded; anchors.centerIn: parent; name: root.round ? "artist" : "album"; fill: true; size: root.width * 0.34; color: Style.c.onSecondaryContainer }
    }
    Item {
        id: fab
        width: 52; height: 52
        x: root.width - width - 8
        y: root.width - height - 8
        opacity: mouse.containsMouse ? 1 : 0
        scale: mouse.containsMouse ? 1 : 0.5
        Behavior on opacity { NumberAnimation { duration: Style.fast; easing.type: Easing.BezierSpline; easing.bezierCurve: Style.easeOut } }
        Behavior on scale { enabled: Style.motion; SpringAnimation { spring: Style.springFast.s; damping: Style.springFast.d; epsilon: 0.002 } }
        PlayButton { anchors.fill: parent; size: 52; playing: false; onClicked: root.play() }
    }
    Column {
        y: root.width + 10
        width: root.width
        spacing: 2
        MText { width: parent.width; text: root.title; role: "titleSmall"; horizontalAlignment: root.round ? Text.AlignHCenter : Text.AlignLeft }
        MText { width: parent.width; text: root.subtitle; role: "bodySmall"; color: Style.c.onSurfaceVariant; horizontalAlignment: root.round ? Text.AlignHCenter : Text.AlignLeft }
    }
    MouseArea {
        id: mouse
        anchors.fill: parent
        z: -1
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        cursorShape: Qt.PointingHandCursor
        onClicked: (m) => { if (m.button === Qt.RightButton) { var p = mapToItem(null, m.x, m.y); root.menu(p.x, p.y) } else root.clicked() }
    }
}
