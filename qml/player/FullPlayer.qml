// The full-screen player. It grows out of the media bar and takes its colours from the cover, with big shapes drifting
// behind. Three pages slide sideways (Lyrics, Now Playing, Artist): use the pill at the top, the arrow keys, or swipe
// with two fingers.
import QtQuick
import Strata.Core
import "../components"
import ".."

Item {
    id: root
    property bool shown: false
    property string page: Prefs.startPage
    readonly property var pageList: ["lyrics", "now", "artist"]
    readonly property int pageIndex: Math.max(0, pageList.indexOf(page))
    readonly property var cs: Theme.cover
    property bool queueShown: false
    property real reveal: shown ? 1 : 0
    signal closeRequested()

    visible: reveal > 0.001

    // underneath everything in the player: catches the clicks, scrolling and hovering that its controls don't use,
    // so nothing reaches the songs and pages behind it
    MouseArea {
        anchors.fill: parent; z: -1
        enabled: root.visible
        hoverEnabled: true; acceptedButtons: Qt.AllButtons; preventStealing: true
        onWheel: (w) => w.accepted = true
    }
    enabled: shown
    Behavior on reveal { NumberAnimation { duration: Style.ms(520); easing.type: Easing.BezierSpline; easing.bezierCurve: Style.easeOut } }
    onShownChanged: { if (shown) { page = Prefs.startPage; forceActiveFocus() } }
    // the page you've landed on, once the slide has finished: heavy work (the visualizer's audio analysis, the artist's
    // info) starts and stops on this, never at the start of a swipe, so the slide itself has the whole frame to itself
    property string settledPage: page
    onPageChanged: settleTimer.restart()
    Timer { id: settleTimer; interval: Style.motion ? 420 : 0; onTriggered: root.settledPage = root.page }
    // the visualizer runs on every page of the player (Lyrics, Now Playing, Artist), so swiping never starts or stops it
    Binding { target: Player; property: "spectrumActive"; value: root.shown && Prefs.showVisualizer }

    Keys.onLeftPressed: page = pageList[Math.max(0, pageIndex - 1)]
    Keys.onRightPressed: page = pageList[Math.min(pageList.length - 1, pageIndex + 1)]

    // growing out of the bottom: a rounded rectangle that opens up to fill the window
    Item {
        id: frame
        anchors.fill: parent
        opacity: Math.min(1, root.reveal * 1.6)
        transform: [
            Scale { origin.x: frame.width / 2; origin.y: frame.height; xScale: 0.9 + 0.1 * root.reveal; yScale: 0.6 + 0.4 * root.reveal },
            Translate { y: (1 - root.reveal) * 80 }
        ]
        Rectangle {
            id: bg
            anchors.fill: parent
            radius: 32 * (1 - root.reveal)
            color: root.cs.surface
            clip: true
            Behavior on color { ColorAnimation { duration: Style.ms(900); easing.type: Easing.BezierSpline; easing.bezierCurve: Style.easeInOut } }
            ShapesBackground {
                anchors.fill: parent
                palette: [root.cs.primaryContainer, root.cs.tertiaryContainer, root.cs.secondaryContainer, root.cs.primary, root.cs.tertiary]
                strength: 0.5
                count: 8
                scaleBy: Math.max(1, parent.width / 1100)
                seed: Player.currentId.length > 3 ? Player.currentId.charCodeAt(0) % 7 : 1
                running: root.shown && Style.motion
            }
            // dim the shapes so text stays easy to read
            Rectangle { anchors.fill: parent; gradient: Gradient {
                GradientStop { position: 0; color: Style.alpha(root.cs.surface, 0.35) }
                GradientStop { position: 0.6; color: Style.alpha(root.cs.surface, 0.55) }
                GradientStop { position: 1; color: Style.alpha(root.cs.surface, 0.8) } } }
            Season { anchors.fill: parent }
            Visualizer {
                // fades with the page instead of popping; fully hidden (and not painting) anywhere else
                property real show: Prefs.showVisualizer && root.shown ? 1 : 0
                Behavior on show { NumberAnimation { duration: Style.medium; easing.type: Easing.BezierSpline; easing.bezierCurve: Style.easeInOut } }
                visible: show > 0.01
                anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
                anchors.leftMargin: 24; anchors.rightMargin: 24
                height: parent.height * Prefs.vizHeight
                cs: root.cs
                opacity: 0.55 * show
            }
        }

        // ---------------------------------------------------------------- top bar
        Item {
            id: topBar
            width: parent.width
            height: 80
            z: 5
            IconButton { x: 20; anchors.verticalCenter: parent.verticalCenter; icon: "keyboard_arrow_down"; kind: "tonal"; size: 48; tip: "Close (Esc)"; onClicked: root.closeRequested() }
            ButtonGroup {
                anchors.centerIn: parent
                options: [{ text: "Lyrics", icon: "lyrics", value: "lyrics" }, { text: "Now Playing", icon: "music_note", value: "now" }, { text: "Artist", icon: "artist", value: "artist" }]
                value: root.page
                cs: root.cs
                onPicked: (v) => root.page = v
            }
            Row {
                anchors.right: parent.right; anchors.rightMargin: 20; anchors.verticalCenter: parent.verticalCenter
                spacing: 4
                IconButton { icon: "more_vert"; size: 48; tint: root.cs.onSurfaceVariant; onClicked: { var p = mapToItem(null, 0, height); root.moreMenu(p.x - 220, p.y) } }
                IconButton { icon: "queue_music"; size: 48; toggle: true; selected: root.queueShown; tint: root.cs.onSurfaceVariant; selectedTint: root.cs.primary; tip: "Up Next"; onClicked: root.queueShown = !root.queueShown }
            }
        }

        // ---------------------------------------------------------------- the three pages, side by side
        Item {
            id: pagesArea
            anchors.top: topBar.bottom
            anchors.bottom: parent.bottom
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.rightMargin: root.queueShown ? queue.width + 24 : 0
            Behavior on anchors.rightMargin { NumberAnimation { duration: Style.medium; easing.type: Easing.BezierSpline; easing.bezierCurve: Style.easeOut } }
            clip: true
            property real dragOffset: 0
            Row {
                id: strip
                x: -root.pageIndex * pagesArea.width + pagesArea.dragOffset
                Behavior on x { enabled: pagesArea.dragOffset === 0; SpringAnimation { spring: Style.springSpatial.s; damping: Style.springSpatial.d; epsilon: 0.5 } }
                Item {   // ---- lyrics
                    width: pagesArea.width; height: pagesArea.height
                    Row {
                        anchors.fill: parent
                        anchors.leftMargin: 48; anchors.rightMargin: 48
                        spacing: 48
                        Column {
                            visible: pagesArea.width > 1000
                            width: 300
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: 16
                            Cover { width: 300; height: 300; source: Player.current.cover || ""; shape: Prefs.coverShape; tint: root.cs.primaryContainer; onTint: root.cs.onPrimaryContainer
                                RotationAnimation on rotation { paused: running && !Frames.drawing; from: 0; to: 360; duration: 30000; loops: Animation.Infinite; running: Player.playing && Prefs.spinCover && Style.motion && root.shown && root.page === "lyrics" } }
                            MText { width: parent.width; text: Player.current.title || ""; role: "headlineSmall"; color: root.cs.onSurface; wrapMode: Text.Wrap; maximumLineCount: 2 }
                            MText { width: parent.width; text: Player.current.artist || ""; role: "titleMedium"; color: root.cs.primary }
                            MiniControls { cs: root.cs }
                        }
                        LyricsView {
                            width: parent.width - (pagesArea.width > 1000 ? 348 : 0)
                            height: parent.height - 24
                            cs: root.cs
                        }
                    }
                }
                Item {   // ---- now playing
                    width: pagesArea.width; height: pagesArea.height
                    NowPlaying { anchors.fill: parent; cs: root.cs; active: root.shown && root.page === "now" }
                }
                Item {   // ---- artist
                    width: pagesArea.width; height: pagesArea.height
                    ArtistPane { anchors.fill: parent; cs: root.cs; active: root.shown && root.page === "artist"; settled: root.shown && root.settledPage === "artist" }
                }
            }
            // two-finger sideways swipes (and Shift + wheel) move between pages; the page follows the fingers
            WheelHandler {
                id: wheel
                acceptedDevices: PointerDevice.TouchPad | PointerDevice.Mouse
                orientation: Qt.Horizontal
                property real acc: 0
                onWheel: (e) => {
                    var dx = e.angleDelta.x !== 0 ? e.angleDelta.x : (e.modifiers & Qt.ShiftModifier ? e.angleDelta.y : 0)
                    if (dx === 0) return
                    acc += dx
                    pagesArea.dragOffset = Math.max(-pagesArea.width * 0.6, Math.min(pagesArea.width * 0.6, acc * 0.6))
                    // rubber band at the ends
                    if ((root.pageIndex === 0 && pagesArea.dragOffset > 0) || (root.pageIndex === 2 && pagesArea.dragOffset < 0)) pagesArea.dragOffset *= 0.35
                    settle.restart()
                }
            }
            Timer {
                id: settle
                interval: 140
                onTriggered: {
                    var off = pagesArea.dragOffset
                    pagesArea.dragOffset = 0
                    wheel.acc = 0
                    if (off < -pagesArea.width * 0.18 && root.pageIndex < 2) root.page = root.pageList[root.pageIndex + 1]
                    else if (off > pagesArea.width * 0.18 && root.pageIndex > 0) root.page = root.pageList[root.pageIndex - 1]
                }
            }
        }

        QueueSheet {
            id: queue
            dark: true
            open: root.queueShown
            width: 380
            y: topBar.height
            height: parent.height - topBar.height - 24
            x: open ? parent.width - width - 20 : parent.width + 20
            onCloseRequested: root.queueShown = false
        }
    }

    function moreMenu(x, y) {
        var s = Player.current
        var items = [
            { icon: "remove", text: "Lyrics earlier (0.25 s)", trailing: Lyrics.offset !== 0 ? (Lyrics.offset > 0 ? "+" : "") + Lyrics.offset.toFixed(2) + " s" : "", run: function() { Lyrics.nudge(0.25) } },
            { icon: "add", text: "Lyrics later (0.25 s)", run: function() { Lyrics.nudge(-0.25) } },
            { icon: "manage_search", text: "Wrong lyrics?", run: function() { dialogs.lyricsSearch() } },
            { icon: "upload", text: "Use my own .lrc file…", run: function() { dialogs.importLrc() } },
            { icon: "visibility_off", text: "This song has no lyrics", run: function() { Lyrics.markNone() } },
            { icon: "refresh", text: "Look for lyrics again", run: function() { Lyrics.forget() } },
            { separator: true },
            { icon: "speed", text: "Speed", trailing: Player.speed.toFixed(2) + "×", items: [0.5, 0.75, 0.9, 1.0, 1.1, 1.25, 1.5, 2.0].map(function(v) { return { text: v.toFixed(2) + "×", checked: Math.abs(Player.speed - v) < 0.01, run: function() { Player.speed = v } } }) },
            { icon: "bedtime", text: "Sleep timer", trailing: Player.sleepAtEnd ? "end of song" : Player.sleepMinutesLeft ? Player.sleepMinutesLeft + " min" : "", items: dialogs.sleepItems() },
            { icon: "equalizer", text: "Equalizer…", run: function() { root.closeRequested(); app.go("settings", { page: "playback" }) } },
            { separator: true },
            { icon: "album", text: "Go to Album", run: function() { root.closeRequested(); app.openAlbum(s.albumKey) } },
            { icon: "artist", text: "Go to Artist", run: function() { root.closeRequested(); app.openArtist(s.artistKey) } },
            { icon: "edit", text: "Edit Info…", run: function() { dialogs.editInfo([s.id]) } },
            { icon: "playlist_add", text: "Add to Playlist", items: app.playlistItems([s.id]) },
            { icon: "radio", text: "Start Radio", visible: YouTube.available, run: function() { app.startRadio(s) } }
        ]
        menu.show(items, x, y, app.contentItem)
    }
}
