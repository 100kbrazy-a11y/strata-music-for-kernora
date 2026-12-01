// Falling leaves in autumn and snow in winter, drifting behind everything (Settings › Look › Seasonal effects).
import QtQuick
import Strata.Core
import "../components"

Item {
    id: root
    readonly property string mode: {
        if (Prefs.leaves === "off" || !Style.motion) return ""
        if (Prefs.leaves === "leaves" || Prefs.leaves === "snow") return Prefs.leaves
        var m = new Date().getMonth()
        return m === 9 || m === 10 ? "leaves" : (m === 11 || m <= 1) ? "snow" : ""
    }
    property bool running: visible && Qt.application.state === Qt.ApplicationActive
    visible: mode !== ""
    clip: true
    Repeater {
        model: root.mode === "" ? 0 : (root.mode === "snow" ? 40 : 18)
        delegate: MaterialShape {
            id: p
            readonly property real r1: Math.random()
            readonly property real r2: Math.random()
            readonly property bool leaf: root.mode === "leaves"
            width: leaf ? 14 + r1 * 16 : 4 + r1 * 6
            height: leaf ? width * 0.8 : width
            shape: leaf ? (r2 > 0.5 ? "clover4" : "flower") : "circle"
            color: leaf ? ["#c8602a", "#e0a030", "#a83a24", "#8a5a2b", "#d9822b"][index % 5] : "#ffffff"
            opacity: leaf ? 0.75 : 0.35 + r2 * 0.45
            x: r2 * root.width
            y: -40
            NumberAnimation on y {
                running: root.running
                from: -40 - p.r1 * root.height
                to: root.height + 40
                duration: (p.leaf ? 9000 : 11000) + p.r1 * 9000
                loops: Animation.Infinite
            }
            SequentialAnimation on x {
                running: root.running
                loops: Animation.Infinite
                NumberAnimation { to: p.r2 * root.width + 40; duration: 2600 + p.r1 * 1800; easing.type: Easing.InOutSine }
                NumberAnimation { to: p.r2 * root.width - 40; duration: 2600 + p.r1 * 1800; easing.type: Easing.InOutSine }
            }
            RotationAnimation on rotation { running: root.running && p.leaf; from: 0; to: p.r1 > 0.5 ? 360 : -360; duration: 5000 + p.r2 * 5000; loops: Animation.Infinite }
        }
    }
}
