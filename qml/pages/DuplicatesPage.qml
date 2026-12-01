// Songs that are in the library more than once (same artist and title).
import QtQuick
import Strata.Core
import "../components"

Item {
    id: page
    readonly property var groups: Library.revision >= 0 ? Library.duplicates() : []
    Flickable {
        anchors.fill: parent
        contentHeight: col.implicitHeight + 150
        clip: true
        Column {
            id: col
            x: 36; y: 32; width: parent.width - 72
            spacing: 16
            PageHeader { width: parent.width; title: "Duplicates"; subtitle: page.groups.length ? Style.plural(page.groups.length, "song") + " found more than once" : "No duplicates. Nice and tidy." }
            Repeater {
                model: page.groups
                delegate: Card {
                    width: col.width
                    height: inner.implicitHeight + 24
                    Column {
                        id: inner
                        x: 8; y: 12; width: parent.width - 16
                        MText { x: 12; text: modelData.title + " — " + modelData.artist; role: "titleMedium"; width: parent.width - 24 }
                        Repeater {
                            model: modelData.ids
                            delegate: SongRow {
                                width: parent.width
                                property var s: Library.get(modelData)
                                songId: modelData; title: s.path ? s.path.split("/").slice(-2).join("/") : ""; artist: Tools.formatBytes(s.size || 0) + " · " + (s.plays || 0) + " plays"; showAlbum: false
                                cover: s.cover || ""; duration: s.duration || 0; liked: s.liked === true; path: s.path || ""
                                onPlay: Player.playSong(modelData)
                                onMenu: (x, y) => app.songMenu([modelData], x, y, {})
                            }
                        }
                    }
                }
            }
        }
    }
    IconButton { x: 28; y: 28; icon: "arrow_back"; kind: "tonal"; size: 44; visible: app.pageDepth > 1; onClicked: app.back() }
}
