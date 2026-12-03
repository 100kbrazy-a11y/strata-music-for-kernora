// Seasonal things drifting down behind the player (Settings › Look › Seasonal effects).
//  Autumn: five kinds of leaf, yellow when autumn starts, orange in the middle and brown near its end.
//  Winter: soft snow, six-armed snowflakes and star crystals.
//  Spring: flowers, cherry petals, and pink and blue leaves.
//  Summer: beach umbrellas, suns, beach balls, sunglasses, palm fronds, starfish and ice creams.
// Everything moves on the Frames clock, so it keeps going in the overview and Alt+Tab, and stands still (instead of
// starting over) while the window isn't being drawn. Each piece is painted once; after that only its place changes.
import QtQuick
import Strata.Core
import "../components"

Item {
    id: root
    clip: true

    // ---- which season, and how far into it (0 = first day, 1 = last day)
    function byDate() {
        var d = new Date(), m = d.getMonth()
        var s = (m >= 8 && m <= 10) ? 0 : (m === 11 || m <= 1) ? 1 : (m >= 2 && m <= 4) ? 2 : 3
        var start = [8, 11, 2, 5][s]
        var dim = new Date(d.getFullYear(), m + 1, 0).getDate()
        return [s, Math.min(1, (((m - start + 12) % 12) + (d.getDate() - 1) / dim) / 3)]
    }
    property int day: new Date().getDate()       // re-checked every hour, so a season changes over by itself
    Timer { interval: 3600000; repeat: true; running: true; onTriggered: root.day = new Date().getDate() }
    readonly property var pick: {
        root.day
        var v = Prefs.leaves
        if (v === "off" || !Style.motion) return [-1, 0]
        var bd = byDate()
        var want = { "leaves": 0, "autumn": 0, "snow": 1, "winter": 1, "spring": 2, "summer": 3 }[v]
        if (want === undefined) return bd                          // automatic
        return [want, want === bd[0] ? bd[1] : 0.5]
    }
    readonly property int season: pick[0]
    readonly property real progress: pick[1]
    visible: season >= 0

    // ---- the clock
    readonly property real t: Frames.t
    property FrameUser _frames: FrameUser { active: root.visible && root.width > 0 }

    // ---- colours
    function mix(a, b, f) { a = Qt.color(a); b = Qt.color(b); return Qt.rgba(a.r + (b.r - a.r) * f, a.g + (b.g - a.g) * f, a.b + (b.b - a.b) * f, 1) }
    readonly property var yel: ["#f7d774", "#f2c14e", "#e9c46a", "#ffd54f", "#e9a820"]
    readonly property var ora: ["#e8772e", "#d9822b", "#c8602a", "#d64933", "#ef8a17"]
    readonly property var brn: ["#8d5524", "#6f4e37", "#a0522d", "#7b4a2a", "#5d4037"]
    function autumn(i, q) { var j = i % 5; return q < 0.5 ? mix(yel[j], ora[j], q / 0.5) : mix(ora[j], brn[j], (q - 0.5) / 0.5) }

    // a repeatable random number per piece
    function rnd(i, k) { var x = Math.sin((i + 1) * 12.9898 + k * 78.233 + root.season * 5.1) * 43758.5453; return x - Math.floor(x) }
    function f(i, k, a, b) { return a + rnd(i, k) * (b - a) }
    function any(i, k, list) { return list[Math.floor(rnd(i, k) * list.length) % list.length] }

    readonly property var pieces: {
        var out = [], s = season, p = progress, i, k
        if (s < 0) return out
        var pinks = ["#f48fb1", "#f8bbd0", "#ec407a", "#ffc1e3"], blues = ["#81d4fa", "#4fc3f7", "#90caf9", "#64b5f6"]
        var snow = ["#ffffff", "#eaf4ff", "#ddeeff", "#f3f8ff"]
        var n = [26, 46, 28, 20][s]
        for (i = 0; i < n; i++) {
            var o = { x: rnd(i, 1), y0: f(i, 2, 0, 1.25), sway: f(i, 4, 0.02, 0.06), freq: f(i, 5, 0.5, 1.3), phase: f(i, 6, 0, 6.28),
                      spin: (rnd(i, 7) > 0.5 ? 1 : -1) * f(i, 8, 0.25, 0.8), flipF: f(i, 9, 0.8, 2.2) }
            if (s === 0) {
                o.k = ["leaf", "maple", "oak", "birch", "willow"][i % 5]
                o.a = autumn(i, Math.max(0, Math.min(1, p + (rnd(i, 10) - 0.5) * 0.5)))
                o.b = mix(o.a, "#000000", 0.42); o.c = o.a
                o.fall = f(i, 3, 0.045, 0.1); o.size = f(i, 11, 12, 26) * (o.k === "maple" ? 1.15 : 1); o.alpha = f(i, 12, 0.5, 0.8)
                o.turn = 0.72; o.tilt = 50
            } else if (s === 1) {
                var m = i % 4
                o.k = m < 2 ? "dot" : m === 2 ? "flake" : (rnd(i, 13) > 0.5 ? "crystal" : "flake")
                var dot = o.k === "dot"
                o.a = any(i, 14, snow); o.b = "#b3d7ff"; o.c = o.a
                o.fall = dot ? f(i, 3, 0.05, 0.11) : f(i, 3, 0.035, 0.075); o.size = dot ? f(i, 11, 2, 5) : f(i, 11, 8, 18)
                o.alpha = dot ? f(i, 12, 0.45, 0.85) : f(i, 12, 0.5, 0.85); o.turn = dot ? 0 : 0.3; o.tilt = 20; o.spin *= 0.4
            } else if (s === 2) {
                o.k = ["flower", "flower", "petal", "leaf", "birch"][i % 5]
                if (o.k === "flower") { o.a = any(i, 14, [any(i, 15, pinks), any(i, 16, blues), "#ffffff", "#ce93d8"]); o.b = "#ffd54f"; o.c = "#ffa000" }
                else if (o.k === "petal") { o.a = any(i, 14, pinks); o.b = mix(o.a, "#ffffff", 0.4); o.c = o.a }
                else { o.a = any(i, 14, i % 2 === 0 ? pinks : blues); o.b = mix(o.a, "#000000", 0.3); o.c = o.a }
                o.fall = f(i, 3, 0.04, 0.09); o.size = o.k === "petal" ? f(i, 11, 8, 13) : f(i, 11, 12, 22); o.alpha = f(i, 12, 0.55, 0.85)
                o.turn = o.k === "flower" ? 0.35 : 0.65; o.tilt = 45
            } else {
                o.k = ["umbrella", "sun", "ball", "shades", "palm", "star", "ice", "umbrella", "palm"][i % 9]
                var cs = {
                    umbrella: any(i, 14, [["#e53935", "#ffffff"], ["#1e88e5", "#fff59d"], ["#43a047", "#ffffff"], ["#ff7043", "#ffee58"]]),
                    sun: ["#ffd54f", "#ffa000"], ball: ["#e53935", "#1e88e5", "#fdd835"], shades: ["#212121", any(i, 15, ["#e91e63", "#00acc1", "#ffb300"]), "#424242"],
                    palm: ["#43a047", "#2e7d32"], star: [any(i, 15, ["#ff8a65", "#ffb74d", "#f06292"]), "#bf360c"],
                    ice: [any(i, 15, ["#f48fb1", "#fff59d", "#a5d6a7", "#81d4fa"]), "#d7a86e", "#b07a3e"]
                }[o.k]
                o.a = cs[0]; o.b = cs[1]; o.c = cs[2] || (o.k === "umbrella" ? "#8d6e63" : cs[1])
                o.fall = f(i, 3, 0.035, 0.07); o.size = f(i, 11, 17, 28); o.alpha = f(i, 12, 0.6, 0.88)
                o.turn = o.k === "palm" ? 0.5 : 0.12; o.tilt = o.k === "umbrella" ? 28 : 35; o.spin *= 0.3
            }
            out.push(o)
        }
        return out
    }

    // ---- drawing one piece about (0,0), roughly one unit from the centre to the edge
    function line(c, x1, y1, x2, y2, w) { c.lineWidth = w; c.lineCap = "round"; c.beginPath(); c.moveTo(x1, y1); c.lineTo(x2, y2); c.stroke() }
    function circle(c, x, y, r) { c.beginPath(); c.arc(x, y, r, 0, Math.PI * 2); c.fill() }
    function oval(c, x, y, w, h) { c.beginPath(); c.ellipse(x, y, w, h); c.fill() }
    function mirrored(c, pts) {
        c.beginPath(); c.moveTo(pts[0][0], pts[0][1])
        for (var i = 1; i < pts.length; i++) c.lineTo(pts[i][0], pts[i][1])
        for (i = pts.length - 2; i >= 0; i--) c.lineTo(-pts[i][0], pts[i][1])
        c.closePath(); c.fill()
    }
    function draw(c, o) {
        var i
        c.fillStyle = o.a; c.strokeStyle = o.b
        switch (o.k) {
        case "leaf": case "willow": case "birch":
            c.beginPath()
            if (o.k === "willow") { c.moveTo(0, -1.15); c.bezierCurveTo(0.42, -0.5, 0.38, 0.6, 0, 1); c.bezierCurveTo(-0.38, 0.6, -0.42, -0.5, 0, -1.15) }
            else if (o.k === "birch") { c.moveTo(0, -0.95); c.bezierCurveTo(1.05, -0.85, 0.95, 0.55, 0, 0.8); c.bezierCurveTo(-0.95, 0.55, -1.05, -0.85, 0, -0.95) }
            else { c.moveTo(0, -1); c.bezierCurveTo(0.95, -0.55, 0.85, 0.55, 0, 1); c.bezierCurveTo(-0.85, 0.55, -0.95, -0.55, 0, -1) }
            c.closePath(); c.fill()
            line(c, 0, -0.82, 0, 1.3, 0.07)
            break
        case "maple":
            mirrored(c, [[0, -1], [0.14, -0.62], [0.4, -0.78], [0.33, -0.42], [0.82, -0.52], [0.66, -0.24], [0.95, -0.08], [0.5, 0.1], [0.56, 0.38], [0.14, 0.3], [0.06, 0.52], [0, 0.48]])
            var ends = [[0, -0.8], [0.65, -0.38], [-0.65, -0.38], [0.42, 0.2], [-0.42, 0.2]]
            for (i = 0; i < ends.length; i++) line(c, 0, 0.42, ends[i][0], ends[i][1], 0.06)
            line(c, 0, 0.42, 0.03, 1.05, 0.08)
            break
        case "oak":
            var notch = [[0.2, -0.6], [0.26, -0.2], [0.26, 0.2], [0.18, 0.55], [0.05, 0.82]]
            var lobe = [[0.62, -0.92], [0.82, -0.45], [0.86, 0], [0.72, 0.4], [0.42, 0.76]]
            c.beginPath(); c.moveTo(0, -1)
            for (i = 0; i < 5; i++) c.quadraticCurveTo(lobe[i][0], lobe[i][1], notch[i][0], notch[i][1])
            c.lineTo(-notch[4][0], notch[4][1])
            for (i = 4; i >= 0; i--) c.quadraticCurveTo(-lobe[i][0], lobe[i][1], i === 0 ? 0 : -notch[i - 1][0], i === 0 ? -1 : notch[i - 1][1])
            c.closePath(); c.fill()
            line(c, 0, -0.85, 0, 1.15, 0.07)
            break
        case "dot":
            c.globalAlpha = 0.25; circle(c, 0, 0, 1.6); c.globalAlpha = 1; circle(c, 0, 0, 1)
            break
        case "flake": case "crystal":
            c.strokeStyle = o.a
            if (o.k === "crystal") {
                c.globalAlpha = 0.55; c.beginPath()
                for (i = 0; i < 6; i++) { var an = i * Math.PI / 3; if (i === 0) c.moveTo(Math.cos(an) * 0.42, Math.sin(an) * 0.42); else c.lineTo(Math.cos(an) * 0.42, Math.sin(an) * 0.42) }
                c.closePath(); c.fill(); c.globalAlpha = 1
            }
            for (i = 0; i < 6; i++) {
                c.save(); c.rotate(i * Math.PI / 3)
                line(c, 0, 0, 0, -1, 0.11)
                if (o.k === "flake") {
                    line(c, 0, -0.45, 0.26, -0.68, 0.09); line(c, 0, -0.45, -0.26, -0.68, 0.09)
                    line(c, 0, -0.72, 0.16, -0.88, 0.08); line(c, 0, -0.72, -0.16, -0.88, 0.08)
                } else circle(c, 0, -1, 0.13)
                c.restore()
            }
            break
        case "flower":
            for (i = 0; i < 5; i++) { c.save(); c.rotate(i * Math.PI * 2 / 5); oval(c, -0.3, -1, 0.6, 0.82); c.restore() }
            c.fillStyle = o.b; circle(c, 0, 0, 0.3)
            c.strokeStyle = o.c; c.lineWidth = 0.06; c.beginPath(); c.arc(0, 0, 0.3, 0, Math.PI * 2); c.stroke()
            break
        case "petal":
            c.beginPath(); c.moveTo(0, 1); c.bezierCurveTo(0.85, 0.4, 0.65, -0.9, 0.14, -0.88); c.lineTo(0, -0.62); c.lineTo(-0.14, -0.88)
            c.bezierCurveTo(-0.65, -0.9, -0.85, 0.4, 0, 1); c.closePath(); c.fill()
            break
        case "umbrella":
            c.strokeStyle = o.c; line(c, 0, -0.55, 0, 0.8, 0.08)
            c.beginPath(); c.arc(0.13, 0.8, 0.13, Math.PI, 0, true); c.stroke()
            c.save()
            c.beginPath(); c.moveTo(-1, 0); c.bezierCurveTo(-1, -0.95, 1, -0.95, 1, 0)
            for (i = 0; i < 4; i++) { var x0 = 1 - i * 0.5; c.quadraticCurveTo(x0 - 0.25, -0.2, x0 - 0.5, 0) }
            c.closePath(); c.fill(); c.clip()
            c.fillStyle = o.b
            for (i = 0; i < 3; i++) c.fillRect(-0.7 + i * 0.6, -1, 0.3, 1.1)
            c.restore()
            c.fillStyle = o.c; circle(c, 0, -0.72, 0.07)
            break
        case "sun":
            for (i = 0; i < 8; i++) { c.save(); c.rotate(i * Math.PI / 4); line(c, 0, -0.66, 0, -1, 0.14); c.restore() }
            circle(c, 0, 0, 0.52)
            break
        case "ball":
            var cols = [o.a, "#ffffff", o.b, "#ffffff", o.c, "#ffffff"]
            for (i = 0; i < 6; i++) { c.fillStyle = cols[i]; c.beginPath(); c.moveTo(0, 0); c.arc(0, 0, 1, i * Math.PI / 3, (i + 1) * Math.PI / 3); c.closePath(); c.fill() }
            c.fillStyle = "#ffffff"; circle(c, 0, 0, 0.2)
            c.strokeStyle = "#33000000"; c.lineWidth = 0.06; c.beginPath(); c.arc(0, 0, 1, 0, Math.PI * 2); c.stroke()
            break
        case "shades":
            oval(c, -1, -0.3, 0.85, 0.62); oval(c, 0.15, -0.3, 0.85, 0.62)
            c.fillStyle = o.b; c.globalAlpha = 0.7; oval(c, -0.85, -0.22, 0.32, 0.16); oval(c, 0.3, -0.22, 0.32, 0.16); c.globalAlpha = 1
            c.strokeStyle = o.c
            line(c, -0.15, -0.18, 0.15, -0.18, 0.08); line(c, -1, -0.2, -1.15, -0.35, 0.07); line(c, 1, -0.2, 1.15, -0.35, 0.07)
            break
        case "palm":
            line(c, 0, -1, 0, 1.05, 0.08)
            c.strokeStyle = o.a
            for (i = 0; i < 7; i++) {
                var y = -0.85 + i * 0.27, len = 0.75 - Math.abs(i - 2.5) * 0.1
                line(c, 0, y, len, y + 0.32, 0.17); line(c, 0, y, -len, y + 0.32, 0.17)
            }
            break
        case "star":
            c.beginPath()
            for (i = 0; i < 10; i++) { var a2 = -Math.PI / 2 + i * Math.PI / 5, rr = i % 2 === 0 ? 1 : 0.45; if (i === 0) c.moveTo(Math.cos(a2) * rr, Math.sin(a2) * rr); else c.lineTo(Math.cos(a2) * rr, Math.sin(a2) * rr) }
            c.closePath(); c.fill()
            c.globalAlpha = 0.6; c.lineWidth = 0.08; c.lineJoin = "round"; c.stroke(); c.globalAlpha = 1
            break
        case "ice":
            c.fillStyle = o.b; c.beginPath(); c.moveTo(-0.42, -0.05); c.lineTo(0.42, -0.05); c.lineTo(0, 1); c.closePath(); c.fill()
            c.strokeStyle = o.c; line(c, -0.25, 0.2, 0.18, 0.55, 0.05); line(c, 0.25, 0.2, -0.18, 0.55, 0.05)
            c.fillStyle = o.a; circle(c, 0, -0.38, 0.46)
            c.fillStyle = "#e53935"; circle(c, 0.05, -0.86, 0.1)
            break
        }
    }

    Repeater {
        model: root.visible ? root.pieces : []
        delegate: Item {
            id: pc
            required property var modelData
            readonly property var o: modelData
            readonly property real box: o.size * 2.6
            width: box; height: box
            opacity: o.alpha
            // where it is now, worked out from the clock alone
            readonly property real q: ((root.t * o.fall + o.y0) % 1.25 + 1.25) % 1.25
            x: o.x * root.width + Math.sin(root.t * o.freq + o.phase) * o.sway * root.width + q * 0.06 * root.width - box / 2
            y: (q - 0.12) * root.height - box / 2
            rotation: Math.sin(root.t * o.freq * 0.8 + o.phase) * o.tilt + root.t * o.spin * 18
            transform: Scale { origin.x: pc.box / 2; origin.y: pc.box / 2; xScale: (1 - pc.o.turn) + pc.o.turn * Math.abs(Math.cos(root.t * pc.o.flipF + pc.o.phase)) }
            Canvas {
                // painted once at twice the size, so it stays sharp on high-density screens
                width: pc.box * 2; height: pc.box * 2
                scale: 0.5; transformOrigin: Item.TopLeft
                antialiasing: true
                onPaint: {
                    var c = getContext("2d")
                    c.reset()
                    c.translate(width / 2, height / 2)
                    c.scale(pc.o.size * 2, pc.o.size * 2)
                    root.draw(c, pc.o)
                }
            }
        }
    }
}
