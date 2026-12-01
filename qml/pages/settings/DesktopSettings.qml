import QtQuick
import Strata.Core
import "../../components"

Page {
    title: "Desktop & shortcuts"
    SettingGroup {
        SettingRow { title: "Notify me when the song changes"; help: "Only while Strata isn't the window in front"; icon: "notifications"; MSwitch { checked: Prefs.notifySong; onToggled: (on) => Prefs.notifySong = on } }
        SettingRow { title: "Media keys and desktop controls"; help: "Play, pause and skip from the keyboard, Kernora's quick settings, Plasma's media controls and the lock screen (MPRIS)"; icon: "keyboard" }
    }
    SettingGroup {
        title: "Keyboard shortcuts"
        Repeater {
            model: [["Space", "Play or pause"], ["Ctrl + → / ←", "Next / previous song"], ["Shift + → / ←", "Forward / back 10 seconds"], ["Ctrl + ↑ / ↓", "Volume"], ["Ctrl + L", "Favorite the song"],
                    ["Ctrl + P", "Open or close the player"], ["Ctrl + U", "Up Next"], ["Ctrl + F", "Search"], ["Ctrl + S", "Shuffle"], ["Ctrl + R", "Repeat"], ["Ctrl + O", "Add music"], ["Ctrl + ,", "Settings"], ["F11", "Full screen"], ["Esc", "Back / close"]]
            SettingRow { title: modelData[1]
                Rectangle { width: kt.implicitWidth + 20; height: 32; radius: 8; color: Style.c.surfaceContainerHighest
                    MText { id: kt; anchors.centerIn: parent; text: modelData[0]; role: "labelLarge"; color: Style.c.onSurfaceVariant } } }
        }
    }
}
