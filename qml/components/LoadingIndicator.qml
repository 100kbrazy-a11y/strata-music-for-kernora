// Material 3 Expressive loading indicator: a shape that keeps turning and morphing into the next one.
import QtQuick
import Strata.Core
import "."

Item {
    id: root
    property real size: 48
    property color color: Style.c.primary
    property bool contained: false
    property bool running: visible
    implicitWidth: size
    implicitHeight: size
    readonly property var seq: ["softBurst", "cookie9", "pentagon", "pixelCircle", "sunny", "clover4", "cookie4", "puffy"]
    property int step: 0
    Rectangle { anchors.fill: parent; radius: width / 2; color: Style.c.primaryContainer; visible: root.contained }
    MaterialShape {
        id: s
        anchors.centerIn: parent
        width: root.size * (root.contained ? 0.6 : 0.82)
        height: width
        color: root.contained ? Style.c.onPrimaryContainer : root.color
        shape: root.seq[root.step % root.seq.length]
        shapeTo: root.seq[(root.step + 1) % root.seq.length]
        morph: 0
        RotationAnimation on rotation { paused: running && !Frames.drawing; from: 0; to: 360; duration: 4200; loops: Animation.Infinite; running: root.running }
        SequentialAnimation on morph {
            running: root.running
            loops: Animation.Infinite
            NumberAnimation { from: 0; to: 1; duration: 650; easing.type: Easing.InOutCubic }
            ScriptAction { script: { root.step = (root.step + 1) % root.seq.length; s.morph = 0 } }
            PauseAnimation { duration: 120 }
        }
    }
}
