// The design tokens every part of Strata uses: Material 3 Expressive type scale, shapes, motion and colour helpers.
pragma Singleton
import QtQuick
import Strata.Core

QtObject {
    readonly property bool motion: Prefs.motion
    readonly property string font: Theme.fontFamily
    readonly property var c: Theme.c
    readonly property bool compact: Prefs.density === "compact"

    // motion: Material's expressive springs, or nothing at all when Motion is off
    function ms(t) { return motion ? t : 0 }
    readonly property int fast: ms(180)
    readonly property int medium: ms(350)
    readonly property int slow: ms(550)
    readonly property int spatial: ms(500)

    // shapes (corner radius)
    readonly property real xs: 4
    readonly property real sm: 8
    readonly property real md: 12
    readonly property real lg: 16
    readonly property real lgIncreased: 20
    readonly property real xl: 28
    readonly property real xlIncreased: 32
    readonly property real xxl: 48

    // type scale (px)
    readonly property var displayLarge: ({ size: 57, weight: Font.Normal, spacing: -0.25 })
    readonly property var displayMedium: ({ size: 45, weight: Font.Normal, spacing: 0 })
    readonly property var displaySmall: ({ size: 36, weight: Font.Normal, spacing: 0 })
    readonly property var headlineLarge: ({ size: 32, weight: Font.Normal, spacing: 0 })
    readonly property var headlineMedium: ({ size: 28, weight: Font.Normal, spacing: 0 })
    readonly property var headlineSmall: ({ size: 24, weight: Font.Normal, spacing: 0 })
    readonly property var titleLarge: ({ size: 22, weight: Font.Normal, spacing: 0 })
    readonly property var titleMedium: ({ size: 16, weight: Font.Medium, spacing: 0.15 })
    readonly property var titleSmall: ({ size: 14, weight: Font.Medium, spacing: 0.1 })
    readonly property var bodyLarge: ({ size: 16, weight: Font.Normal, spacing: 0.3 })
    readonly property var bodyMedium: ({ size: 14, weight: Font.Normal, spacing: 0.25 })
    readonly property var bodySmall: ({ size: 12, weight: Font.Normal, spacing: 0.4 })
    readonly property var labelLarge: ({ size: 14, weight: Font.Medium, spacing: 0.1 })
    readonly property var labelMedium: ({ size: 12, weight: Font.Medium, spacing: 0.5 })
    readonly property var labelSmall: ({ size: 11, weight: Font.Medium, spacing: 0.5 })

    function alpha(col, a) { return Qt.rgba(col.r, col.g, col.b, a) }
    function mix(a, b, t) { return Qt.rgba(a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t) }
    function time(s) { return Tools.formatTime(s) }
    function icon(name, col) { return "image://icon/" + name + "/" + col }
    function plural(n, one, many) { return n + " " + (n === 1 ? one : (many || one + "s")) }

    // the playful shapes Strata uses for covers, artists and decorations
    readonly property var playful: ["cookie9", "cookie7", "clover4", "flower", "sunny", "softBurst", "cookie12", "pentagon", "puffy", "clover8", "cookie6", "verySunny", "hexagon", "burst"]
    function shapeFor(text) {
        var h = 0
        for (var i = 0; i < text.length; ++i) h = (h * 31 + text.charCodeAt(i)) % 9973
        return playful[h % playful.length]
    }
}
