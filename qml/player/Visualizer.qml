// Bars (or a mirror, dots or a wave) that move with the music, drawn from the engine's spectrum.
import QtQuick
import Strata.Core
import "../components"

Canvas {
    id: root
    property var cs: Theme.cover
    property var bands: Player.spectrum
    renderStrategy: Canvas.Cooperative
    onBandsChanged: requestPaint()
    onPaint: {
        var ctx = getContext("2d")
        ctx.reset()
        var b = bands || []
        var n = b.length
        if (n === 0) return
        var gap = Math.max(2, width / n * 0.28)
        var bw = (width - gap * (n - 1)) / n
        var style = Prefs.vizStyle, color = Prefs.vizColor, str = Prefs.vizStrength
        for (var i = 0; i < n; ++i) {
            var v = Math.min(1, b[i] * str)
            var h = Math.max(bw, v * height)
            if (color === "rainbow") ctx.fillStyle = Qt.hsla(i / n * 0.85, 0.75, 0.7, 0.9)
            else if (color === "white") ctx.fillStyle = Qt.rgba(1, 1, 1, 0.55 + v * 0.4)
            else ctx.fillStyle = Qt.rgba(cs.primary.r, cs.primary.g, cs.primary.b, 0.45 + v * 0.5)
            var x = i * (bw + gap)
            var r = Prefs.vizRounded ? Math.min(bw / 2, 8) : 1
            if (style === "dots") {
                var dots = Math.max(1, Math.round(v * height / (bw + gap)))
                for (var d = 0; d < dots; ++d) { ctx.beginPath(); ctx.ellipse(x, height - (d + 1) * (bw + gap), bw, bw); ctx.fill() }
            } else if (style === "mirror") {
                ctx.beginPath(); ctx.roundedRect(x, (height - h) / 2, bw, h, r, r); ctx.fill()
            } else if (style === "wave") {
                if (i === 0) { ctx.beginPath(); ctx.moveTo(0, height) }
                ctx.lineTo(x + bw / 2, height - h)
                if (i === n - 1) { ctx.lineTo(width, height); ctx.closePath(); ctx.fill() }
            } else {
                ctx.beginPath(); ctx.roundedRect(x, height - h, bw, h + r, r, r); ctx.fill()
            }
        }
    }
}
