// Strata Music for Kernora: the window. A sidebar on the left, pages in a big rounded card, the media bar floating at
// the bottom, and the full-screen player that grows out of it.
import QtQuick
import QtQuick.Controls.Basic as B
import QtQuick.Window
import Strata.Core
import "components"
import "pages"
import "player"
import "dialogs"

B.ApplicationWindow {
    id: app
    width: 1320
    height: 860
    minimumWidth: 760
    minimumHeight: 560
    visible: true
    title: Player.hasSong ? Player.current.title + " · " + Player.current.artist : "Strata Music"
    color: Style.c.surface
    font.family: Style.font

    property bool playerOpen: false
    property bool queueOpen: false
    readonly property bool narrow: width < 1080
    property string section: Prefs.startTab || "home"
    property string search: ""           // what's typed in the sidebar's search bar (the one search bar: it drives YouTube search too)
    signal searchSubmitted()             // Enter in that bar
    property int pageDepth: stack.depth

    // ---------------------------------------------------------------- navigation
    readonly property var pages: ({
        home: "pages/HomePage.qml", songs: "pages/SongsPage.qml", albums: "pages/AlbumsPage.qml", artists: "pages/ArtistsPage.qml",
        favorites: "pages/SongsPage.qml", recent: "pages/SongsPage.qml", playlists: "pages/PlaylistsPage.qml",
        playlist: "pages/PlaylistPage.qml", album: "pages/AlbumPage.qml", artist: "pages/ArtistPage.qml", search: "pages/SearchPage.qml",
        youtube: "pages/YouTubePage.qml", ytcollection: "pages/YtCollectionPage.qml", ytartist: "pages/YtArtistPage.qml",
        downloads: "pages/DownloadsPage.qml", replay: "pages/ReplayPage.qml", duplicates: "pages/DuplicatesPage.qml",
        settings: "pages/SettingsPage.qml", genre: "pages/SongsPage.qml"
    })
    function propsFor(key, extra) {
        var p = extra || {}
        if (key === "favorites") { p.source = "favorites"; p.title = "Favorites"; p.icon = "favorite"; p.emptyText = "Tap the heart on a song you love. Your newest favorites show up first." }
        if (key === "recent") { p.source = "recent"; p.title = "Recently Added"; p.icon = "schedule"; p.sortable = false }
        if (key === "songs") { p.source = "all"; p.title = "Songs" }
        return p
    }
    // Top-level tabs are built once and kept: switching between them used to destroy the page you left and build the
    // new one from scratch (every cover, every row) on each click. Kept pages also remember where you'd scrolled.
    readonly property var keepAlive: ["home", "songs", "albums", "artists", "favorites", "recent", "playlists", "youtube", "downloads", "replay", "settings"]
    property var kept: ({})
    function keptPage(key) {
        if (kept[key]) return kept[key]
        var c = Qt.createComponent(pages[key])
        if (c.status !== Component.Ready) { console.warn(c.errorString()); return null }
        var o = c.createObject(pageCache, propsFor(key))
        if (o) { o.visible = false; kept[key] = o }
        return o
    }
    function go(key, extra, keepFocus) {
        section = key
        playerOpen = false
        var reuse = keepAlive.indexOf(key) >= 0 && (!extra || Object.keys(extra).length === 0)
        var item = reuse ? keptPage(key) : null
        if (item) stack.replace(null, item, {}, B.StackView.Immediate)
        else stack.replace(null, pages[key], propsFor(key, extra), B.StackView.Immediate)
        if (!keepFocus) stack.currentItem.forceActiveFocus()   // (not while typing in the search bar: it kept only the first letter)
    }
    function open(key, extra) {
        playerOpen = false
        stack.push(pages[key], propsFor(key, extra))
    }
    function back() { if (playerOpen) playerOpen = false; else if (stack.depth > 1) stack.pop() }
    function toast(text, actionText, action) { snack.show(text, actionText, action) }

    function openAlbum(key) { if (key) open("album", { albumKey: key }) }
    function openArtist(name) { if (name) open("artist", { artistName: name }) }
    function openPlaylist(id) { open("playlist", { playlistId: id }) }

    // ---------------------------------------------------------------- menus shared by every page
    function playlistItems(ids) {
        var list = [{ icon: "add", text: "New Playlist…", run: function() { dialogs.newPlaylist(ids) } }, { separator: true }]
        var pls = Library.playlists
        for (var i = 0; i < pls.length; ++i) (function(p) {
            list.push({ icon: "queue_music", text: p.name, trailing: p.count, run: function() {
                var n = Library.addToPlaylist(p.id, ids)
                toast(n === 0 ? "Already in “" + p.name + "”" : "Added " + Style.plural(n, "song") + " to “" + p.name + "”", "Open", function() { openPlaylist(p.id) })
            } })
        })(pls[i])
        return list
    }
    // "Play on": this computer, or a phone connected through Strata Sphere (it plays them from its own copies, or streams them from here)
    function playOnItems(ids, ctx, shuffle) {
        var list = [{ icon: "computer", text: "This computer", run: function() { Player.playSongs(ids, 0, (ctx && ctx.context) || "", !!shuffle) } }]
        var phones = Sphere.phones.filter(function(p) { return p.online })
        for (var i = 0; i < phones.length; i++) (function(p) {
            list.push({ icon: "mobile", text: p.name, run: function() { Sphere.playOnPhone(p.key, ids, !!shuffle); toast("Playing on " + p.name) } })
        })(phones[i])
        if (phones.length === 0) list.push({ icon: "mobile", text: Sphere.phones.length ? "No phone connected (open Strata on it)" : "Pair a phone in Settings › Strata Sphere", enabled: false })
        return list
    }
    function songMenu(ids, x, y, ctx) {
        if (!ids || ids.length === 0) return
        ctx = ctx || {}
        var one = ids.length === 1 ? Library.get(ids[0]) : null
        var liked = one ? one.liked : false
        var items = [
            { icon: "play_arrow", text: ids.length > 1 ? "Play " + ids.length + " songs" : "Play", run: function() { Player.playSongs(ids, 0, ctx.context || "") } },
            { icon: "devices", text: "Play on", items: playOnItems(ids, ctx, false) },
            { icon: "shuffle", text: "Shuffle on", visible: ids.length > 1, items: playOnItems(ids, ctx, true) },
            { icon: "queue_play_next", text: "Play Next", run: function() { Player.playNext(ids) } },
            { icon: "queue_music", text: "Add to Queue", run: function() { Player.addToQueue(ids) } },
            { icon: "playlist_add", text: "Add to Playlist", items: playlistItems(ids) },
            { separator: true },
            { icon: "favorite", text: one ? (liked ? "Remove from Favorites" : "Add to Favorites") : "Add to Favorites", checked: liked, run: function() { Library.setLiked(ids, one ? !liked : true) } },
            { icon: "radio", text: "Start Radio", visible: !!one && YouTube.available, run: function() { app.startRadio(one) } },
            { icon: "album", text: "Go to Album", visible: !!one && !ctx.inAlbum, run: function() { openAlbum(one.albumKey) } },
            { icon: "artist", text: "Go to Artist", visible: !!one && !ctx.inArtist, run: function() { openArtist(one.artistKey) } },
            { separator: true },
            { icon: "edit", text: ids.length > 1 ? "Edit Info of " + ids.length + " Songs…" : "Edit Info…", run: function() { dialogs.editInfo(ids) } },
            { icon: "add_photo_alternate", text: "Find Cover…", visible: !!one, run: function() { dialogs.coverSearch(ids, one) } },
            { icon: "ios_share", text: "Export", items: [
                { text: "Opus", run: function() { Tools.exportSongs(ids, "opus") } },
                { text: "M4A (AAC)", run: function() { Tools.exportSongs(ids, "m4a") } },
                { text: "FLAC", run: function() { Tools.exportSongs(ids, "flac") } },
                { text: "WAV", run: function() { Tools.exportSongs(ids, "wav") } },
                { text: "MP3", run: function() { Tools.exportSongs(ids, "mp3") } } ] },
            { icon: "package_2", text: "Share as Music Pack…", run: function() { Tools.exportPack(ids, one ? one.title : (ctx.title || "Music"), false) } },
            { icon: "folder_open", text: "Show in Files", visible: !!one, run: function() { Tools.showInFiles(one.path) } },
            { separator: true },
            { icon: "playlist_remove", text: "Remove from This Playlist", visible: ctx.playlistId !== undefined, run: function() { Library.removeFromPlaylist(ctx.playlistId, ctx.positions) } },
            { icon: "delete", text: "Remove from Library…", destructive: true, run: function() { dialogs.removeSongs(ids) } }
        ]
        menu.show(items, x, y, app.contentItem)
    }
    function startRadio(song) {
        toast("Finding songs like “" + song.title + "”…")
        YouTube.radio(song.yt ? song.yt : song.title + " " + song.artist, function(r, err) {
            if (err || !r || !r.tracks || r.tracks.length === 0) { toast(err || "No radio for this song"); return }
            if (Player.currentId !== song.id) Player.playSong(song.id)
            YouTube.download(r.tracks.slice(0, 10))
            toast("Radio: downloading " + Math.min(10, r.tracks.length) + " similar songs into your library", "Downloads", function() { go("downloads") })
            radioWatch.pending = r.tracks.slice(0, 10).map(function(t) { return t.id })
        })
    }
    // a YouTube Music artist from search: the same choices as the phone (Play Top Songs, Add to Queue, Download Everything, Open Artist)
    function ytArtistMenu(r, x, y) {
        menu.show([
            { icon: "play_arrow", text: "Play Top Songs", run: function() { ytArtistTop(r, "now") } },
            { icon: "queue_music", text: "Add to Queue", run: function() { ytArtistTop(r, "queue") } },
            { icon: "download", text: "Download Everything", run: function() { YouTube.downloadArtist(r.id); toast("Downloading everything by " + r.title, "Downloads", function() { go("downloads") }) } },
            { separator: true },
            { icon: "artist", text: "Open Artist", run: function() { open("ytartist", { artistId: r.id, title: r.title }) } }
        ], x, y, app.contentItem)
    }
    function ytArtistTop(r, how) {
        toast("Getting " + r.title + "'s top songs…")
        YouTube.artist(r.id, function(a, err) {
            var top = a && a.top ? a.top.slice(0, 10) : []
            if (err || top.length === 0) { toast(err ? "Couldn't read the artist: " + err : "No songs found for " + r.title); return }
            if (how === "now") { YouTube.playNow(top[0]); top = top.slice(1) }
            // songs you already have join the queue now; the rest join as they finish downloading
            var have = [], get = []
            top.forEach(function(t) { var id = YouTube.libraryIdFor(t.id); if (id) have.push(id); else get.push(t) })
            if (have.length) Player.addToQueue(have)
            if (get.length) { YouTube.download(get); radioWatch.pending = radioWatch.pending.concat(get.map(function(t) { return t.id })) }
            toast(how === "now" ? "Playing " + r.title + "'s top songs (the rest join the queue as they download)"
                                : r.title + "'s top songs join the queue as they're ready", "Downloads", function() { go("downloads") })
        })
    }
    // songs from a radio join the queue as they finish downloading
    Connections {
        id: radioWatch
        property var pending: []
        target: YouTube
        function onDownloaded(ytId, songId) { var i = radioWatch.pending.indexOf(ytId); if (i >= 0) { radioWatch.pending.splice(i, 1); Player.addToQueue([songId]) } }
    }

    // keep frames coming while something spins with the music (see Frames.h)
    property FrameUser _spinFrames: FrameUser { active: Style.motion && Player.playing }

    // ---------------------------------------------------------------- layout
    ShapesBackground {
        anchors.fill: parent
        visible: Prefs.backgroundShapes
        strength: Theme.dark ? 0.16 : 0.22
        count: 6
        seed: 3
    }

    Sidebar {
        id: sidebar
        x: 0
        width: app.narrow ? 96 : Prefs.sidebarWidth
        height: parent.height
        rail: app.narrow
        current: app.section
    }

    Rectangle {
        id: content
        x: sidebar.width
        y: 12
        width: parent.width - x - 12
        height: parent.height - 24
        radius: 28
        color: Style.c.surfaceContainerLow
        clip: true
        Behavior on color { ColorAnimation { duration: Style.ms(400); easing.type: Easing.BezierSpline; easing.bezierCurve: Style.easeInOut } }

        Item { id: pageCache; visible: false; width: stack.width; height: stack.height }   // where kept tab pages wait while another tab is showing (at full size, so their layouts stay settled)
        B.StackView {
            id: stack
            anchors.fill: parent
            anchors.bottomMargin: 0
            // Material shared-axis motion: the new page slides in a little and fades
            pushEnter: Transition { ParallelAnimation {
                NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Style.medium; easing.type: Easing.BezierSpline; easing.bezierCurve: Style.easeOut }
                NumberAnimation { property: "x"; from: 60; to: 0; duration: Style.spatial; easing.type: Easing.BezierSpline; easing.bezierCurve: Style.easeOut } } }
            pushExit: Transition { ParallelAnimation {
                NumberAnimation { property: "opacity"; from: 1; to: 0; duration: Style.exit; easing.type: Easing.BezierSpline; easing.bezierCurve: Style.easeOut }
                NumberAnimation { property: "x"; from: 0; to: -40; duration: Style.spatial; easing.type: Easing.BezierSpline; easing.bezierCurve: Style.easeOut } } }
            popEnter: Transition { ParallelAnimation {
                NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Style.medium; easing.type: Easing.BezierSpline; easing.bezierCurve: Style.easeOut }
                NumberAnimation { property: "x"; from: -60; to: 0; duration: Style.spatial; easing.type: Easing.BezierSpline; easing.bezierCurve: Style.easeOut } } }
            popExit: Transition { ParallelAnimation {
                NumberAnimation { property: "opacity"; from: 1; to: 0; duration: Style.exit; easing.type: Easing.BezierSpline; easing.bezierCurve: Style.easeOut }
                NumberAnimation { property: "x"; from: 0; to: 60; duration: Style.spatial; easing.type: Easing.BezierSpline; easing.bezierCurve: Style.easeOut } } }
            replaceEnter: Transition { ParallelAnimation {
                NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Style.medium; easing.type: Easing.BezierSpline; easing.bezierCurve: Style.easeOut }
                NumberAnimation { property: "y"; from: 30; to: 0; duration: Style.spatial; easing.type: Easing.BezierSpline; easing.bezierCurve: Style.easeOut } } }
            replaceExit: Transition { NumberAnimation { property: "opacity"; from: 1; to: 0; duration: Style.exit; easing.type: Easing.BezierSpline; easing.bezierCurve: Style.easeOut } }
        }

        MediaBar {
            id: mediaBar
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 16
            width: Math.min(parent.width - 32, 980)
            visible: Player.hasSong
            opacity: app.playerOpen ? 0 : 1
            Behavior on opacity { NumberAnimation { duration: Style.fast; easing.type: Easing.BezierSpline; easing.bezierCurve: Style.easeOut } }
            onOpenPlayer: app.playerOpen = true
            onOpenQueue: app.queueOpen = !app.queueOpen
        }
    }

    QueueSheet {
        id: queue
        open: app.queueOpen && !app.playerOpen
        width: 400
        height: content.height
        y: content.y
        x: open ? parent.width - width - 12 : parent.width + 20
        onCloseRequested: app.queueOpen = false
    }

    FullPlayer {
        id: fullPlayer
        anchors.fill: parent
        shown: app.playerOpen && Player.hasSong
        onCloseRequested: app.playerOpen = false
    }

    Snackbar {
        id: snack
        z: 50
        anchors.horizontalCenter: content.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: Player.hasSong && !app.playerOpen ? 132 : 32
    }

    MenuPopup { id: menu }
    Dialogs { id: dialogs }

    // ---------------------------------------------------------------- files dropped on the window
    DropArea {
        anchors.fill: parent
        keys: ["text/uri-list"]
        onEntered: (d) => { dropHint.opacity = 1 }
        onExited: dropHint.opacity = 0
        onDropped: (d) => {
            dropHint.opacity = 0
            var packs = [], rest = []
            for (var i = 0; i < d.urls.length; ++i) {
                var u = d.urls[i].toString()
                if (u.toLowerCase().endsWith(".zip")) packs.push(u); else rest.push(u)
            }
            packs.forEach(function(p) { Tools.importPack(p) })
            if (rest.length) { Library.addFiles(rest); toast("Adding your music…") }
        }
    }
    Rectangle {
        id: dropHint
        anchors.fill: content
        radius: 28
        color: Style.alpha(Style.c.primaryContainer, 0.85)
        opacity: 0
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: Style.fast; easing.type: Easing.BezierSpline; easing.bezierCurve: Style.easeOut } }
        Column {
            anchors.centerIn: parent
            spacing: 16
            MaterialShape { width: 120; height: 120; shape: "flower"; color: Style.c.primary; anchors.horizontalCenter: parent.horizontalCenter
                Icon { anchors.centerIn: parent; name: "library_add"; size: 48; color: Style.c.onPrimary }
                RotationAnimation on rotation { paused: running && !Frames.drawing; from: 0; to: 360; duration: 8000; loops: Animation.Infinite; running: dropHint.visible && Style.motion } }
            MText { text: "Drop to add to your library"; role: "headlineSmall"; color: Style.c.onPrimaryContainer; anchors.horizontalCenter: parent.horizontalCenter }
            MText { text: "Songs, folders, music packs (.zip) and playlists (.m3u)"; role: "bodyLarge"; color: Style.c.onPrimaryContainer; anchors.horizontalCenter: parent.horizontalCenter }
        }
    }

    // ---------------------------------------------------------------- messages from everywhere
    Connections { target: Player; function onToast(t) { app.toast(t) } }
    Connections { target: Library; function onMessage(t) { app.toast(t) } }
    Connections { target: Sphere; function onMessage(t) { app.toast(t) } function onPaired(n) { app.toast((n || "Your phone") + " is paired") } }
    Connections { target: Online; function onMessage(t) { app.toast(t) } }
    Connections { target: Tools; function onMessage(t) { app.toast(t) } }
    Connections { target: YouTube; function onMessage(t) { app.toast(t) } }
    Connections { target: Updater; function onChanged() { if (Updater.state === "available") app.toast("Strata Music " + Updater.latest + " is out", "Update", function() { app.go("settings", { page: "updates" }) }) } }
    Connections { target: Player; function onCurrentChanged() { if (Player.hasSong) Lyrics.load(Player.currentId) } }
    onActiveChanged: Notifier.windowActive = active

    // ---------------------------------------------------------------- keyboard
    Shortcut { sequence: "Space"; enabled: !(activeFocusItem && activeFocusItem.hasOwnProperty("cursorPosition")); onActivated: Player.toggle() }
    Shortcut { sequences: ["Media Play", "Media Pause", "Toggle Media Play/Pause"]; onActivated: Player.toggle() }
    Shortcut { sequences: ["Ctrl+Right", "Media Next"]; onActivated: Player.next() }
    Shortcut { sequences: ["Ctrl+Left", "Media Previous"]; onActivated: Player.previous() }
    Shortcut { sequence: "Shift+Right"; onActivated: Player.seekBy(10) }
    Shortcut { sequence: "Shift+Left"; onActivated: Player.seekBy(-10) }
    Shortcut { sequence: "Ctrl+Up"; onActivated: Player.volume = Math.min(1, Player.volume + 0.05) }
    Shortcut { sequence: "Ctrl+Down"; onActivated: Player.volume = Math.max(0, Player.volume - 0.05) }
    Shortcut { sequence: "Ctrl+L"; onActivated: if (Player.hasSong) Library.toggleLike(Player.currentId) }
    Shortcut { sequence: "Ctrl+F"; onActivated: sidebar.focusSearch() }
    Shortcut { sequence: "Ctrl+U"; onActivated: app.queueOpen = !app.queueOpen }
    Shortcut { sequence: "Ctrl+P"; onActivated: if (Player.hasSong) app.playerOpen = !app.playerOpen }
    Shortcut { sequence: "Ctrl+J"; onActivated: if (Player.hasSong) app.playerOpen = true }
    Shortcut { sequence: "Ctrl+S"; onActivated: Player.shuffle = !Player.shuffle }
    Shortcut { sequence: "Ctrl+R"; onActivated: Player.cycleRepeat() }
    Shortcut { sequence: "Ctrl+,"; onActivated: app.go("settings") }
    Shortcut { sequence: "Ctrl+O"; onActivated: dialogs.addMusic() }
    Shortcut { sequence: "F11"; onActivated: app.visibility = app.visibility === Window.FullScreen ? Window.Windowed : Window.FullScreen }
    Shortcut { sequences: ["Esc", "Back"]; onActivated: { if (app.queueOpen) app.queueOpen = false; else app.back() } }
    Shortcut { sequence: "Alt+Left"; onActivated: app.back() }
    Shortcut { sequence: "Ctrl+Q"; onActivated: Qt.quit() }

    Component.onCompleted: {
        app.go(app.pages[app.section] ? app.section : "home")
        if (Prefs.firstRun) { Prefs.firstRun = false; welcomeTimer.start() }
    }
    Timer { id: welcomeTimer; interval: 700; onTriggered: dialogs.welcome() }

    // the build checks: open every page, every settings page and the player once, then quit
    Timer {
        id: tour
        property int step: 0
        readonly property var steps: ["home", "songs", "albums", "artists", "favorites", "recent", "playlists", "search", "youtube", "downloads", "replay", "duplicates",
            "album", "artist", "playlist", "settings:look", "settings:player", "settings:visualizer", "settings:lyrics", "settings:playback", "settings:library",
            "settings:downloads", "settings:sphere", "settings:discord", "settings:desktop", "settings:updates", "play", "player:now", "player:lyrics", "player:artist", "queue", "menu", "dialogs", "sphere", "quit"]
        interval: 700
        repeat: true
        running: typeof strataTour !== "undefined" && strataTour
        onTriggered: {
            var s = steps[step++]
            console.log("tour:", s)
            if (s === "quit") { Qt.quit(); return }
            if (s.indexOf("settings:") === 0) { app.go("settings", { page: s.slice(9) }); return }
            if (s === "album") { var a = Library.albumCount ? Library.idsOf("all") : []; if (a.length) app.openAlbum(Library.get(a[0]).albumKey); return }
            if (s === "artist") { var b = Library.idsOf("all"); if (b.length) app.openArtist(Library.get(b[0]).artistKey); return }
            if (s === "playlist") { var id = Library.createPlaylist("Tour", Library.idsOf("all")); app.openPlaylist(id); return }
            if (s === "play") { Player.playSongs(Library.idsOf("all"), 0, "Tour"); return }
            if (s.indexOf("player:") === 0) { app.playerOpen = true; fullPlayer.page = s.slice(7); return }
            if (s === "queue") { fullPlayer.queueShown = true; return }
            if (s === "menu") { app.playerOpen = false; var ids = Library.idsOf("all"); app.songMenu(ids.slice(0, 1), 100, 100, {}); return }
            if (s === "sphere") { dialogs.sphere(); return }
            if (s === "dialogs") { menu.close(); dialogs.addMusic(); dialogs.editInfo(Library.idsOf("all").slice(0, 1)); dialogs.smartPlaylist(null); return }
            app.go(s)
        }
    }
}
