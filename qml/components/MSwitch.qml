// Material 3 switch: the handle grows when on (with a check) and when pressed.
import QtQuick
import "."

Item {
    id: root
    property bool checked: false
    property bool enabled: true
    signal toggled(bool on)
    implicitWidth: 52
    implicitHeight: 32
    Rectangle {
        anchors.fill: parent
        radius: height / 2
        color: root.checked ? Style.c.primary : Style.c.surfaceContainerHighest
        border.width: root.checked ? 0 : 2
        border.color: Style.c.outline
        opacity: root.enabled ? 1 : 0.38
        Behavior on color { ColorAnimation { duration: Style.fast } }
        Rectangle {
            id: knob
            property real d: mouse.pressed ? 28 : root.checked ? 24 : 16
            width: d; height: d; radius: d / 2
            anchors.verticalCenter: parent.verticalCenter
            x: root.checked ? parent.width - 4 - d : (mouse.pressed ? 2 : 8)
            color: root.checked ? Style.c.onPrimary : Style.c.outline
            Behavior on x { enabled: Style.motion; SpringAnimation { spring: Style.springFast.s; damping: Style.springFast.d; epsilon: 0.2 } }
            Behavior on d { enabled: Style.motion; SpringAnimation { spring: Style.springFast.s; damping: Style.springFast.d; epsilon: 0.2 } }
            Behavior on color { ColorAnimation { duration: Style.fast } }
            Icon {
                anchors.centerIn: parent
                name: "check"; size: 16
                color: Style.c.onPrimaryContainer
                opacity: root.checked ? 1 : 0
                Behavior on opacity { NumberAnimation { duration: Style.fast; easing.type: Easing.BezierSpline; easing.bezierCurve: Style.easeOut } }
            }
            Rectangle {
                anchors.centerIn: parent
                width: 40; height: 40; radius: 20
                color: root.checked ? Style.c.primary : Style.c.onSurface
                opacity: mouse.pressed ? 0.12 : mouse.containsMouse ? 0.08 : 0
                z: -1
            }
        }
    }
    MouseArea {
        id: mouse
        anchors.fill: parent
        anchors.margins: -4
        hoverEnabled: true
        enabled: root.enabled
        cursorShape: Qt.PointingHandCursor
        onClicked: { root.checked = !root.checked; root.toggled(root.checked) }
    }
}
