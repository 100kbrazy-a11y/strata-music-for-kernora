import QtQuick
import Strata.Core
import "../../components"

Page {
    title: "Library"
    readonly property var st: Library.revision >= 0 ? Library.stats() : ({})
    Rectangle {
        width: parent.width; height: 120; radius: 28
        color: Style.c.primaryContainer
        Row {
            anchors.centerIn: parent
            spacing: 48
            Repeater {
                model: [[st.songs, "songs"], [st.albums, "albums"], [st.artists, "artists"], [Math.round(st.hours || 0), "hours"], [Tools.formatBytes(st.bytes || 0), "on disk"]]
                Column {
                    MText { anchors.horizontalCenter: parent.horizontalCenter; text: modelData[0]; role: "headlineMedium"; font.weight: Font.Medium; color: Style.c.onPrimaryContainer }
                    MText { anchors.horizontalCenter: parent.horizontalCenter; text: modelData[1]; role: "labelLarge"; color: Style.c.onPrimaryContainer }
                }
            }
        }
    }
    SettingGroup {
        title: "Folders"
        Repeater {
            model: Library.folders
            SettingRow { title: modelData.split("/").pop() || modelData; help: modelData; icon: "folder"
                Row { spacing: 4
                    IconButton { icon: "folder_open"; tip: "Open"; onClicked: Tools.openFolder(modelData) }
                    IconButton { icon: "close"; tip: "Stop watching this folder"; onClicked: Library.removeFolder(modelData) } } }
        }
        SettingRow { title: "Add a folder"; icon: "add"; clickable: true; onClicked: dialogs.addFolder() }
        SettingRow { title: Library.scanning ? Library.scanStatus : "Look for new music now"; icon: "refresh"; clickable: !Library.scanning; onClicked: Library.rescan()
            LoadingIndicator { visible: Library.scanning; size: 32 } }
    }
    SettingGroup {
        title: "Tidy up"
        SettingRow { title: "Find missing covers"; help: "Looks up album art online (iTunes and Deezer)"; icon: "add_photo_alternate"; clickable: !Online.busy; onClicked: Online.findMissingCovers()
            LoadingIndicator { visible: Online.busy; size: 32 } }
        SettingRow { title: "Find genres"; help: "For songs that don't have one (slow on purpose, to be kind to iTunes)"; icon: "sell"; clickable: !Online.busy; onClicked: Online.findGenres() }
        SettingRow { title: "Duplicates"; help: "Songs that are in the library more than once"; icon: "content_copy"; clickable: true; onClicked: app.open("duplicates") }
        SettingRow { title: "Import a playlist (.m3u)"; icon: "upload"; clickable: true; onClicked: dialogs.importM3u() }
        SettingRow { title: "Add a music pack"; help: "A …-musicpack.zip from the Android, iPhone or Mac app"; icon: "package_2"; clickable: true; onClicked: dialogs.addPack() }
    }
}
