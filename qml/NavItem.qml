// One row of the sidebar. The active one has a pill (the M3 active indicator) that grows in with a spring.
import QtQuick
import Strata.Core
import "components"

Item {
    id: root
    property string icon
    property string text
    property string cover: ""
    property bool active: false
    property bool rail: false
    property bool small: false
    property int badge: 0
    signal clicked()
    height: rail ? 64 : small ? 44 : 52

    Rectangle {
        id: pill
        anchors.verticalCenter: parent.verticalCenter
        x: root.rail ? (parent.width - width) / 2 : 0
        height: root.rail ? 36 : parent.height
        width: root.active ? (root.rail ? 64 : parent.width) : (root.rail ? 36 : parent.width * 0.6)
        anchors.verticalCenterOffset: root.rail ? -10 : 0
        radius: height / 2
        color: Style.c.secondaryContainer
        opacity: root.active ? 1 : 0
        Behavior on width { enabled: Style.motion; SpringAnimation { spring: Style.springSpatial.s; damping: Style.springSpatial.d; epsilon: 0.5 } }
        Behavior on opacity { NumberAnimation { duration: Style.fast; easing.type: Easing.BezierSpline; easing.bezierCurve: Style.easeOut } }
    }
    Rectangle {
        anchors.fill: pill
        radius: pill.radius
        color: Style.c.onSurface
        opacity: mouse.pressed ? 0.12 : mouse.containsMouse ? 0.08 : 0
        visible: !root.active || root.rail
        width: root.rail ? 64 : parent.width
    }
    Row {
        visible: !root.rail
        x: 16
        anchors.verticalCenter: parent.verticalCenter
        spacing: 14
        Item {
            width: root.small ? 28 : 24; height: width
            anchors.verticalCenter: parent.verticalCenter
            Cover { anchors.fill: parent; visible: root.cover !== ""; source: root.cover; radius: 8 }
            Icon { visible: root.cover === ""; anchors.centerIn: parent; name: root.icon; fill: root.active; size: root.small ? 20 : 24; color: root.active ? Style.c.onSecondaryContainer : Style.c.onSurfaceVariant }
        }
        MText {
            text: root.text
            role: root.small ? "labelLarge" : "titleSmall"
            font.weight: root.active ? Font.DemiBold : Font.Medium
            color: root.active ? Style.c.onSecondaryContainer : Style.c.onSurfaceVariant
            width: root.width - 120
            anchors.verticalCenter: parent.verticalCenter
        }
    }
    Rectangle {
        visible: root.badge > 0
        anchors.right: parent.right; anchors.rightMargin: root.rail ? 14 : 16
        anchors.verticalCenter: parent.verticalCenter; anchors.verticalCenterOffset: root.rail ? -20 : 0
        height: 18; width: Math.max(18, bt.implicitWidth + 10); radius: 9
        color: Style.c.error
        MText { id: bt; anchors.centerIn: parent; text: root.badge; role: "labelSmall"; color: Style.c.onError }
    }
    Column {
        visible: root.rail
        anchors.centerIn: parent
        spacing: 4
        Icon { anchors.horizontalCenter: parent.horizontalCenter; name: root.icon; fill: root.active; size: 24; color: root.active ? Style.c.onSecondaryContainer : Style.c.onSurfaceVariant }
        MText { anchors.horizontalCenter: parent.horizontalCenter; text: root.text.split(" ")[0]; role: "labelMedium"; color: root.active ? Style.c.onSurface : Style.c.onSurfaceVariant; width: Math.min(implicitWidth, 80) }
    }
    MouseArea { id: mouse; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: root.clicked() }
}
