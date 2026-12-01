import QtQuick
import Strata.Core
import "../../components"

Page {
    title: "Player"
    SettingGroup {
        title: "The full-screen player"
        SettingRow { title: "Opens on"; ButtonGroup { options: [{ text: "Lyrics", value: "lyrics" }, { text: "Now Playing", value: "now" }, { text: "Artist", value: "artist" }]; value: Prefs.startPage; onPicked: (v) => Prefs.startPage = v } }
        SettingRow { title: "Cover shape"; help: "The shape the album cover is cut into" }
        Flow {
            x: 20; width: parent.width - 40; spacing: 10; bottomPadding: 16
            Repeater {
                model: ["squircle", "circle", "cookie9", "cookie12", "cookie7", "cookie4", "clover4", "clover8", "flower", "sunny", "softBurst", "pentagon", "hexagon", "puffy"]
                delegate: Item {
                    width: 64; height: 64
                    MaterialShape { anchors.fill: parent; shape: modelData; color: Prefs.coverShape === modelData ? Style.c.primary : Style.c.secondaryContainer
                        source: Player.current.cover || ""
                        borderWidth: Prefs.coverShape === modelData ? 3 : 0; borderColor: Style.c.primary }
                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: Prefs.coverShape = modelData }
                }
            }
        }
        SettingRow { title: "Turn the cover while music plays"; MSwitch { checked: Prefs.spinCover; onToggled: (on) => Prefs.spinCover = on } }
        SettingRow { title: "Wavy seek bar"; help: "The played part waves while music plays"; MSwitch { checked: Prefs.wavySeek; onToggled: (on) => Prefs.wavySeek = on } }
        SettingRow { title: "Show time left instead of the length"; MSwitch { checked: Prefs.remainingTime; onToggled: (on) => Prefs.remainingTime = on } }
    }
}
