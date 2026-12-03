// A YouTube Music artist: their albums and singles, top songs, and "Download everything".
import QtQuick
import Strata.Core
import "../components"

Item {
    id: page
    property string artistId
    property string title: ""
    property var data: null
    property bool loading: !data
    property string error: ""
    Component.onCompleted: if (!data) YouTube.artist(artistId, function(r, err) { loading = false; if (err) error = err; else { data = r; title = r.name } })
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
                    Cover { width: 220; height: 220; source: page.data ? page.data.thumb : ""; shape: Style.shapeFor(page.title); placeholder: "artist"
                        RotationAnimation on rotation { paused: running && !Frames.drawing; from: 0; to: 360; duration: 50000; loops: Animation.Infinite; running: Style.motion && page.visible } }
                    Column {
                        anchors.verticalCenter: parent.verticalCenter; spacing: 10
                        MText { text: "ARTIST · YOUTUBE MUSIC"; role: "labelLarge"; color: Style.c.primary; font.letterSpacing: 1.2 }
                        MText { text: page.title; role: "displayMedium"; font.weight: Font.Medium }
                        MText { visible: !!page.data; text: page.data ? Style.plural(page.data.albums.length, "album or single", "albums and singles") : ""; role: "bodyLarge"; color: Style.c.onSurfaceVariant }
                        Item { width: 1; height: 8 }
                        MButton { text: "Download everything"; icon: "download"; size: "m"; enabled: !!page.data; onClicked: { YouTube.downloadArtist(page.artistId); app.go("downloads") } }
                    }
                }
                LoadingIndicator { anchors.centerIn: parent; visible: page.loading; size: 56 }
                MText { anchors.bottom: parent.bottom; x: 40; visible: page.error !== ""; text: page.error; color: Style.c.error; role: "bodyLarge" }
            }
            Column {
                x: 24; width: parent.width - 48
                visible: !!page.data && page.data.top.length > 0
                SectionTitle { x: 16; text: "Top songs" }
                Repeater { model: page.data ? page.data.top : []; delegate: YtRow { width: parent.width; item: ({ kind: "song", id: modelData.id, title: modelData.title, artist: modelData.artist, album: modelData.album, thumb: modelData.thumb, sub: modelData.album }) } }
            }
            Column {
                x: 40; width: parent.width - 80
                visible: !!page.data && page.data.albums.length > 0
                SectionTitle { text: "Albums and singles" }
                Flow {
                    width: parent.width
                    spacing: 20
                    Repeater {
                        model: page.data ? page.data.albums : []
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
