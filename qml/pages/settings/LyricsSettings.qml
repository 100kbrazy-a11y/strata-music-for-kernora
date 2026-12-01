import QtQuick
import Strata.Core
import "../../components"

Page {
    title: "Lyrics"
    SettingGroup {
        SettingRow { title: "Text size"; help: Prefs.lyricsSize + " px"; MSlider { width: 220; from: 18; to: 56; stepSize: 2; value: Prefs.lyricsSize; onMoved: (v) => Prefs.lyricsSize = v } }
        SettingRow { title: "Line up"; ButtonGroup { options: [{ text: "Left", icon: "format_align_left", value: "left" }, { text: "Centre", icon: "format_align_center", value: "center" }]; value: Prefs.lyricsAlign; onPicked: (v) => Prefs.lyricsAlign = v } }
        SettingRow { title: "Light up each word as it's sung"; help: "Uses the word timing in the lyrics file, or spreads each line over its words"; MSwitch { checked: Prefs.lyricsWordHighlight; onToggled: (on) => Prefs.lyricsWordHighlight = on } }
        SettingRow { title: "Other lines"; help: "How bright the lines that aren't being sung are"; MSlider { width: 220; from: 0.15; to: 0.7; stepSize: 0.05; value: Prefs.lyricsDim; onMoved: (v) => Prefs.lyricsDim = v } }
    }
    SettingGroup {
        title: "Where lyrics come from"
        SettingRow { title: "Your own .lrc"; help: "A .lrc file with the same name next to the song, or one you import from the lyrics menu"; icon: "subject" }
        SettingRow { title: "LRCLIB"; help: "Free synced lyrics, looked up online and kept on this computer"; icon: "language" }
    }
}
