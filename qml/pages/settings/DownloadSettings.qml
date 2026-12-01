import QtQuick
import Strata.Core
import "../../components"

Page {
    title: "YouTube & downloads"
    property string testResult: ""
    property bool testing: false
    SettingGroup {
        SettingRow { title: "Save downloads as"; help: Prefs.downloadFormat === "opus" ? "Opus: YouTube's own audio, kept as it is (best quality, smallest)" : Prefs.downloadFormat === "m4a" ? "M4A (AAC): plays everywhere" : "MP3: plays everywhere, a little bigger"
            ButtonGroup { options: [{ text: "Opus", value: "opus" }, { text: "M4A", value: "m4a" }, { text: "MP3", value: "mp3" }]; value: Prefs.downloadFormat; onPicked: (v) => Prefs.downloadFormat = v } }
        SettingRow { title: "Songs at the same time"; help: Prefs.concurrentDownloads; MSlider { width: 200; from: 1; to: 4; stepSize: 1; value: Prefs.concurrentDownloads; onMoved: (v) => Prefs.concurrentDownloads = v } }
        SettingRow { title: "YouTube Music in search"; help: "Songs you don't have show up under your own while you type"; MSwitch { checked: Prefs.ytInSearch; onToggled: (on) => Prefs.ytInSearch = on } }
        SettingRow { title: "Download folder"; help: Library.downloadDir; icon: "folder"; clickable: true; onClicked: Tools.openFolder(Library.downloadDir) }
    }
    SettingGroup {
        title: "When something goes wrong"
        SettingRow { title: "Test YouTube"; help: testResult !== "" ? testResult : "Searches and finds the audio of one song, and says which step failed"; icon: "manage_search"
            Row { spacing: 8
                LoadingIndicator { visible: testing; size: 32 }
                MButton { kind: "tonal"; text: "Test"; enabled: !testing; onClicked: { testing = true; testResult = ""; YouTube.test(function(r) { testing = false; testResult = r }) } } } }
        SettingRow { title: "Start the YouTube page over"; help: YouTube.open ? "It's open now" : "It's closed (it only opens while searching or downloading)"; icon: "restart_alt"; clickable: true; onClicked: YouTube.reset() }
        Rectangle {
            x: 16; width: parent.width - 32; height: 220; radius: 16
            color: Style.c.surfaceContainerHighest
            Flickable {
                anchors.fill: parent; anchors.margins: 12
                contentHeight: logText.implicitHeight
                clip: true
                Text { id: logText; width: parent.width; text: YouTube.log.slice(-80).join("\n") || "Nothing yet"; font.family: "monospace"; font.pixelSize: 12; color: Style.c.onSurfaceVariant; wrapMode: Text.Wrap }
            }
        }
        Item { width: 1; height: 12 }
    }
}
