// Short messages at the bottom ("Added to queue"), with an optional action.
import QtQuick
import "."

Item {
    id: root
    property string text: ""
    property string actionText: ""
    property var action: null
    width: Math.min(560, box.implicitWidth)
    height: 48
    opacity: 0
    visible: opacity > 0
    function show(t, aText, aFn) {
        text = t; actionText = aText || ""; action = aFn || null
        timer.restart()
        opacity = 1
    }
    Behavior on opacity { NumberAnimation { duration: Style.fast; easing.type: Easing.BezierSpline; easing.bezierCurve: Style.easeOut } }
    transform: Translate { y: root.opacity < 1 ? (1 - root.opacity) * 20 : 0 }
    Timer { id: timer; interval: 3800; onTriggered: root.opacity = 0 }
    Rectangle {
        id: box
        anchors.fill: parent
        implicitWidth: msg.implicitWidth + 32 + (act.visible ? act.width + 16 : 0)
        radius: 8
        color: Style.c.inverseSurface
        MText { id: msg; anchors.verticalCenter: parent.verticalCenter; x: 16; width: parent.width - 32 - (act.visible ? act.width + 8 : 0); text: root.text; role: "bodyMedium"; color: Style.c.inverseOnSurface }
        MButton { id: act; visible: root.actionText !== ""; kind: "text"; text: root.actionText; accent: Style.c.inversePrimary; anchors.right: parent.right; anchors.rightMargin: 4; anchors.verticalCenter: parent.verticalCenter; onClicked: { root.opacity = 0; if (root.action) root.action() } }
    }
}
