// Plain Material tooltip, shown under its button after a short wait.
import QtQuick
import "."

Item {
    id: root
    property string text
    property bool shown: false
    property bool above: false
    anchors.fill: parent
    z: 1000
    Rectangle {
        id: tipBox
        visible: opacity > 0
        opacity: 0
        x: (root.width - width) / 2
        y: root.above ? -height - 6 : root.height + 6
        width: tipText.implicitWidth + 16
        height: 24
        radius: 4
        color: Style.c.inverseSurface
        MText { id: tipText; anchors.centerIn: parent; text: root.text; role: "bodySmall"; color: Style.c.inverseOnSurface }
        states: State { when: root.shown; PropertyChanges { target: tipBox; opacity: 1 } }
        transitions: [
            Transition { to: "*"; SequentialAnimation { PauseAnimation { duration: root.shown ? 550 : 0 } NumberAnimation { property: "opacity"; duration: 120 } } }
        ]
    }
}
