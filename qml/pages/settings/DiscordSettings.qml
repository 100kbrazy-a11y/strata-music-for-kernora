import QtQuick
import Strata.Core
import "../../components"

Page {
    title: "Discord"
    SettingGroup {
        SettingRow { title: "Show what I'm listening to on Discord"; help: Discord.connected ? "Connected to the Discord app" : "Waiting for the Discord app (it needs to be open on this computer)"; icon: "forum"
            MSwitch { checked: Prefs.discord; onToggled: (on) => Prefs.discord = on } }
        SettingRow { title: "Show the album cover"; MSwitch { checked: Prefs.discordCover; onToggled: (on) => Prefs.discordCover = on } }
        SettingRow { title: "Show the song's progress"; MSwitch { checked: Prefs.discordTimeline; onToggled: (on) => Prefs.discordTimeline = on } }
        SettingRow { title: "Clear my status while music is paused"; MSwitch { checked: Prefs.discordHidePaused; onToggled: (on) => Prefs.discordHidePaused = on } }
    }
    MText { width: parent.width; wrapMode: Text.Wrap; role: "bodyMedium"; color: Style.c.onSurfaceVariant
        text: "Strata talks to the Discord app on this computer through its local connection, the official way, so you never sign in here. Works with Discord installed as a .deb, Flatpak or Snap." }
}
