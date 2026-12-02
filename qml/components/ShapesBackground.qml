// Big soft Material shapes drifting, turning and morphing behind everything (like Kernora's "Shapes" wallpaper).
import QtQuick
import Strata.Core
import "."

Item {
    id: root
    property var palette: [Style.c.primaryContainer, Style.c.tertiaryContainer, Style.c.secondaryContainer, Style.c.primary, Style.c.tertiary]
    property int count: 7
    property real strength: 1.0          // opacity of the shapes
    property real scaleBy: 1.0
    property bool running: Style.motion && visible && Qt.application.state === Qt.ApplicationActive
    property int seed: 1
    clip: true

    function rnd(i, k) { var x = Math.sin((i + 1) * 12.9898 + k * 78.233 + root.seed * 3.7) * 43758.5453; return x - Math.floor(x) }

    Repeater {
        model: root.count
        delegate: MaterialShape {
            id: sh
            readonly property real r1: root.rnd(index, 1)
            readonly property real r2: root.rnd(index, 2)
            readonly property real r3: root.rnd(index, 3)
            readonly property real r4: root.rnd(index, 4)
            readonly property real baseSize: (140 + r1 * 260) * root.scaleBy
            // spread round the edges, a few in the middle
            readonly property real ax: (index % 2 ? 0.75 + r2 * 0.35 : -0.1 + r2 * 0.35) * root.width
            readonly property real ay: (r3 * 1.1 - 0.05) * root.height
            readonly property real driftX: (r4 - 0.5) * 160
            readonly property real driftY: (r1 - 0.5) * 140
            property real t: 0
            width: baseSize
            height: baseSize
            x: ax - width / 2 + driftX * Math.sin(t * Math.PI * 2)
            y: ay - height / 2 + driftY * Math.cos(t * Math.PI * 2)
            color: Style.alpha(root.palette[index % root.palette.length], 1)
            opacity: root.strength * (0.55 + r2 * 0.45)
            shape: Style.playful[(index * 3 + root.seed) % Style.playful.length]
            shapeTo: Style.playful[(index * 3 + 5 + root.seed) % Style.playful.length]
            morph: 0
            rotation: r1 * 360
            Behavior on color { ColorAnimation { duration: Style.ms(900); easing.type: Easing.BezierSpline; easing.bezierCurve: Style.easeInOut } }
            NumberAnimation on t { from: 0; to: 1; duration: 26000 + sh.r3 * 22000; loops: Animation.Infinite; running: root.running }
            RotationAnimation on rotation { from: sh.r1 * 360; to: sh.r1 * 360 + (sh.r4 > 0.5 ? 360 : -360); duration: 60000 + sh.r2 * 50000; loops: Animation.Infinite; running: root.running }
            SequentialAnimation on morph {
                running: root.running
                loops: Animation.Infinite
                PauseAnimation { duration: 6000 + sh.r4 * 9000 }
                NumberAnimation { to: 1; duration: 2200; easing.type: Easing.InOutCubic }
                PauseAnimation { duration: 7000 + sh.r1 * 8000 }
                NumberAnimation { to: 0; duration: 2200; easing.type: Easing.InOutCubic }
            }
        }
    }
}
