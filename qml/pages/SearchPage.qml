// Search everything: your songs, albums and artists as you type, and YouTube Music under them.
import QtQuick
import Strata.Core
import "../components"

Item {
    id: page
    readonly property string q: app.search
    SongList { id: songs; query: page.q.length > 0 ? page.q : "\u0001"; sort: "plays"; descending: true }
    AlbumList { id: albums; query: page.q.length > 0 ? page.q : "\u0001" }
    ArtistList { id: artists; query: page.q.length > 0 ? page.q : "\u0001" }
    property var yt: []
    property bool ytLoading: false
    property string ytError: ""
    property string ytStatus: ""
    Connections { target: YouTube; function onLogChanged() { if (page.ytLoading && YouTube.log.length) page.ytStatus = String(YouTube.log[YouTube.log.length - 1]).replace(/^\d\d:\d\d:\d\d /, "") } }
    Timer {
        id: ytTimer
        interval: 500
        onTriggered: {
            if (page.q.length < 2 || !Prefs.ytInSearch || !YouTube.available) { page.yt = []; return }
            var asked = page.q
            page.ytLoading = true; page.ytError = ""; page.ytStatus = ""
            YouTube.search(asked, "song", function(r, err) {
                if (asked !== page.q) return
                page.ytLoading = false
                page.yt = err || !r ? [] : r.slice(0, 8)
                page.ytError = err ? "YouTube Music search failed: " + err : (!r || r.length === 0) ? "YouTube Music found nothing for “" + asked + "”" : ""
            })
        }
    }
    onQChanged: { ytTimer.restart(); if (q.length > 2) saveTimer.restart() }
    Timer { id: saveTimer; interval: 2500; onTriggered: { var r = Prefs.recentSearches.filter(function(x) { return x !== page.q }); r.unshift(page.q); Prefs.recentSearches = r.slice(0, 10) } }

    Flickable {
        anchors.fill: parent
        contentHeight: col.implicitHeight + 150
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        Column {
            id: col
            x: 36; y: 36
            width: parent.width - 72
            spacing: 20
            MText { text: page.q ? "Results for “" + page.q + "”" : "Search"; role: "displaySmall"; font.weight: Font.Medium; width: parent.width }
            Column {
                visible: page.q === ""
                width: parent.width
                spacing: 8
                MText { text: "Recent searches"; role: "titleMedium"; color: Style.c.onSurfaceVariant; visible: Prefs.recentSearches.length > 0 }
                Flow { width: parent.width; spacing: 8
                    Repeater { model: Prefs.recentSearches; Chip { text: modelData; icon: "history"; filter: false; onClicked: sidebar.setSearch(modelData) } } }
            }
            Column {
                visible: artists.count > 0
                width: parent.width
                SectionTitle { text: "Artists" }
                ListView {
                    width: parent.width; height: 220
                    orientation: ListView.Horizontal; spacing: 16; clip: true
                    model: artists
                    delegate: AlbumCard { width: 150; round: true; title: model.name; subtitle: Style.plural(model.songCount, "song"); cover: model.cover; hoverShape: Style.shapeFor(model.name)
                        onClicked: app.openArtist(model.name); onPlay: Player.playSongs(Library.idsOf("artist:" + model.name), 0, model.name, true) }
                }
            }
            Column {
                visible: songs.count > 0
                width: parent.width
                SectionTitle { text: "Songs"; action: songs.count > 8 ? "Play all " + songs.count : ""; onClicked: Player.playSongs(songs.ids(), 0, "Search") }
                Repeater {
                    model: Math.min(8, songs.count)
                    delegate: SongRow {
                        width: parent.width
                        property var s: songs.get(index)
                        songId: s.id || ""; title: s.title || ""; artist: s.artist || ""; album: s.album || ""; cover: s.cover || ""; duration: s.duration || 0; liked: s.liked === true; path: s.path || ""
                        onPlay: Player.playSongs([s.id], 0, "Search")
                        onMenu: (x, y) => app.songMenu([s.id], x, y, {})
                    }
                }
            }
            Column {
                visible: albums.count > 0
                width: parent.width
                SectionTitle { text: "Albums" }
                ListView {
                    width: parent.width; height: 250
                    orientation: ListView.Horizontal; spacing: 16; clip: true
                    model: albums
                    delegate: AlbumCard { width: 170; title: model.title; subtitle: model.artist; cover: model.cover; hoverShape: Style.shapeFor(model.title)
                        onClicked: app.openAlbum(model.albumKey); onPlay: Player.playSongs(Library.idsOf("album:" + model.albumKey), 0, model.title) }
                }
            }
            MText { visible: page.q !== "" && songs.count === 0 && albums.count === 0 && artists.count === 0; text: "Nothing in your library matches “" + page.q + "”"; role: "bodyLarge"; color: Style.c.onSurfaceVariant }
            Column {
                visible: page.q.length >= 2 && Prefs.ytInSearch && YouTube.available
                width: parent.width
                spacing: 4
                Row {
                    spacing: 12; height: 48
                    MText { text: "From YouTube Music"; role: "titleLarge"; font.weight: Font.Medium; anchors.verticalCenter: parent.verticalCenter }
                    LoadingIndicator { visible: page.ytLoading; size: 32; anchors.verticalCenter: parent.verticalCenter }
                    MText { visible: page.ytLoading; text: page.ytStatus; role: "bodyMedium"; color: Style.c.onSurfaceVariant; elide: Text.ElideRight; width: 420; anchors.verticalCenter: parent.verticalCenter }
                }
                MText { visible: page.ytError !== "" && !page.ytLoading; width: parent.width; text: page.ytError; role: "bodyLarge"; color: Style.c.error; wrapMode: Text.Wrap }
                Repeater { model: page.yt; delegate: YtRow { width: parent.width; item: modelData } }
                MButton { text: "More on YouTube Music"; icon: "travel_explore"; kind: "tonal"; onClicked: app.go("youtube", undefined, true) }   // (the search bar keeps the words, and that page searches them)
            }
        }
    }
}
