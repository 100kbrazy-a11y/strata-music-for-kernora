// A list of songs: all of them, favorites, recently added, a genre. Sort, filter, play, shuffle, and pick several with
// Ctrl/Shift-click to act on them together.
import QtQuick
import Strata.Core
import "../components"

Item {
    id: page
    property string source: "all"
    property string title: "Songs"
    property string icon: "music_note"
    property string emptyText: "Add a folder of music, drop songs on this window, or download from YouTube Music."
    property bool sortable: true
    property var selection: ({})
    property int selCount: 0
    property int lastClicked: -1
    property string filterText: ""

    SongList {
        id: songs
        source: page.source
        query: page.filterText
        sort: page.sortable ? Prefs.songsSort : ""
        descending: Prefs.songsSort === "added" || Prefs.songsSort === "plays"
    }
    function selectedIds() { var out = []; for (var k in selection) if (selection[k]) out.push(k); return out }
    function clearSelection() { selection = ({}); selCount = 0 }
    function toggleSelect(row, mods) {
        var s = selection
        if (mods & Qt.ShiftModifier && lastClicked >= 0) {
            var a = Math.min(lastClicked, row), b = Math.max(lastClicked, row)
            for (var i = a; i <= b; ++i) s[songs.idAt(i)] = true
        } else {
            var id = songs.idAt(row)
            s[id] = !s[id]
        }
        lastClicked = row
        selection = s
        selCount = selectedIds().length
    }

    ListView {
        id: list
        anchors.fill: parent
        model: songs
        clip: true
        reuseItems: true
        cacheBuffer: 800
        boundsBehavior: Flickable.StopAtBounds
        topMargin: 32
        bottomMargin: 132
        header: Column {
            width: list.width
            spacing: 16
            Item { width: 1; height: 8 }
            Row {
                x: 36
                spacing: 20
                MaterialShape {
                    width: 72; height: 72
                    shape: Style.shapeFor(page.title)
                    color: Style.c.tertiaryContainer
                    anchors.verticalCenter: parent.verticalCenter
                    Icon { anchors.centerIn: parent; name: page.icon; fill: true; size: 34; color: Style.c.onTertiaryContainer }
                    RotationAnimation on rotation { paused: running && !Frames.drawing; from: 0; to: 360; duration: 40000; loops: Animation.Infinite; running: Style.motion && page.visible }
                }
                Column {
                    anchors.verticalCenter: parent.verticalCenter
                    MText { text: page.title; role: "displaySmall"; font.weight: Font.Medium }
                    MText { text: Style.plural(songs.count, "song") + (songs.count ? " · " + Tools.formatLong(songs.totalDuration) : ""); role: "bodyLarge"; color: Style.c.onSurfaceVariant }
                }
            }
            Item {
                x: 36; width: parent.width - 72; height: 56
                visible: songs.count > 0 || page.filterText !== ""
                Row {
                    spacing: 8
                    anchors.verticalCenter: parent.verticalCenter
                    MButton { text: "Play"; icon: "play_arrow"; iconFill: true; size: "m"; onClicked: Player.playSongs(songs.ids(), 0, page.title) }
                    MButton { text: "Shuffle"; icon: "shuffle"; kind: "tonal"; size: "m"; onClicked: Player.playSongs(songs.ids(), 0, page.title, true) }
                    IconButton { icon: "more_horiz"; size: 56; kind: "outlined"; onClicked: { var p = mapToItem(null, 0, height); app.songMenu(songs.ids(), p.x, p.y, { title: page.title, context: page.title }) } }
                }
                Rectangle {
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.min(300, parent.width * 0.35); height: 48; radius: 24
                    color: Style.c.surfaceContainerHigh
                    Icon { id: fi; x: 14; anchors.verticalCenter: parent.verticalCenter; name: "filter_list"; size: 20; color: Style.c.onSurfaceVariant }
                    TextInput {
                        id: filter
                        anchors.left: fi.right; anchors.leftMargin: 10; anchors.right: parent.right; anchors.rightMargin: 14
                        anchors.verticalCenter: parent.verticalCenter
                        font.family: Style.font; font.pixelSize: 15
                        color: Style.c.onSurface
                        clip: true
                        selectByMouse: true
                        onTextChanged: page.filterText = text
                        MText { visible: !filter.text && !filter.activeFocus; text: "Filter"; role: "bodyLarge"; color: Style.c.onSurfaceVariant; anchors.verticalCenter: parent.verticalCenter }
                    }
                }
            }
            Flow {
                x: 36; width: parent.width - 72
                spacing: 8
                visible: page.sortable && songs.count > 1
                Repeater {
                    model: [{ k: "title", t: "Title" }, { k: "artist", t: "Artist" }, { k: "album", t: "Album" }, { k: "added", t: "Recently added" }, { k: "plays", t: "Most played" }, { k: "duration", t: "Length" }, { k: "year", t: "Year" }]
                    Chip { text: modelData.t; selected: Prefs.songsSort === modelData.k; onClicked: Prefs.songsSort = modelData.k }
                }
            }
            Item { width: 1; height: 4 }
        }
        delegate: SongRow {
            width: ListView.view.width - 32
            x: 16
            songId: model.songId
            title: model.title
            artist: model.artist
            album: model.album
            cover: model.cover
            duration: model.duration
            liked: model.liked
            path: model.path
            selected: page.selection[model.songId] === true
            dragIds: page.selCount > 0 && page.selection[model.songId] ? page.selectedIds() : [model.songId]
            onPlay: { page.clearSelection(); Player.playSongs(songs.ids(), index, page.title) }
            onSelect: (mods) => page.toggleSelect(index, mods)
            onMenu: (x, y) => app.songMenu(page.selCount > 0 && page.selection[model.songId] ? page.selectedIds() : [model.songId], x, y, { context: page.title })
        }

        LoadingIndicator { anchors.centerIn: parent; visible: songs.count === 0 && Library.scanning; size: 64; contained: true }
    }

    // several songs picked: a floating toolbar with what you can do with them
    Rectangle {
        visible: page.selCount > 0
        anchors.top: parent.top; anchors.topMargin: 16
        anchors.horizontalCenter: parent.horizontalCenter
        height: 56; radius: 28
        width: selRow.implicitWidth + 24
        color: Style.c.primaryContainer
        Row {
            id: selRow
            anchors.centerIn: parent
            spacing: 4
            IconButton { icon: "close"; tint: Style.c.onPrimaryContainer; onClicked: page.clearSelection() }
            MText { text: page.selCount + " selected"; role: "titleMedium"; color: Style.c.onPrimaryContainer; anchors.verticalCenter: parent.verticalCenter; rightPadding: 8 }
            IconButton { icon: "play_arrow"; iconFill: true; tint: Style.c.onPrimaryContainer; tip: "Play"; onClicked: { Player.playSongs(page.selectedIds(), 0, page.title); page.clearSelection() } }
            IconButton { icon: "playlist_add"; tint: Style.c.onPrimaryContainer; tip: "Add to playlist"; onClicked: { var p = mapToItem(null, 0, height); menu.show(app.playlistItems(page.selectedIds()), p.x, p.y, app.contentItem) } }
            IconButton { icon: "more_vert"; tint: Style.c.onPrimaryContainer; onClicked: { var p = mapToItem(null, 0, height); app.songMenu(page.selectedIds(), p.x, p.y, { context: page.title }) } }
        }
    }
    Loader {
        active: songs.count === 0 && page.filterText === "" && !Library.scanning
        width: Math.min(parent.width - 48, 480); x: (parent.width - width) / 2; y: (parent.height - height) / 2 + 60   // (centred by hand, at a set width: anchoring a Loader to its parent loops)
        sourceComponent: EmptyState {
            icon: page.icon
            title: page.source === "favorites" ? "No favorites yet" : "No songs here yet"
            text: page.emptyText
            buttonText: page.source === "all" ? "Add Music" : ""
            buttonIcon: "add"
            onAction: dialogs.addMusic()
        }
    }
}
