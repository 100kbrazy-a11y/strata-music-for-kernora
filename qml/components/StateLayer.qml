// The hover, press and focus tint every Material control has, plus a ripple from the pointer.
import QtQuick
import "."

Item {
    id: root
    property color color: Style.c.onSurface
    property real radius: 0
    property bool hovered: false
    property bool pressed: false
    property bool enabled: true
    anchors.fill: parent

    Rectangle {
        anchors.fill: parent
        radius: root.radius
        color: root.color
        opacity: !root.enabled ? 0 : root.pressed ? 0.12 : root.hovered ? 0.08 : 0
        Behavior on opacity { NumberAnimation { duration: Style.fast; easing.type: Easing.BezierSpline; easing.bezierCurve: Style.easeOut } }
    }
    function ripple(x, y) {
        if (!Style.motion) return
        rip.x = x; rip.y = y
        ripAnim.restart()
    }
    Item {
        anchors.fill: parent
        clip: true
        Rectangle {
            id: rip
            property real r: 0
            width: r * 2; height: r * 2; radius: r
            transform: Translate { x: -rip.r; y: -rip.r }
            color: root.color
            opacity: 0
        }
    }
    ParallelAnimation {
        id: ripAnim
        NumberAnimation { target: rip; property: "r"; from: 0; to: Math.max(root.width, root.height) * 1.1; duration: 420; easing.type: Easing.BezierSpline; easing.bezierCurve: Style.easeOut }
        SequentialAnimation {
            NumberAnimation { target: rip; property: "opacity"; from: 0.0; to: 0.1; duration: 60 }
            NumberAnimation { target: rip; property: "opacity"; to: 0; duration: 420 }
        }
    }
}
