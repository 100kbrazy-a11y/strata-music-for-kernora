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
    // runs on the Frames clock: keeps moving in the overview and Alt+Tab, and holds still (never restarts) while unseen
    property bool running: Style.motion && visible
    readonly property real now: running ? Frames.t : frozen
    property real frozen: 0
    onRunningChanged: if (!running) frozen = Frames.t
    property FrameUser _frames: FrameUser { active: root.running }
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
            readonly property real dur: 26 + r3 * 22
            readonly property real t: (root.now / dur + r4) % 1
            width: baseSize
            height: baseSize
            x: ax - width / 2 + driftX * Math.sin(t * Math.PI * 2)
            y: ay - height / 2 + driftY * Math.cos(t * Math.PI * 2)
            color: Style.alpha(root.palette[index % root.palette.length], 1)
            opacity: root.strength * (0.55 + r2 * 0.45)
            shape: Style.playful[(index * 3 + root.seed) % Style.playful.length]
            shapeTo: Style.playful[(index * 3 + 5 + root.seed) % Style.playful.length]
            // morph: wait, change shape over 2.2 s, wait, change back
            readonly property real holdA: 6 + r4 * 9
            readonly property real holdB: 7 + r1 * 8
            morph: {
                var cyc = holdA + holdB + 4.4, ph = (root.now + r2 * cyc) % cyc
                function ease(x) { return x < 0.5 ? 4 * x * x * x : 1 - Math.pow(-2 * x + 2, 3) / 2 }
                if (ph < holdA) return 0
                if (ph < holdA + 2.2) return ease((ph - holdA) / 2.2)
                if (ph < holdA + 2.2 + holdB) return 1
                return 1 - ease((ph - holdA - 2.2 - holdB) / 2.2)
            }
            rotation: r1 * 360 + (r4 > 0.5 ? 360 : -360) * root.now / (60 + r2 * 50)
            Behavior on color { ColorAnimation { duration: Style.ms(900); easing.type: Easing.BezierSpline; easing.bezierCurve: Style.easeInOut } }
        }
    }
}
