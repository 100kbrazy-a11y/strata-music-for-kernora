// A YouTube Music artist: their albums and singles, top songs, and "Download everything".
import QtQuick
import Strata.Core
import "../components"

Item {
    id: page
    property string artistId
    property string title: ""
    property var info: null          // (not "data": that is every item's list of children, and taking it left the page empty)
    property bool loading: false
    property string error: ""
    function load() {
        error = ""; loading = true
        YouTube.artist(artistId, function(r, err) {
            loading = false
            if (err || !r || !r.name) { error = "Couldn't open the artist: " + (err || "YouTube sent nothing back"); return }
            info = r; title = r.name || title
        })
    }
    readonly property var albumList: info && info.albums ? info.albums : []
    readonly property var topSongs: info && info.top ? info.top : []
    Component.onCompleted: if (!info) load()
    Flickable {
        anchors.fill: parent
        contentHeight: col.implicitHeight + 150
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        Column {
            id: col
            width: parent.width
            spacing: 24
            Item {
                width: parent.width; height: 320
                Row {
                    x: 40; anchors.verticalCenter: parent.verticalCenter; spacing: 32
                    Cover { width: 220; height: 220; source: page.info && page.info.thumb ? page.info.thumb : ""; shape: Style.shapeFor(page.title); placeholder: "artist"
                        RotationAnimation on rotation { paused: running && !Frames.drawing; from: 0; to: 360; duration: 50000; loops: Animation.Infinite; running: Style.motion && page.visible } }
                    Column {
                        anchors.verticalCenter: parent.verticalCenter; spacing: 10
                        MText { text: "ARTIST · YOUTUBE MUSIC"; role: "labelLarge"; color: Style.c.primary; font.letterSpacing: 1.2 }
                        MText { text: page.title; role: "displayMedium"; font.weight: Font.Medium }
                        MText { visible: !!page.info; text: page.info ? Style.plural(page.albumList.length, "album or single", "albums and singles") : ""; role: "bodyLarge"; color: Style.c.onSurfaceVariant }
                        Item { width: 1; height: 8 }
                        MButton { text: "Download everything"; icon: "download"; size: "m"; enabled: !!page.info; onClicked: { YouTube.downloadArtist(page.artistId); app.go("downloads") } }
                    }
                }
                LoadingIndicator { anchors.centerIn: parent; visible: page.loading; size: 56 }
                Row { anchors.bottom: parent.bottom; x: 40; spacing: 16; visible: page.error !== ""
                    MText { anchors.verticalCenter: parent.verticalCenter; width: Math.min(implicitWidth, page.width - 260); wrapMode: Text.Wrap; text: page.error; color: Style.c.error; role: "bodyLarge" }
                    MButton { text: "Try again"; icon: "refresh"; kind: "tonal"; onClicked: page.load() } }
            }
            Column {
                x: 24; width: parent.width - 48
                visible: page.topSongs.length > 0
                SectionTitle { x: 16; text: "Top songs" }
                Repeater { model: page.topSongs; delegate: YtRow { width: parent.width; item: ({ kind: "song", id: modelData.id, title: modelData.title, artist: modelData.artist, album: modelData.album, thumb: modelData.thumb, sub: modelData.album }) } }
            }
            Column {
                x: 40; width: parent.width - 80
                visible: page.albumList.length > 0
                SectionTitle { text: "Albums and singles" }
                Flow {
                    width: parent.width
                    spacing: 20
                    Repeater {
                        model: page.albumList
                        delegate: AlbumCard {
                            width: 170
                            title: modelData.title
                            subtitle: (modelData.single ? "Single" : "Album") + (modelData.year ? " · " + modelData.year : "")
                            cover: modelData.thumb
                            hoverShape: Style.shapeFor(modelData.title)
                            onClicked: app.open("ytcollection", { kind: "album", collectionId: modelData.id, title: modelData.title, artist: page.title, thumb: modelData.thumb })
                            onPlay: YouTube.tracks("album", modelData.id, page.title, function(r, err) { if (!err) YouTube.download(r.tracks) })
                        }
                    }
                }
            }
        }
    }
    IconButton { x: 28; y: 28; icon: "arrow_back"; kind: "tonal"; size: 44; onClicked: app.back() }
}
