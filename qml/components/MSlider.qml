// Material 3 Expressive slider: a thick rounded track split around a tall, thin handle that narrows while you drag.
import QtQuick
import "."

Item {
    id: root
    property real from: 0
    property real to: 1
    property real value: 0
    property real stepSize: 0
    property bool live: true
    property bool enabled: true
    property real trackHeight: 16
    property color activeColor: Style.c.primary
    property color inactiveColor: Style.c.secondaryContainer
    property string valueText: ""
    readonly property bool dragging: mouse.pressed
    readonly property real visualValue: mouse.pressed ? dragValue : value
    property real dragValue: value
    signal moved(real value)
    signal released(real value)

    implicitHeight: 44
    implicitWidth: 200
    opacity: enabled ? 1 : 0.38

    readonly property real frac: to > from ? Math.max(0, Math.min(1, (visualValue - from) / (to - from))) : 0
    readonly property real handleX: frac * (width - handle.width) + handle.width / 2

    Rectangle {   // active part
        x: 0
        anchors.verticalCenter: parent.verticalCenter
        width: Math.max(0, root.handleX - 6 - handle.width / 2)
        height: root.trackHeight
        radius: Math.min(height / 2, 8)
        color: root.activeColor
        visible: width > 1
    }
    Rectangle {   // the rest
        anchors.verticalCenter: parent.verticalCenter
        x: root.handleX + 6 + handle.width / 2
        width: Math.max(0, root.width - x)
        height: root.trackHeight
        radius: Math.min(height / 2, 8)
        color: root.inactiveColor
        visible: width > 1
        Rectangle { visible: root.trackHeight >= 14; width: 4; height: 4; radius: 2; color: root.activeColor; anchors.right: parent.right; anchors.rightMargin: 6; anchors.verticalCenter: parent.verticalCenter }
    }
    Rectangle {
        id: handle
        width: mouse.pressed ? 2 : 4
        height: root.trackHeight + 28
        radius: 2
        x: root.handleX - width / 2
        anchors.verticalCenter: parent.verticalCenter
        color: root.activeColor
        Behavior on width { NumberAnimation { duration: Style.ms(120); easing.type: Easing.BezierSpline; easing.bezierCurve: Style.easeInOut } }
    }
    Rectangle {   // value label while dragging
        visible: root.valueText !== "" && mouse.pressed
        width: Math.max(48, lbl.implicitWidth + 24)
        height: 44
        radius: 22
        color: Style.c.inverseSurface
        x: root.handleX - width / 2
        y: -height - 4
        MText { id: lbl; anchors.centerIn: parent; text: root.valueText; role: "labelLarge"; color: Style.c.inverseOnSurface }
    }
    MouseArea {
        id: mouse
        anchors.fill: parent
        anchors.topMargin: -6
        anchors.bottomMargin: -6
        enabled: root.enabled
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        preventStealing: true
        function at(x) {
            var f = Math.max(0, Math.min(1, (x - handle.width / 2) / Math.max(1, root.width - handle.width)))
            var v = root.from + f * (root.to - root.from)
            if (root.stepSize > 0) v = Math.round((v - root.from) / root.stepSize) * root.stepSize + root.from
            return Math.max(root.from, Math.min(root.to, v))
        }
        onPressed: (m) => { root.dragValue = at(m.x); if (root.live) { root.value = root.dragValue; root.moved(root.value) } }
        onPositionChanged: (m) => { if (pressed) { root.dragValue = at(m.x); if (root.live) { root.value = root.dragValue; root.moved(root.value) } } }
        onReleased: { root.value = root.dragValue; root.moved(root.value); root.released(root.value) }
        onWheel: (w) => {
            var step = root.stepSize > 0 ? root.stepSize : (root.to - root.from) / 50
            root.value = Math.max(root.from, Math.min(root.to, root.value + (w.angleDelta.y > 0 ? step : -step)))
            root.moved(root.value)
        }
    }
}
