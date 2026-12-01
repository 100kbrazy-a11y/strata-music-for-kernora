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

    function go() {
        var q = input.text.trim()
        if (!q) return
        asked = q
        error = ""
        loading = true
        results = []
        if (/^https?:\/\//.test(q) || /youtu/.test(q)) {
            YouTube.link(q, function(r, err) {
                loading = false
                if (err) { error = err; return }
                if (r.isArtist) app.open("ytartist", { artistId: r.id, data: r })
                else app.open("ytcollection", { data: r, kind: r.tracks && r.tracks.length === 1 ? "song" : "playlist" })
            })
            return
        }
        YouTube.search(q, type, function(r, err) { if (q !== page.asked) return; loading = false; if (err) error = err; else results = r })
    }
    Component.onCompleted: if (initialQuery) { input.text = initialQuery; go() }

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
                    RotationAnimation on rotation { from: 0; to: 360; duration: 30000; loops: Animation.Infinite; running: Style.motion && page.visible }
                }
                Column {
                    anchors.verticalCenter: parent.verticalCenter
                    MText { text: "Search & Download"; role: "displaySmall"; font.weight: Font.Medium }
                    MText { text: "Find songs, albums, playlists and artists on YouTube Music, or paste a link"; role: "bodyLarge"; color: Style.c.onSurfaceVariant }
                }
            }
            Rectangle {
                x: 36; width: Math.min(720, parent.width - 72); height: 64; radius: 32
                color: Style.c.surfaceContainerHighest
                Icon { id: si; x: 22; anchors.verticalCenter: parent.verticalCenter; name: "search"; color: Style.c.onSurfaceVariant }
                B.TextField {
                    id: input
                    anchors.left: si.right; anchors.leftMargin: 10; anchors.right: goBtn.left; anchors.rightMargin: 8
                    anchors.verticalCenter: parent.verticalCenter
                    background: null
                    font.family: Style.font; font.pixelSize: 18
                    color: Style.c.onSurface
                    placeholderText: "Artist, song, album… or a YouTube link"
                    placeholderTextColor: Style.c.onSurfaceVariant
                    selectionColor: Style.alpha(Style.c.primary, 0.35)
                    onAccepted: page.go()
                    Component.onCompleted: forceActiveFocus()
                }
                MButton { id: goBtn; anchors.right: parent.right; anchors.rightMargin: 8; anchors.verticalCenter: parent.verticalCenter; text: "Search"; onClicked: page.go() }
            }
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
                MText { text: "Asking YouTube Music…"; role: "bodyLarge"; color: Style.c.onSurfaceVariant; anchors.verticalCenter: parent.verticalCenter }
            }
            MText { x: 36; visible: page.error !== ""; width: parent.width - 72; text: page.error; role: "bodyLarge"; color: Style.c.error; wrapMode: Text.Wrap }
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
            onOpen: {
                if (modelData.kind === "artist") app.open("ytartist", { artistId: modelData.id, title: modelData.title })
                else app.open("ytcollection", { kind: modelData.kind, collectionId: modelData.id, title: modelData.title, artist: modelData.artist, thumb: modelData.thumb })
            }
        }
    }
}
