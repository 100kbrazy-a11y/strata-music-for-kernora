// Material 3 Expressive connected button group (like a segmented button): the chosen one becomes round and filled,
// its neighbours keep small inner corners.
import QtQuick
import "."

Row {
    id: root
    property var options: []     // [{text, icon, value}]
    property var value
    property real h: 40
    property var cs: Style.c
    signal picked(var value)
    spacing: 2
    Repeater {
        model: root.options
        delegate: Item {
            id: seg
            readonly property bool sel: modelData.value === root.value
            readonly property bool first: index === 0
            readonly property bool last: index === root.options.length - 1
            height: root.h
            width: Math.max(root.h + 8, inner.implicitWidth + 32)
            // outer ends fully round, inner corners small; the chosen one (and the pressed one) becomes a full pill
            readonly property color fill: sel ? root.cs.secondary : root.cs.secondaryContainer
            property real rl: sel || m.pressed || first ? height / 2 : 8
            property real rr: sel || m.pressed || last ? height / 2 : 8
            Behavior on rl { enabled: Style.motion; SpringAnimation { spring: Style.springFast.s; damping: Style.springFast.d; epsilon: 0.2 } }
            Behavior on rr { enabled: Style.motion; SpringAnimation { spring: Style.springFast.s; damping: Style.springFast.d; epsilon: 0.2 } }
            Item { width: parent.width / 2; height: parent.height; clip: true
                Rectangle { width: seg.width; height: seg.height; radius: seg.rl; color: seg.fill; Behavior on color { ColorAnimation { duration: Style.fast } } } }
            Item { x: parent.width / 2; width: parent.width / 2; height: parent.height; clip: true
                Rectangle { x: -seg.width / 2; width: seg.width; height: seg.height; radius: seg.rr; color: seg.fill; Behavior on color { ColorAnimation { duration: Style.fast } } } }
            StateLayer { radius: Math.min(seg.rl, seg.rr); color: seg.sel ? root.cs.onSecondary : root.cs.onSecondaryContainer; hovered: m.containsMouse; pressed: m.pressed }
            Row {
                id: inner
                anchors.centerIn: parent
                spacing: 6
                Icon { visible: !!modelData.icon; name: modelData.icon || ""; fill: seg.sel; size: 18; color: seg.sel ? root.cs.onSecondary : root.cs.onSecondaryContainer; anchors.verticalCenter: parent.verticalCenter }
                MText { visible: !!modelData.text; text: modelData.text || ""; role: "labelLarge"; color: seg.sel ? root.cs.onSecondary : root.cs.onSecondaryContainer; anchors.verticalCenter: parent.verticalCenter }
            }
            MouseArea { id: m; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: { root.value = modelData.value; root.picked(modelData.value) } }
        }
    }
}
