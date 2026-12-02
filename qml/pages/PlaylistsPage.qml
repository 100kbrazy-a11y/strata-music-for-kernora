// Your playlists and smart playlists.
import QtQuick
import Strata.Core
import "../components"

Item {
    id: page
    readonly property var all: Library.smartPlaylists.map(function(p) { var i = Library.playlistInfo(p.id); i.smart = true; return i }).concat(Library.playlists)
    GridView {
        id: grid
        anchors.fill: parent
        anchors.leftMargin: 28; anchors.rightMargin: 12
        model: page.all
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        bottomMargin: 132
        readonly property int cols: Math.max(2, Math.floor(width / 210))
        cellWidth: width / cols
        cellHeight: cellWidth - 20 + 72
        header: Column {
            width: grid.width - 16
            spacing: 16
            Item { width: 1; height: 32 }
            PageHeader {
                x: 8; width: parent.width - 16
                title: "Playlists"
                subtitle: Style.plural(Library.playlists.length, "playlist") + " · " + Style.plural(Library.smartPlaylists.length, "smart playlist")
                MButton { text: "New Playlist"; icon: "add"; size: "m"; onClicked: dialogs.newPlaylist([]) }
                MButton { text: "New Smart Playlist"; icon: "wand_stars"; kind: "tonal"; size: "m"; onClicked: dialogs.smartPlaylist(null) }
                MButton { text: "Import .m3u"; icon: "upload"; kind: "outlined"; size: "m"; onClicked: dialogs.importM3u() }
            }
            Item { width: 1; height: 4 }
        }
        delegate: Item {
            width: grid.cellWidth; height: grid.cellHeight
            Item {
                anchors.horizontalCenter: parent.horizontalCenter
                width: parent.width - 20
                height: parent.height
                // a 2×2 collage of the first covers, or a shape with an icon
                MaterialShape {
                    id: tile
                    width: parent.width; height: width
                    shape: "squircle"
                    shapeTo: Style.shapeFor(modelData.name)
                    morph: m.containsMouse && Style.motion ? 1 : 0
                    Behavior on morph { enabled: Style.motion; SpringAnimation { spring: Style.springSlow.s; damping: Style.springSlow.d; epsilon: 0.005 } }
                    color: modelData.smart ? Style.c.tertiaryContainer : Style.c.secondaryContainer
                    source: modelData.covers.length > 0 && modelData.covers.length < 4 ? modelData.covers[0] : ""
                    Grid {
                        visible: modelData.covers.length >= 4
                        anchors.fill: parent
                        anchors.margins: parent.width * 0.08
                        columns: 2; spacing: 4
                        Repeater { model: modelData.covers.slice(0, 4); Cover { width: (tile.width * 0.84 - 4) / 2; height: width; source: modelData; radius: index === 0 ? 24 : index === 3 ? 24 : 10 } }
                    }
                    Icon { visible: modelData.covers.length === 0; anchors.centerIn: parent; name: modelData.smart ? "wand_stars" : "queue_music"; fill: true; size: parent.width * 0.32; color: modelData.smart ? Style.c.onTertiaryContainer : Style.c.onSecondaryContainer }
                }
                Column {
                    y: tile.height + 10; width: parent.width; spacing: 2
                    MText { width: parent.width; text: modelData.name; role: "titleSmall" }
                    MText { width: parent.width; text: (modelData.smart ? "Smart · " : "") + Style.plural(modelData.count, "song"); role: "bodySmall"; color: Style.c.onSurfaceVariant }
                }
                MouseArea { id: m; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: app.openPlaylist(modelData.id) }
            }
        }
    }
}
