// One album: a big cover with its own colours and drifting shapes behind it, then the songs.
import QtQuick
import Strata.Core
import "../components"

Item {
    id: page
    property string albumKey
    property var info: Library.revision >= 0 ? Library.albumInfo(albumKey) : ({})
    readonly property var cs: Theme.schemeFromImage(info.cover || "", Theme.dark)
    readonly property bool isPlaying: Player.hasSong && Player.current.albumKey === albumKey
    SongList { id: songs; source: "album:" + page.albumKey }

    ListView {
        id: list
        anchors.fill: parent
        model: songs
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        bottomMargin: 132
        header: Item {
            width: list.width
            height: hero.height + 24
            Rectangle {
                id: hero
                x: 16; y: 16
                width: parent.width - 32
                height: Math.max(360, heroRow.implicitHeight + 64)
                radius: 28
                color: page.cs.surfaceContainerHigh
                clip: true
                ShapesBackground { anchors.fill: parent; palette: [page.cs.primaryContainer, page.cs.tertiaryContainer, page.cs.secondaryContainer]; strength: 0.7; count: 5; seed: page.albumKey.length }
                Row {
                    id: heroRow
                    x: 32
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 32
                    Cover {
                        id: big
                        width: Math.min(280, hero.width * 0.32); height: width
                        source: page.info.cover || ""
                        shape: page.isPlaying && Player.playing ? "cookie12" : "squircle"
                        placeholder: "album"
                        tint: page.cs.primaryContainer; onTint: page.cs.onPrimaryContainer
                        anchors.verticalCenter: parent.verticalCenter
                        RotationAnimation on rotation { paused: running && !Frames.drawing; from: 0; to: 360; duration: 30000; loops: Animation.Infinite; running: page.isPlaying && Player.playing && Style.motion }
                    }
                    Column {
                        anchors.verticalCenter: parent.verticalCenter
                        width: hero.width - big.width - 96
                        spacing: 8
                        MText { text: "ALBUM"; role: "labelLarge"; color: page.cs.primary; font.letterSpacing: 1.4 }
                        MText { width: parent.width; text: page.info.title || ""; role: page.info.title && page.info.title.length > 24 ? "headlineLarge" : "displayMedium"; font.weight: Font.Medium; color: page.cs.onSurface; wrapMode: Text.Wrap; maximumLineCount: 2; elide: Text.ElideRight }
                        MText {
                            text: page.info.artist || ""; role: "titleLarge"; color: page.cs.primary
                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: app.openArtist(page.info.artist) }
                        }
                        MText { text: [page.info.genre, page.info.year, Style.plural(page.info.count || 0, "song"), Tools.formatLong(page.info.duration || 0)].filter(function(x) { return !!x }).join("  ·  "); role: "bodyLarge"; color: page.cs.onSurfaceVariant }
                        Item { width: 1; height: 12 }
                        Row {
                            spacing: 8
                            MButton { text: "Play"; icon: "play_arrow"; iconFill: true; size: "m"; accent: page.cs.primary; onAccent: page.cs.onPrimary; onClicked: Player.playSongs(songs.ids(), 0, page.info.title) }
                            MButton { text: "Shuffle"; icon: "shuffle"; kind: "tonal"; size: "m"; container: page.cs.secondaryContainer; onContainer: page.cs.onSecondaryContainer; onClicked: Player.playSongs(songs.ids(), 0, page.info.title, true) }
                            IconButton { icon: "more_horiz"; size: 56; kind: "outlined"; tint: page.cs.onSurfaceVariant; onClicked: { var p = mapToItem(null, 0, height); app.songMenu(songs.ids(), p.x, p.y, { title: page.info.title, context: page.info.title, inAlbum: true }) } }
                        }
                    }
                }
            }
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
            number: model.track > 0 ? model.track : index + 1
            showAlbum: false
            onPlay: Player.playSongs(songs.ids(), index, page.info.title)
            onMenu: (x, y) => app.songMenu([model.songId], x, y, { context: page.info.title, inAlbum: true })
        }
    }
    IconButton { x: 28; y: 28; icon: "arrow_back"; kind: "tonal"; size: 44; visible: app.pageDepth > 1; onClicked: app.back() }
}
