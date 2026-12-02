// Material 3 Expressive wavy progress: the played part waves gently while music plays and flattens when it stops.
// Drag or click anywhere to seek.
import QtQuick
import "."

Item {
    id: root
    property real value: 0         // seconds
    property real duration: 1
    property bool playing: false
    property bool wavy: true
    property color activeColor: Style.c.primary
    property color trackColor: Style.alpha(Style.c.onSurface, 0.18)
    property real thickness: 6
    property real amplitude: playing && wavy && Style.motion ? 4 : 0
    property real phase: 0
    readonly property bool dragging: mouse.pressed
    property real dragValue: 0
    readonly property real shown: mouse.pressed ? dragValue : value
    readonly property real frac: duration > 0 ? Math.max(0, Math.min(1, shown / duration)) : 0
    signal seek(real seconds)

    implicitHeight: 32
    Behavior on amplitude { NumberAnimation { duration: 450; easing.type: Easing.BezierSpline; easing.bezierCurve: Style.easeOut } }

    NumberAnimation on phase { from: 0; to: Math.PI * 2; duration: 1400; loops: Animation.Infinite; running: root.amplitude > 0.05 && root.visible }

    Canvas {
        id: canvas
        anchors.fill: parent
        renderStrategy: Canvas.Cooperative
        property real a: root.amplitude
        property real p: root.phase
        property real f: root.frac
        property color ac: root.activeColor
        property color tc: root.trackColor
        onAChanged: requestPaint()
        onPChanged: requestPaint()
        onFChanged: requestPaint()
        onAcChanged: requestPaint()
        onTcChanged: requestPaint()
        onWidthChanged: requestPaint()
        onPaint: {
            var ctx = getContext("2d")
            ctx.reset()
            var w = width, cy = height / 2, t = root.thickness
            var gap = 8
            var hx = Math.max(t / 2, Math.min(w - t / 2, f * w))
            ctx.lineCap = "round"
            ctx.lineWidth = t
            // played: a sine wave
            if (hx - gap > t / 2) {
                ctx.strokeStyle = ac
                ctx.beginPath()
                var wl = 40
                for (var x = t / 2; x <= hx - gap; x += 2) {
                    var y = cy + Math.sin(x / wl * Math.PI * 2 - p) * a
                    if (x === t / 2) ctx.moveTo(x, y); else ctx.lineTo(x, y)
                }
                ctx.stroke()
            }
            // still to come: flat
            if (hx + gap < w - t / 2) {
                ctx.strokeStyle = tc
                ctx.beginPath()
                ctx.moveTo(hx + gap, cy)
                ctx.lineTo(w - t / 2, cy)
                ctx.stroke()
            }
            // the handle: a tall rounded bar
            ctx.fillStyle = ac
            var hh = mouse.pressed ? 26 : 20, hw = 4
            ctx.beginPath()
            ctx.roundedRect(hx - hw / 2, cy - hh / 2, hw, hh, 2, 2)
            ctx.fill()
        }
    }
    MouseArea {
        id: mouse
        anchors.fill: parent
        anchors.topMargin: -8
        anchors.bottomMargin: -8
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        preventStealing: true
        function at(x) { return Math.max(0, Math.min(1, x / root.width)) * root.duration }
        onPressed: (m) => { root.dragValue = at(m.x); canvas.requestPaint() }
        onPositionChanged: (m) => { if (pressed) { root.dragValue = at(m.x); canvas.requestPaint() } }
        onReleased: root.seek(root.dragValue)
    }
}
