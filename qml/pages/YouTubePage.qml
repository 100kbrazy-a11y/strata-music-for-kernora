// Search & Download: YouTube Music search (songs, albums, playlists, artists) or a pasted link.
import QtQuick
import QtQuick.Controls.Basic as B
import Strata.Core
import "../components"

Item {
    id: page
    property string initialQuery: ""
    property string initialType: "song"
    property string type: initialType
    property var results: []
    property bool loading: false
    property string error: ""
    property string asked: ""

    // the sidebar's search bar is the search bar: this page searches whatever's typed there
    readonly property string q: app.search.trim()
    property string status: ""          // what's happening right now, from YouTube's own log
    property var trail: []              // the last steps, shown with an error so it's clear what went wrong
    Connections { target: YouTube; function onLogChanged() { if (!page.loading) return; var l = YouTube.log; if (l.length) page.status = String(l[l.length - 1]).replace(/^\d\d:\d\d:\d\d /, ""); page.trail = l.slice(-6) } }
    Timer { id: typing; interval: 700; onTriggered: if (page.visible && page.q.length >= 2 && page.q !== page.asked) page.go() }
    onQChanged: if (visible) typing.restart()
    Connections { target: app; function onSearchSubmitted() { if (page.visible) { typing.stop(); page.go() } } }
    onVisibleChanged: if (visible && q && q !== asked) go()

    function go() {
        var q = page.q
        if (!q) return
        status = "Starting…"; trail = []
        asked = q
        error = ""
        loading = true
        results = []
        if (/^https?:\/\//.test(q) || /youtu/.test(q)) {
            YouTube.link(q, function(r, err) {
                loading = false
                if (err) { error = "Couldn't open the link: " + err; return }
                if (r.isArtist) app.open("ytartist", { artistId: r.id, info: r })
                else app.open("ytcollection", { info: r, kind: r.tracks && r.tracks.length === 1 ? "song" : "playlist" })
            })
            return
        }
        YouTube.search(q, type, function(r, err) {
            if (q !== page.asked) return
            loading = false
            if (err) error = "Search failed: " + err
            else if (!r || r.length === 0) error = "YouTube Music found nothing for “" + q + "”"
            else results = r
        })
    }
    Component.onCompleted: if (initialQuery) app.search = initialQuery

    ListView {
        id: list
        anchors.fill: parent
        clip: true
        model: page.results
        bottomMargin: 132
        boundsBehavior: Flickable.StopAtBounds
        header: Column {
            width: list.width
            spacing: 20
            Item { width: 1; height: 24 }
            Row {
                x: 36; spacing: 20
                MaterialShape {
                    width: 72; height: 72; shape: "softBurst"; color: Style.c.errorContainer
                    Icon { anchors.centerIn: parent; name: "travel_explore"; size: 34; color: Style.c.onErrorContainer }
                    RotationAnimation on rotation { paused: running && !Frames.drawing; from: 0; to: 360; duration: 30000; loops: Animation.Infinite; running: Style.motion && page.visible }
                }
                Column {
                    anchors.verticalCenter: parent.verticalCenter
                    MText { text: "Search & Download"; role: "displaySmall"; font.weight: Font.Medium }
                    MText { text: "Find songs, albums, playlists and artists on YouTube Music, or paste a link"; role: "bodyLarge"; color: Style.c.onSurfaceVariant }
                }
            }
            MText { x: 36; width: parent.width - 72; wrapMode: Text.Wrap; role: "titleMedium"
                text: page.q ? (page.loading ? "Searching for “" + page.q + "”" : page.asked ? "Results for “" + page.asked + "”" : "Press Enter to search for “" + page.q + "”")
                             : "Type in the search bar at the top left: a song, album, artist… or paste a YouTube link" }
            ButtonGroup {
                x: 36
                options: [{ text: "Songs", icon: "music_note", value: "song" }, { text: "Albums", icon: "album", value: "album" }, { text: "Playlists", icon: "queue_music", value: "playlist" }, { text: "Artists", icon: "artist", value: "artist" }]
                value: page.type
                onPicked: (v) => { page.type = v; page.go() }
            }
            Row {
                x: 36; spacing: 12
                visible: page.loading
                LoadingIndicator { size: 40 }
                MText { text: page.status || "Asking YouTube Music…"; width: Math.min(640, list.width - 150); elide: Text.ElideRight; role: "bodyLarge"; color: Style.c.onSurfaceVariant; anchors.verticalCenter: parent.verticalCenter }
            }
            // every error, with what led up to it
            Column {
                x: 36; width: parent.width - 72; spacing: 8
                visible: page.error !== ""
                MText { width: parent.width; text: page.error; role: "bodyLarge"; color: Style.c.error; wrapMode: Text.Wrap }
                MText { width: parent.width; visible: page.trail.length > 0; text: "What happened:\n" + page.trail.join("\n"); role: "bodySmall"; font.family: "monospace"; color: Style.c.onSurfaceVariant; wrapMode: Text.Wrap }
                Row { spacing: 8
                    MButton { text: "Try again"; icon: "refresh"; kind: "tonal"; onClicked: page.go() }
                    MButton { text: "Test YouTube"; icon: "troubleshoot"; kind: "text"; onClicked: app.go("settings", { page: "downloads" }) } }
            }
            Row {
                x: 36; spacing: 8
                visible: page.type === "song" && page.results.length > 1
                MButton { text: "Download all " + page.results.length; icon: "download"; kind: "tonal"; onClicked: YouTube.download(page.results) }
            }
            MText { x: 36; width: parent.width - 72; visible: !page.loading && page.results.length === 0 && page.asked === ""; wrapMode: Text.Wrap; role: "bodyMedium"; color: Style.c.onSurfaceVariant
                text: "Songs are saved to " + Library.downloadDir + " and added to your library. Only download music you have the right to." }
        }
        delegate: YtRow {
            width: ListView.view.width - 32; x: 16
            item: modelData
            onMenu: (x, y) => app.ytArtistMenu(modelData, x, y)
            onOpen: {
                if (modelData.kind === "artist") app.open("ytartist", { artistId: modelData.id, title: modelData.title })
                else app.open("ytcollection", { kind: modelData.kind, collectionId: modelData.id, title: modelData.title, artist: modelData.artist, thumb: modelData.thumb })
            }
        }
    }
}
