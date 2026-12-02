// Bars (or a mirror, dots or a wave) that move with the music, drawn from the engine's spectrum (in C++, see SpectrumView).
import QtQuick
import Strata.Core
import "../components"

SpectrumView {
    property var cs: Theme.cover
    player: Player
    style: Prefs.vizStyle
    colorMode: Prefs.vizColor
    color: cs.primary
    strength: Prefs.vizStrength
    rounded: Prefs.vizRounded
}
