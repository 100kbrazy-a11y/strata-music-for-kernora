// One playlist (or smart playlist): its cover collage, name and description, then the songs (drag to reorder).
import QtQuick
import Strata.Core
import "../components"

Item {
    id: page
    property string playlistId
    property var info: Library.revision >= 0 && Library.playlists ? Library.playlistInfo(playlistId) : ({})
    readonly property bool smart: info.smart === true
    SongList { id: songs; source: (page.smart ? "smart:" : "playlist:") + page.playlistId }

    function more(x, y) {
        var top = [{ icon: "devices", text: "Play on", items: app.playOnItems(songs.ids(), { context: page.info.name }, false) },
                   { icon: "shuffle", text: "Shuffle on", items: app.playOnItems(songs.ids(), { context: page.info.name }, true) }, { separator: true }]
        var items = page.smart ? [
            { icon: "edit", text: "Edit Rules…", run: function() { dialogs.smartPlaylist(page.info) } },
            { icon: "package_2", text: "Share as Music Pack…", run: function() { Tools.exportPack(songs.ids(), page.info.name, true) } },
            { separator: true },
            { icon: "delete", text: "Delete Smart Playlist", destructive: true, run: function() { Library.deleteSmartPlaylist(page.playlistId); app.go("playlists") } }
        ] : [
            { icon: "edit", text: "Rename…", run: function() { dialogs.renamePlaylist(page.info) } },
            { icon: "subject", text: "Edit Description…", run: function() { dialogs.describePlaylist(page.info) } },
            { icon: "content_copy", text: "Duplicate", run: function() { var id = Library.duplicatePlaylist(page.playlistId); app.openPlaylist(id) } },
            { icon: "upload", text: "Export as .m3u", run: function() { var p = Library.exportM3u(page.playlistId); if (p) { app.toast("Saved to Downloads"); Tools.showInFiles(p) } } },
            { icon: "package_2", text: "Share as Music Pack…", run: function() { Tools.exportPack(songs.ids(), page.info.name, true) } },
            { separator: true },
            { icon: "delete", text: "Delete Playlist", destructive: true, run: function() { dialogs.confirm("Delete “" + page.info.name + "”?", "The songs stay in your library.", "Delete", function() { Library.deletePlaylist(page.playlistId); app.go("playlists") }) } }
        ]
        menu.show(top.concat(items), x, y, app.contentItem)
    }

    ListView {
        id: list
        anchors.fill: parent
        model: songs
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        bottomMargin: 132
        property int dragFrom: -1
        property int dragTo: -1
        header: Item {
            width: list.width
            height: hero.height + 40
            Row {
                id: hero
                x: 40; y: 40
                spacing: 32
                Item {
                    width: 220; height: 220
                    MaterialShape {
                        anchors.fill: parent
                        shape: Style.shapeFor(page.info.name || "x")
                        color: page.smart ? Style.c.tertiaryContainer : Style.c.primaryContainer
                        RotationAnimation on rotation { paused: running && !Frames.drawing; from: 0; to: 360; duration: 45000; loops: Animation.Infinite; running: Style.motion && page.visible }
                    }
                    Grid {
                        visible: (page.info.covers || []).length >= 4
                        anchors.centerIn: parent
                        columns: 2; spacing: 6
                        Repeater { model: (page.info.covers || []).slice(0, 4); Cover { width: 70; height: 70; source: modelData; shape: index % 3 === 0 ? "cookie9" : "squircle" } }
                    }
                    Cover { visible: (page.info.covers || []).length > 0 && (page.info.covers || []).length < 4; anchors.centerIn: parent; width: 150; height: 150; source: (page.info.covers || [])[0] || ""; shape: "squircle" }
                    Icon { visible: (page.info.covers || []).length === 0; anchors.centerIn: parent; name: page.smart ? "wand_stars" : "queue_music"; fill: true; size: 72; color: page.smart ? Style.c.onTertiaryContainer : Style.c.onPrimaryContainer }
                }
                Column {
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 8
                    width: list.width - 340
                    MText { text: page.smart ? "SMART PLAYLIST" : "PLAYLIST"; role: "labelLarge"; color: Style.c.primary; font.letterSpacing: 1.4 }
                    MText { width: parent.width; text: page.info.name || ""; role: "displayMedium"; font.weight: Font.Medium; wrapMode: Text.Wrap; maximumLineCount: 2 }
                    MText { visible: !!page.info.description; width: parent.width; text: page.info.description || ""; role: "bodyLarge"; color: Style.c.onSurfaceVariant; wrapMode: Text.Wrap; maximumLineCount: 3 }
                    MText { text: Style.plural(songs.count, "song") + (songs.count ? " · " + Tools.formatLong(songs.totalDuration) : ""); role: "bodyLarge"; color: Style.c.onSurfaceVariant }
                    Item { width: 1; height: 8 }
                    Row {
                        spacing: 8
                        MButton { text: "Play"; icon: "play_arrow"; iconFill: true; size: "m"; enabled: songs.count > 0; onClicked: Player.playSongs(songs.ids(), 0, page.info.name) }
                        MButton { text: "Shuffle"; icon: "shuffle"; kind: "tonal"; size: "m"; enabled: songs.count > 0; onClicked: Player.playSongs(songs.ids(), 0, page.info.name, true) }
                        IconButton { icon: "more_horiz"; size: 56; kind: "outlined"; onClicked: { var p = mapToItem(null, 0, height); page.more(p.x, p.y) } }
                    }
                }
            }
        }
        delegate: Item {
            width: ListView.view.width
            height: row.height
            Rectangle { visible: list.dragTo === index && list.dragFrom !== index; width: parent.width - 48; x: 24; height: 3; radius: 2; color: Style.c.primary; y: list.dragTo > list.dragFrom ? parent.height - 2 : -1 }
            SongRow {
                id: row
                width: parent.width - 32 - (page.smart ? 0 : 36)
                x: 16
                songId: model.songId
                title: model.title
                artist: model.artist
                album: model.album
                cover: model.cover
                duration: model.duration
                liked: model.liked
                path: model.path
                onPlay: Player.playSongs(songs.ids(), index, page.info.name)
                onMenu: (x, y) => app.songMenu([model.songId], x, y, page.smart ? { context: page.info.name } : { context: page.info.name, playlistId: page.playlistId, positions: [index] })
            }
            Item {
                visible: !page.smart
                anchors.right: parent.right; anchors.rightMargin: 20
                anchors.verticalCenter: parent.verticalCenter
                width: 32; height: 40
                Icon { anchors.centerIn: parent; name: "drag_indicator"; size: 20; color: Style.c.onSurfaceVariant }
                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.SizeVerCursor
                    preventStealing: true
                    onPressed: { list.dragFrom = index; list.dragTo = index }
                    onPositionChanged: (m) => { var p = mapToItem(list.contentItem, m.x, m.y); var i = list.indexAt(40, p.y); if (i >= 0) list.dragTo = i }
                    onReleased: { if (list.dragTo >= 0 && list.dragTo !== list.dragFrom) Library.movePlaylistItem(page.playlistId, list.dragFrom, list.dragTo); list.dragFrom = -1; list.dragTo = -1 }
                }
            }
        }

    }
    IconButton { x: 28; y: 28; icon: "arrow_back"; kind: "tonal"; size: 44; visible: app.pageDepth > 1; onClicked: app.back() }
    Loader {
        active: songs.count === 0
        anchors.centerIn: parent; anchors.verticalCenterOffset: 120
        sourceComponent: EmptyState {
            icon: page.smart ? "wand_stars" : "playlist_add"
            shape: "clover4"
            title: page.smart ? "No songs match yet" : "This playlist is empty"
            text: page.smart ? "Songs appear here by themselves when they match the rules." : "Right-click songs and choose Add to Playlist, or drag them onto the playlist in the sidebar."
        }
    }
}
