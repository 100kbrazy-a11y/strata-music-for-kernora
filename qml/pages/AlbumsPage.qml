// Every album as a grid of covers.
import QtQuick
import Strata.Core
import "../components"

Item {
    id: page
    property string filterText: ""
    AlbumList { id: albums; sort: Prefs.albumsSort; query: page.filterText }
    GridView {
        id: grid
        anchors.fill: parent
        anchors.leftMargin: 28; anchors.rightMargin: 12
        model: albums
        clip: true
        reuseItems: true
        cacheBuffer: 1200
        boundsBehavior: Flickable.StopAtBounds
        bottomMargin: 132
        readonly property int cols: Math.max(2, Math.floor((width) / (Prefs.albumSize + 28)))
        cellWidth: width / cols
        cellHeight: cellWidth - 20 + 72
        header: Column {
            width: grid.width - 16
            spacing: 16
            Item { width: 1; height: 32 }
            PageHeader {
                x: 8; width: parent.width - 16
                title: "Albums"
                subtitle: Style.plural(albums.count, "album")
                Repeater {
                    model: [{ k: "title", t: "Title" }, { k: "artist", t: "Artist" }, { k: "year", t: "Year" }, { k: "added", t: "Recently added" }]
                    Chip { text: modelData.t; selected: Prefs.albumsSort === modelData.k; onClicked: Prefs.albumsSort = modelData.k }
                }
            }
            FilterBox { x: 8; onTextChanged: page.filterText = text }
            Item { width: 1; height: 4 }
        }
        delegate: Item {
            width: grid.cellWidth; height: grid.cellHeight
            AlbumCard {
                anchors.horizontalCenter: parent.horizontalCenter
                width: parent.width - 20
                title: model.title
                subtitle: model.artist + (model.year ? " · " + model.year : "")
                cover: model.cover
                hoverShape: Style.shapeFor(model.title)
                onClicked: app.openAlbum(model.albumKey)
                onPlay: Player.playSongs(Library.idsOf("album:" + model.albumKey), 0, model.title)
                onMenu: (x, y) => app.songMenu(Library.idsOf("album:" + model.albumKey), x, y, { title: model.title, context: model.title, inAlbum: true })
            }
        }
        Loader {
            active: albums.count === 0 && !Library.scanning
            anchors.centerIn: parent
            sourceComponent: EmptyState { icon: "album"; shape: "flower"; title: "No albums yet"; text: "Albums appear as you add music."; buttonText: "Add Music"; buttonIcon: "add"; onAction: dialogs.addMusic() }
        }
    }
}
