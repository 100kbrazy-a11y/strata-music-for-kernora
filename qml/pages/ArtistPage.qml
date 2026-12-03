// One artist: their picture in a big turning shape, top songs, albums, and songs they're featured on.
import QtQuick
import Strata.Core
import "../components"

Item {
    id: page
    property string artistName
    property var info: Library.revision >= 0 ? Library.artistInfo(artistName) : ({})
    property string pic: ""
    readonly property var cs: Theme.schemeFromImage(pic !== "" ? pic : (info.cover || ""), Theme.dark)
    Component.onCompleted: Online.artistPicture(artistName, function(p) { page.pic = p })

    Flickable {
        id: flick
        anchors.fill: parent
        contentHeight: col.implicitHeight + 140
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        Column {
            id: col
            width: parent.width
            spacing: 24
            Rectangle {
                x: 16; y: 16
                width: parent.width - 32
                height: 380
                radius: 28
                color: page.cs.surfaceContainerHigh
                clip: true
                ShapesBackground { anchors.fill: parent; palette: [page.cs.primaryContainer, page.cs.tertiaryContainer, page.cs.secondaryContainer]; strength: 0.75; count: 6; seed: page.artistName.length + 2 }
                Item { width: 1; height: 16 }
                Row {
                    x: 40
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 36
                    Cover {
                        width: 260; height: 260
                        source: page.pic !== "" ? page.pic : (page.info.cover || "")
                        shape: Style.shapeFor(page.artistName)
                        placeholder: "artist"
                        tint: page.cs.primaryContainer; onTint: page.cs.onPrimaryContainer
                        anchors.verticalCenter: parent.verticalCenter
                        RotationAnimation on rotation { paused: running && !Frames.drawing; from: 0; to: 360; duration: 50000; loops: Animation.Infinite; running: Style.motion && page.visible }
                    }
                    Column {
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: 10
                        width: page.width - 420
                        MText { text: "ARTIST"; role: "labelLarge"; color: page.cs.primary; font.letterSpacing: 1.4 }
                        MText { width: parent.width; text: page.artistName; role: page.artistName.length > 20 ? "displaySmall" : "displayLarge"; font.weight: Font.Medium; color: page.cs.onSurface; wrapMode: Text.Wrap; maximumLineCount: 2 }
                        MText { text: Style.plural(page.info.count || 0, "song") + "  ·  " + Style.plural((page.info.albums || []).length, "album"); role: "bodyLarge"; color: page.cs.onSurfaceVariant }
                        Item { width: 1; height: 8 }
                        Row {
                            spacing: 8
                            MButton { text: "Play"; icon: "play_arrow"; iconFill: true; size: "m"; accent: page.cs.primary; onAccent: page.cs.onPrimary; onClicked: Player.playSongs(page.info.ids, 0, page.artistName) }
                            MButton { text: "Shuffle"; icon: "shuffle"; kind: "tonal"; size: "m"; container: page.cs.secondaryContainer; onContainer: page.cs.onSecondaryContainer; onClicked: Player.playSongs(page.info.ids, 0, page.artistName, true) }
                            IconButton { icon: "more_horiz"; size: 56; kind: "outlined"; tint: page.cs.onSurfaceVariant; tip: "More"
                                onClicked: { var p = mapToItem(null, 0, height); app.songMenu(page.info.ids, p.x, p.y, { title: page.artistName, context: page.artistName, inArtist: true }) } }
                            MButton { visible: YouTube.available; text: "More on YouTube Music"; icon: "travel_explore"; kind: "outlined"; size: "m"; onClicked: app.go("youtube", { initialQuery: page.artistName, initialType: "artist" }) }
                        }
                    }
                }
            }
            Column {
                x: 36; width: parent.width - 72
                spacing: 4
                visible: (page.info.top || []).length > 0
                SectionTitle { text: "Top songs" }
                Repeater {
                    model: (page.info.top || []).slice(0, 5)
                    delegate: SongRow {
                        width: parent.width
                        property var s: Library.get(modelData)
                        songId: modelData; title: s.title || ""; artist: s.artist || ""; album: s.album || ""; cover: s.cover || ""; duration: s.duration || 0; liked: s.liked === true; path: s.path || ""
                        onPlay: Player.playSongs(page.info.top, index, page.artistName)
                        onMenu: (x, y) => app.songMenu([modelData], x, y, { context: page.artistName, inArtist: true })
                    }
                }
            }
            Column {
                x: 36; width: parent.width - 72
                spacing: 8
                visible: (page.info.albums || []).length > 0
                SectionTitle { text: "Albums" }
                ListView {
                    width: parent.width; height: 250
                    orientation: ListView.Horizontal
                    spacing: 20
                    clip: true
                    model: page.info.albums || []
                    delegate: AlbumCard {
                        width: 180
                        title: modelData.title
                        subtitle: (modelData.year ? modelData.year + " · " : "") + Style.plural(modelData.count, "song")
                        cover: modelData.cover
                        hoverShape: Style.shapeFor(modelData.title)
                        onClicked: app.openAlbum(modelData.key)
                        onPlay: Player.playSongs(Library.idsOf("album:" + modelData.key), 0, modelData.title)
                        onMenu: (x, y) => app.songMenu(Library.idsOf("album:" + modelData.key), x, y, { title: modelData.title, inAlbum: true })
                    }
                }
            }
            Column {
                x: 36; width: parent.width - 72
                visible: (page.info.featured || []).length > 0
                SectionTitle { text: "Featured on" }
                Repeater {
                    model: (page.info.featured || []).slice(0, 12)
                    delegate: SongRow {
                        width: parent.width
                        property var s: Library.get(modelData)
                        songId: modelData; title: s.title || ""; artist: s.artist || ""; album: s.album || ""; cover: s.cover || ""; duration: s.duration || 0; liked: s.liked === true; path: s.path || ""
                        onPlay: Player.playSongs(page.info.featured, index, page.artistName)
                        onMenu: (x, y) => app.songMenu([modelData], x, y, {})
                    }
                }
            }
        }
    }
    IconButton { x: 28; y: 28; icon: "arrow_back"; kind: "tonal"; size: 44; visible: app.pageDepth > 1; onClicked: app.back() }
}
