// Replay: your year (or a month) in music — minutes listened, top songs and top artists.
import QtQuick
import Strata.Core
import "../components"

Item {
    id: page
    property int year: new Date().getFullYear()
    property int month: 0
    readonly property var r: Library.revision >= 0 ? Library.replay(year, month) : ({})
    readonly property var months: ["Whole year", "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"]
    Flickable {
        anchors.fill: parent
        contentHeight: col.implicitHeight + 150
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        Column {
            id: col
            x: 36; y: 32
            width: parent.width - 72
            spacing: 24
            Row {
                spacing: 12
                MText { text: "Replay " + page.year; role: "displaySmall"; font.weight: Font.Medium; anchors.verticalCenter: parent.verticalCenter }
                IconButton { icon: "chevron_left"; onClicked: page.year--; anchors.verticalCenter: parent.verticalCenter }
                IconButton { icon: "chevron_right"; enabled: page.year < new Date().getFullYear(); onClicked: page.year++; anchors.verticalCenter: parent.verticalCenter }
            }
            Flow { width: parent.width; spacing: 8
                Repeater { model: page.months; Chip { text: modelData; selected: page.month === index; onClicked: page.month = index } } }
            // the big number, in a big shape
            Row {
                spacing: 24
                Item {
                    width: 220; height: 220
                    MaterialShape { anchors.fill: parent; shape: "sunny"; color: Style.c.primaryContainer
                        RotationAnimation on rotation { paused: running && !Frames.drawing; from: 0; to: 360; duration: 40000; loops: Animation.Infinite; running: Style.motion && page.visible } }
                    Column { anchors.centerIn: parent
                        MText { anchors.horizontalCenter: parent.horizontalCenter; text: (page.r.minutes || 0).toLocaleString(Qt.locale(), "f", 0); role: "displayMedium"; font.weight: Font.Bold; color: Style.c.onPrimaryContainer }
                        MText { anchors.horizontalCenter: parent.horizontalCenter; text: "minutes"; role: "titleMedium"; color: Style.c.onPrimaryContainer } }
                }
                Column {
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 12
                    Repeater {
                        model: [["play_arrow", (page.r.plays || 0) + " plays"], ["music_note", Style.plural(page.r.songs || 0, "different song")], ["artist", Style.plural((page.r.topArtists || []).length, "artist") + " in your top 10"]]
                        Row { spacing: 12
                            MaterialShape { width: 40; height: 40; shape: "cookie6"; color: Style.c.tertiaryContainer; Icon { anchors.centerIn: parent; name: modelData[0]; size: 20; color: Style.c.onTertiaryContainer } }
                            MText { text: modelData[1]; role: "titleLarge"; anchors.verticalCenter: parent.verticalCenter } }
                    }
                }
            }
            EmptyState { visible: (page.r.plays || 0) === 0; icon: "bar_chart"; title: "Nothing played yet"; text: "Play some music and your Replay fills up." }
            Column {
                width: parent.width
                visible: (page.r.topArtists || []).length > 0
                SectionTitle { text: "Top artists" }
                Flow {
                    width: parent.width; spacing: 20
                    Repeater {
                        model: page.r.topArtists || []
                        delegate: Column {
                            spacing: 6
                            Item { width: 130; height: 130
                                Cover { anchors.fill: parent; source: modelData.cover; shape: Style.playful[index % Style.playful.length]; placeholder: "artist" }
                                Rectangle { width: 36; height: 36; radius: 18; color: Style.c.primary; MText { anchors.centerIn: parent; text: index + 1; role: "titleMedium"; color: Style.c.onPrimary } } }
                            MText { width: 130; text: modelData.name; role: "titleSmall"; horizontalAlignment: Text.AlignHCenter }
                            MText { width: 130; text: modelData.count + " plays"; role: "bodySmall"; color: Style.c.onSurfaceVariant; horizontalAlignment: Text.AlignHCenter }
                            MouseArea { width: 130; height: 130; y: -170; cursorShape: Qt.PointingHandCursor; onClicked: app.openArtist(modelData.name) }
                        }
                    }
                }
            }
            Column {
                width: parent.width
                visible: (page.r.topSongs || []).length > 0
                SectionTitle { text: "Top songs"; action: "Play them"; onClicked: Player.playSongs(page.r.topSongs.map(function(s) { return s.id }), 0, "Replay " + page.year) }
                Repeater {
                    model: page.r.topSongs || []
                    delegate: SongRow {
                        width: parent.width
                        songId: modelData.id; title: modelData.title; artist: modelData.artist + " · " + modelData.count + " plays"; showAlbum: false
                        cover: modelData.cover; duration: modelData.duration; liked: modelData.liked; path: modelData.path
                        onPlay: Player.playSongs(page.r.topSongs.map(function(s) { return s.id }), index, "Replay " + page.year)
                        onMenu: (x, y) => app.songMenu([modelData.id], x, y, {})
                    }
                }
            }
        }
    }
}
