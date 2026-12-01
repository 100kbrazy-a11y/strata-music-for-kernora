import QtQuick
import Strata.Core
import "../../components"

Page {
    title: "Visualizer"
    SettingGroup {
        SettingRow { title: "Show the visualizer"; help: "Bars that move with the music in the full-screen player"; MSwitch { checked: Prefs.showVisualizer; onToggled: (on) => Prefs.showVisualizer = on } }
        SettingRow { title: "Style"; ButtonGroup { options: [{ text: "Bars", value: "bars" }, { text: "Mirror", value: "mirror" }, { text: "Dots", value: "dots" }, { text: "Wave", value: "wave" }]; value: Prefs.vizStyle; onPicked: (v) => Prefs.vizStyle = v } }
        SettingRow { title: "Colour"; ButtonGroup { options: [{ text: "Accent", value: "accent" }, { text: "White", value: "white" }, { text: "Rainbow", value: "rainbow" }]; value: Prefs.vizColor; onPicked: (v) => Prefs.vizColor = v } }
        SettingRow { title: "Bars"; help: Prefs.vizBars; MSlider { width: 220; from: 16; to: 96; stepSize: 4; value: Prefs.vizBars; onMoved: (v) => Prefs.vizBars = v } }
        SettingRow { title: "Height"; help: Math.round(Prefs.vizHeight * 100) + "% of the player"; MSlider { width: 220; from: 0.08; to: 0.5; stepSize: 0.02; value: Prefs.vizHeight; onMoved: (v) => Prefs.vizHeight = v } }
        SettingRow { title: "Strength"; help: "How far the bars jump"; MSlider { width: 220; from: 0.4; to: 2; stepSize: 0.1; value: Prefs.vizStrength; onMoved: (v) => Prefs.vizStrength = v } }
        SettingRow { title: "Rounded ends"; MSwitch { checked: Prefs.vizRounded; onToggled: (on) => Prefs.vizRounded = on } }
    }
}
