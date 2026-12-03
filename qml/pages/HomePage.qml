// Home: a greeting with your covers in big turning shapes, quick ways in, what you played lately, your top artists,
// new additions and mixes made from your library.
import QtQuick
import Strata.Core
import "../components"

Item {
    id: page
    readonly property int rev: Library.revision
    readonly property var recentPlayed: {
        rev
        var seen = {}, out = []
        var h = Library.history(300)
        for (var i = 0; i < h.length && out.length < 12; ++i) {
            var k = h[i].albumKey
            if (seen[k]) continue
            seen[k] = true
            out.push(h[i])
        }
        return out
    }
    AlbumList { id: newAlbums; sort: "added" }
    ArtistList { id: topArtists; sort: "plays" }
    readonly property var genres: { rev; return Library.genres().slice(0, 8) }
    readonly property var heroCovers: {
        var c = []
        for (var i = 0; i < recentPlayed.length && c.length < 3; ++i) if (recentPlayed[i].cover) c.push(recentPlayed[i].cover)
        for (var j = 0; j < newAlbums.count && c.length < 3; ++j) { var a = newAlbums.get(j); if (a.cover && c.indexOf(a.cover) < 0) c.push(a.cover) }
        return c
    }
    function greeting() {
        var h = new Date().getHours()
        return h < 5 ? "Up late?" : h < 12 ? "Good morning" : h < 18 ? "Good afternoon" : "Good evening"
    }

    Flickable {
        anchors.fill: parent
        contentHeight: col.implicitHeight + 150
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        visible: Library.songCount > 0
        Column {
            id: col
            width: parent.width
            spacing: 28
            Item {
                width: parent.width; height: 300
                Column {
                    x: 40
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 12
                    width: parent.width * 0.5
                    MText { text: page.greeting(); role: "displayLarge"; font.weight: Font.Medium; width: parent.width; wrapMode: Text.Wrap }
                    MText { text: Style.plural(Library.songCount, "song") + " · " + Style.plural(Library.albumCount, "album") + " · " + Style.plural(Library.artistCount, "artist"); role: "titleMedium"; color: Style.c.onSurfaceVariant }
                    Item { width: 1; height: 8 }
                    Flow {
                        width: parent.width + 200
                        spacing: 8
                        MButton { text: "Shuffle everything"; icon: "shuffle"; size: "m"; onClicked: Player.playSongs(Library.idsOf("all"), 0, "Your library", true) }
                        MButton { text: "Favorites"; icon: "favorite"; kind: "tonal"; size: "m"; onClicked: app.go("favorites") }
                        MButton { text: "Replay"; icon: "bar_chart"; kind: "tonal"; size: "m"; onClicked: app.go("replay") }
                    }
                }
                // three covers in playful shapes, slowly turning
                Item {
                    anchors.right: parent.right
                    anchors.rightMargin: 40
                    anchors.verticalCenter: parent.verticalCenter
                    width: 360; height: 280
                    visible: page.width > 900
                    Repeater {
                        model: 3
                        Cover {
                            readonly property var spots: [[150, 10, 200, "cookie9"], [10, 120, 150, "clover4"], [250, 170, 110, "sunny"]]
                            x: spots[index][0]; y: spots[index][1]
                            width: spots[index][2]; height: width
                            shape: spots[index][3]
                            source: page.heroCovers[index] || ""
                            tint: [Style.c.primaryContainer, Style.c.tertiaryContainer, Style.c.secondaryContainer][index]
                            onTint: [Style.c.onPrimaryContainer, Style.c.onTertiaryContainer, Style.c.onSecondaryContainer][index]
                            RotationAnimation on rotation { paused: running && !Frames.drawing; from: index * 40; to: index * 40 + (index === 1 ? -360 : 360); duration: 40000 + index * 9000; loops: Animation.Infinite; running: Style.motion && page.visible }
                            SequentialAnimation on y {
                                running: Style.motion && page.visible; loops: Animation.Infinite
                                NumberAnimation { to: spots[index][1] - 10; duration: 3000 + index * 700; easing.type: Easing.InOutSine }
                                NumberAnimation { to: spots[index][1] + 6; duration: 3000 + index * 700; easing.type: Easing.InOutSine }
                            }
                        }
                    }
                }
            }

            Shelf {
                title: "Jump back in"
                visible: page.recentPlayed.length > 0
                model: page.recentPlayed
                delegate: AlbumCard {
                    width: 180
                    title: modelData.album
                    subtitle: modelData.artist
                    cover: modelData.cover
                    hoverShape: Style.shapeFor(modelData.album)
                    onClicked: app.openAlbum(modelData.albumKey)
                    onPlay: Player.playSongs(Library.idsOf("album:" + modelData.albumKey), 0, modelData.album)
                    onMenu: (x, y) => app.songMenu(Library.idsOf("album:" + modelData.albumKey), x, y, { inAlbum: true })
                }
            }
            Shelf {
                title: "Your top artists"
                action: "See all"
                onActionClicked: app.go("artists")
                model: topArtists
                count: Math.min(12, topArtists.count)
                delegate: Item {
                    width: 160; height: 220
                    visible: index < 12
                    property string pic: ""
                    Component.onCompleted: Online.artistPicture(model.name, function(p) { pic = p })
                    AlbumCard {
                        width: 160
                        round: true
                        hoverShape: Style.shapeFor(model.name)
                        title: model.name
                        subtitle: Style.plural(model.songCount, "song")
                        cover: pic !== "" ? pic : model.cover
                        onClicked: app.openArtist(model.name)
                        onPlay: Player.playSongs(Library.idsOf("artist:" + model.name), 0, model.name, true)
                    }
                }
            }
            Shelf {
                title: "Recently added"
                action: "See all"
                onActionClicked: app.go("recent")
                model: newAlbums
                count: Math.min(14, newAlbums.count)
                delegate: AlbumCard {
                    width: 180
                    visible: index < 14
                    title: model.title
                    subtitle: model.artist
                    cover: model.cover
                    hoverShape: Style.shapeFor(model.title)
                    onClicked: app.openAlbum(model.albumKey)
                    onPlay: Player.playSongs(Library.idsOf("album:" + model.albumKey), 0, model.title)
                }
            }
            Column {
                x: 40; width: parent.width - 80
                spacing: 12
                visible: page.genres.length > 0
                SectionTitle { text: "Mixes for you" }
                Flow {
                    width: parent.width
                    spacing: 16
                    Repeater {
                        model: ["__rediscover"].concat(page.genres)
                        delegate: Rectangle {
                            readonly property bool special: modelData === "__rediscover"
                            readonly property string name: special ? "Rediscover" : modelData
                            readonly property var tones: [[Style.c.primaryContainer, Style.c.onPrimaryContainer], [Style.c.tertiaryContainer, Style.c.onTertiaryContainer], [Style.c.secondaryContainer, Style.c.onSecondaryContainer]]
                            width: 220; height: 120
                            radius: mm.containsMouse ? 40 : 28
                            Behavior on radius { enabled: Style.motion; SpringAnimation { spring: Style.springSpatial.s; damping: Style.springSpatial.d; epsilon: 0.2 } }
                            color: tones[index % 3][0]
                            clip: true
                            MaterialShape {
                                width: 130; height: 130
                                x: parent.width - 80; y: -20
                                shape: Style.shapeFor(parent.name)
                                color: Style.alpha(parent.tones[index % 3][1], 0.14)
                                rotation: mm.containsMouse ? 45 : 0
                                Behavior on rotation { enabled: Style.motion; SpringAnimation { spring: Style.springSlow.s; damping: Style.springSlow.d; epsilon: 0.2 } }
                            }
                            Column {
                                x: 20; anchors.bottom: parent.bottom; anchors.bottomMargin: 18
                                MText { text: parent.parent.name; role: "titleLarge"; font.weight: Font.Medium; color: parent.parent.tones[index % 3][1]; width: 180 }
                                MText { text: parent.parent.special ? "Songs you haven't played in a while" : "Mix"; role: "bodySmall"; color: parent.parent.tones[index % 3][1]; opacity: 0.8 }
                            }
                            MouseArea {
                                id: mm
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    if (parent.special) {
                                        var all = Library.idsOf("all"), old = []
                                        var cutoff = Date.now() / 1000 - 30 * 86400
                                        for (var i = 0; i < all.length; ++i) { var s = Library.get(all[i]); if (s.lastPlayed < cutoff) old.push(all[i]) }
                                        Player.playSongs(old.length ? old : all, 0, "Rediscover", true)
                                    } else Player.playSongs(Library.idsOf("genre:" + modelData), 0, modelData + " Mix", true)
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    EmptyState {
        visible: Library.songCount === 0 && !Library.scanning
        anchors.centerIn: parent
        icon: "library_music"
        shape: "sunny"
        title: "Welcome to Strata Music"
        text: "Add a folder of music, drop songs on this window, or find something on YouTube Music."
        buttonText: "Add Music"
        buttonIcon: "add"
        onAction: dialogs.addMusic()
    }
    LoadingIndicator { anchors.centerIn: parent; visible: Library.songCount === 0 && Library.scanning; size: 72; contained: true }
}
