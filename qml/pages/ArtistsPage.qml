// Every artist as a grid of playful shapes.
import QtQuick
import Strata.Core
import "../components"

Item {
    id: page
    property string filterText: ""
    ArtistList { id: artists; sort: Prefs.artistsSort; query: page.filterText }
    GridView {
        id: grid
        anchors.fill: parent
        anchors.leftMargin: 28; anchors.rightMargin: 12
        model: artists
        clip: true
        reuseItems: true
        boundsBehavior: Flickable.StopAtBounds
        bottomMargin: 132
        readonly property int cols: Math.max(2, Math.floor(width / 190))
        cellWidth: width / cols
        cellHeight: cellWidth - 24 + 64
        header: Column {
            width: grid.width - 16
            spacing: 16
            Item { width: 1; height: 32 }
            PageHeader {
                x: 8; width: parent.width - 16
                title: "Artists"
                subtitle: Style.plural(artists.count, "artist")
                Repeater {
                    model: [{ k: "name", t: "Name" }, { k: "count", t: "Most songs" }, { k: "plays", t: "Most played" }, { k: "added", t: "Recently added" }]
                    Chip { text: modelData.t; selected: Prefs.artistsSort === modelData.k; onClicked: Prefs.artistsSort = modelData.k }
                }
            }
            FilterBox { x: 8; onTextChanged: page.filterText = text }
            Item { width: 1; height: 4 }
        }
        delegate: Item {
            width: grid.cellWidth; height: grid.cellHeight
            property string pic: ""
            Component.onCompleted: Online.artistPicture(model.name, function(p) { pic = p })
            AlbumCard {
                anchors.horizontalCenter: parent.horizontalCenter
                width: parent.width - 24
                round: true
                baseShape: "circle"
                hoverShape: Style.shapeFor(model.name)
                title: model.name
                subtitle: Style.plural(model.songCount, "song")
                cover: pic !== "" ? pic : model.cover
                onClicked: app.openArtist(model.name)
                onPlay: Player.playSongs(Library.idsOf("artist:" + model.name), 0, model.name, true)
                onMenu: (x, y) => app.songMenu(Library.idsOf("artist:" + model.name), x, y, { title: model.name, context: model.name, inArtist: true })
            }
        }
    }
}
