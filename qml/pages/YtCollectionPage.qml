// A YouTube Music album or playlist: its songs, each one or all of them to download.
import QtQuick
import Strata.Core
import "../components"

Item {
    id: page
    property string kind: "album"
    property string collectionId: ""
    property string title: ""
    property string artist: ""
    property string thumb: ""
    property var info: null          // (not "data": that is every item's list of children, and taking it left the page empty)
    property var tracks: info ? info.tracks : []
    property bool loading: !info
    property string error: ""
    Component.onCompleted: {
        if (info) { if (!title) title = info.title; if (!thumb && tracks.length) thumb = tracks[0].thumb; return }
        YouTube.tracks(kind, collectionId, artist, function(r, err) {
            loading = false
            if (err) { error = err; return }
            tracks = r.tracks || []
            if (!title) title = r.title
        })
    }
    ListView {
        id: list
        anchors.fill: parent
        clip: true
        model: page.tracks
        bottomMargin: 132
        boundsBehavior: Flickable.StopAtBounds
        header: Item {
            width: list.width; height: 300
            Row {
                x: 40; anchors.verticalCenter: parent.verticalCenter; anchors.verticalCenterOffset: 10
                spacing: 32
                Cover { width: 200; height: 200; source: page.thumb; shape: page.kind === "album" ? "squircle" : "cookie9"; placeholder: page.kind === "album" ? "album" : "queue_music" }
                Column {
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 8
                    width: list.width - 340
                    MText { text: page.kind === "album" ? "ALBUM · YOUTUBE MUSIC" : page.kind === "song" ? "SONG · YOUTUBE" : "PLAYLIST · YOUTUBE MUSIC"; role: "labelLarge"; color: Style.c.primary; font.letterSpacing: 1.2 }
                    MText { width: parent.width; text: page.title; role: "displaySmall"; font.weight: Font.Medium; wrapMode: Text.Wrap; maximumLineCount: 2 }
                    MText { text: (page.artist ? page.artist + " · " : "") + Style.plural(page.tracks.length, "song"); role: "bodyLarge"; color: Style.c.onSurfaceVariant }
                    Item { width: 1; height: 8 }
                    Row {
                        spacing: 8
                        MButton { text: "Download all"; icon: "download"; size: "m"; enabled: page.tracks.length > 0; onClicked: YouTube.download(page.tracks) }
                        MButton { visible: page.tracks.length > 0; text: "Play first"; icon: "play_arrow"; kind: "tonal"; size: "m"; onClicked: { YouTube.playNow(page.tracks[0]); YouTube.download(page.tracks) } }
                    }
                }
            }
            LoadingIndicator { anchors.horizontalCenter: parent.horizontalCenter; anchors.bottom: parent.bottom; visible: page.loading; size: 48 }
            MText { anchors.bottom: parent.bottom; x: 40; visible: page.error !== ""; text: page.error; color: Style.c.error; role: "bodyLarge" }
        }
        delegate: YtRow {
            width: ListView.view.width - 32; x: 16
            item: ({ kind: "song", id: modelData.id, title: modelData.title, artist: modelData.artist, album: modelData.album, albumartist: modelData.albumartist, year: modelData.year, track: modelData.track, thumb: modelData.thumb, sub: modelData.artist })
        }
    }
    IconButton { x: 28; y: 28; icon: "arrow_back"; kind: "tonal"; size: 44; onClicked: app.back() }
}
