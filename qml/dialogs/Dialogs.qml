// Every dialog in the app, opened by name from anywhere: dialogs.editInfo(ids), dialogs.newPlaylist(ids)…
import QtQuick
import QtQuick.Dialogs
import QtQuick.Controls.Basic as B
import Strata.Core
import "../components"

Item {
    id: root
    anchors.fill: parent

    // ---------------------------------------------------------------- files
    FolderDialog { id: folderDlg; title: "Add a music folder"; onAccepted: { Library.addFolder(selectedFolder); app.toast("Adding the folder…") } }
    FileDialog { id: songsDlg; title: "Add songs"; fileMode: FileDialog.OpenFiles
        nameFilters: ["Music (*.mp3 *.m4a *.flac *.ogg *.opus *.webm *.wav *.aif *.aiff *.aac *.wma *.mka)", "All files (*)"]
        onAccepted: { Library.addFiles(selectedFiles.map(function(u) { return u.toString() })); app.toast("Adding " + Style.plural(selectedFiles.length, "song") + "…") } }
    FileDialog { id: packDlg; title: "Add a music pack"; nameFilters: ["Music packs (*.zip)"]; onAccepted: Tools.importPack(selectedFile.toString()) }
    FileDialog { id: m3uDlg; title: "Import a playlist"; nameFilters: ["Playlists (*.m3u *.m3u8)"]; onAccepted: { var id = Library.importM3u(selectedFile.toString()); if (id) app.openPlaylist(id) } }
    FileDialog { id: lrcDlg; title: "Use a lyrics file"; nameFilters: ["Lyrics (*.lrc *.txt)"]; onAccepted: if (!Lyrics.importFile(selectedFile.toString())) app.toast("Couldn't read that file") }
    FileDialog { id: imgDlg; title: "Choose a cover"; nameFilters: ["Pictures (*.jpg *.jpeg *.png *.webp)"]; property var ids: []; onAccepted: Library.setCover(ids, selectedFile.toString()) }

    function addFolder() { folderDlg.open() }
    function addPack() { packDlg.open() }
    function importM3u() { m3uDlg.open() }
    function importLrc() { lrcDlg.open() }

    function addMusic() { addDlg.open() }
    MDialog {
        id: addDlg
        title: "Add music"
        icon: "library_add"
        showButtons: false
        dialogWidth: 520
        Column {
            width: parent.width
            spacing: 8
            Repeater {
                model: [
                    { icon: "folder", t: "A folder", s: "Strata keeps an eye on it and adds new songs by itself", f: function() { folderDlg.open() } },
                    { icon: "music_note", t: "Songs", s: "Pick music files", f: function() { songsDlg.open() } },
                    { icon: "package_2", t: "A music pack", s: "A …-musicpack.zip from Strata on Android, iPhone or Mac", f: function() { packDlg.open() } },
                    { icon: "travel_explore", t: "From YouTube Music", s: "Search, or paste a link to a song, album, playlist or artist", f: function() { app.go("youtube") }, hide: !YouTube.available },
                    { icon: "upload", t: "A playlist file", s: ".m3u or .m3u8", f: function() { m3uDlg.open() } }
                ]
                delegate: Rectangle {
                    visible: !modelData.hide
                    width: parent.width; height: 72; radius: 20
                    color: Style.c.surfaceContainerHighest
                    StateLayer { radius: 20; hovered: am.containsMouse; pressed: am.pressed }
                    MaterialShape { id: ash; x: 14; width: 44; height: 44; anchors.verticalCenter: parent.verticalCenter; shape: Style.playful[index * 2]; color: [Style.c.primaryContainer, Style.c.tertiaryContainer, Style.c.secondaryContainer][index % 3]
                        Icon { anchors.centerIn: parent; name: modelData.icon; size: 22; color: [Style.c.onPrimaryContainer, Style.c.onTertiaryContainer, Style.c.onSecondaryContainer][index % 3] } }
                    Column { anchors.left: ash.right; anchors.leftMargin: 16; anchors.right: parent.right; anchors.rightMargin: 16; anchors.verticalCenter: parent.verticalCenter
                        MText { text: modelData.t; role: "titleMedium" }
                        MText { width: parent.width; text: modelData.s; role: "bodySmall"; color: Style.c.onSurfaceVariant } }
                    MouseArea { id: am; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: { addDlg.close(); modelData.f() } }
                }
            }
            MText { width: parent.width; wrapMode: Text.Wrap; role: "bodySmall"; color: Style.c.onSurfaceVariant; text: "You can also drop songs, folders, packs and playlists on the window." }
        }
    }

    // ---------------------------------------------------------------- confirm, text
    property var confirmFn: null
    function confirm(title, msg, okText, fn) { confirmDlg.title = title; confirmDlg.message = msg; confirmDlg.acceptText = okText; confirmFn = fn; confirmDlg.open() }
    MDialog { id: confirmDlg; destructive: true; onAccepted: if (root.confirmFn) root.confirmFn() }

    property var askFn: null
    function ask(title, label, value, okText, fn, multiline) {
        askDlg.title = title; askField.label = label; askField.text = value || ""; askDlg.acceptText = okText; askField.multiline = !!multiline
        askFn = fn; askDlg.open(); askField.input.forceActiveFocus(); askField.input.selectAll()
    }
    MDialog {
        id: askDlg
        onAccepted: if (root.askFn) root.askFn(askField.text)
        Field { id: askField; width: parent.width; onAccepted: { askDlg.close(); if (root.askFn) root.askFn(askField.text) } }
    }

    function newPlaylist(ids) {
        ask("New playlist", "Name", "", "Create", function(name) {
            var id = Library.createPlaylist(name, ids)
            app.toast(ids.length ? "Created “" + (name || "New Playlist") + "” with " + Style.plural(ids.length, "song") : "Created “" + (name || "New Playlist") + "”", "Open", function() { app.openPlaylist(id) })
        })
    }
    function renamePlaylist(p) { ask("Rename playlist", "Name", p.name, "Rename", function(n) { Library.renamePlaylist(p.id, n) }) }
    function describePlaylist(p) { ask("Description", "Description", p.description || "", "Save", function(t) { Library.setPlaylistDescription(p.id, t) }, true) }
    function removeSongs(ids) {
        removeDlg.ids = ids
        removeDlg.title = ids.length === 1 ? "Remove “" + Library.get(ids[0]).title + "”?" : "Remove " + ids.length + " songs?"
        removeDlg.open()
    }
    MDialog {
        id: removeDlg
        property var ids: []
        icon: "delete"
        message: "Remove only takes them out of Strata (they come back if their folder is scanned again). Move to Trash also moves the files to the Trash."
        acceptText: "Move to Trash"
        rejectText: "Cancel"
        destructive: true
        onAccepted: Library.removeSongs(ids, true)
        MButton { anchors.right: parent.right; kind: "tonal"; text: "Remove from Strata only"; onClicked: { removeDlg.close(); Library.removeSongs(removeDlg.ids, false) } }
    }

    // ---------------------------------------------------------------- sleep timer
    function sleepItems() {
        var out = [5, 10, 15, 30, 45, 60, 90].map(function(m) { return { text: m < 60 ? m + " minutes" : (m / 60) + (m === 60 ? " hour" : " hours"), run: function() { Player.sleepIn(m); app.toast("Stopping in " + m + " minutes") } } })
        out.push({ text: "End of this song", icon: "music_note", checked: Player.sleepAtEnd, run: function() { Player.sleepAfterSong() } })
        if (Player.sleepMinutesLeft > 0 || Player.sleepAtEnd) out.push({ separator: true }, { text: "Turn off", icon: "close", run: function() { Player.sleepIn(0) } })
        return out
    }
    function sleepMenu(x, y) { menu.show(sleepItems(), x, y, app.contentItem) }

    // ---------------------------------------------------------------- edit info
    function editInfo(ids) {
        editDlg.ids = ids
        var s = Library.get(ids[0])
        var many = ids.length > 1
        eTitle.text = many ? "" : s.title; eTitle.enabled = !many
        eArtist.text = s.rawArtist; eAlbum.text = s.rawAlbum; eAlbumArtist.text = s.albumArtist
        eYear.text = s.year; eGenre.text = s.genre; eTrack.text = !many && s.track ? s.track : ""; eTrack.enabled = !many
        editDlg.title = many ? "Edit " + ids.length + " songs" : "Edit info"
        editDlg.song = s
        editDlg.open()
    }
    MDialog {
        id: editDlg
        property var ids: []
        property var song: ({})
        dialogWidth: 620
        acceptText: "Save"
        onAccepted: {
            var f = { artist: eArtist.text, album: eAlbum.text, albumArtist: eAlbumArtist.text, year: eYear.text, genre: eGenre.text }
            if (ids.length === 1) { f.title = eTitle.text; f.track = parseInt(eTrack.text) || 0 }
            Library.editInfo(ids, f)
            app.toast("Saved")
        }
        Column {
            width: parent.width
            spacing: 14
            Row {
                spacing: 16
                Cover { width: 96; height: 96; source: editDlg.song.cover || ""; shape: "squircle" }
                Column { spacing: 8; anchors.verticalCenter: parent.verticalCenter
                    MButton { text: "Look up online"; icon: "travel_explore"; kind: "tonal"; size: "xs"; visible: editDlg.ids.length === 1; onClicked: root.lookUp(editDlg.song) }
                    Row { spacing: 8
                        MButton { text: "Find cover"; icon: "image"; kind: "outlined"; size: "xs"; onClicked: { editDlg.close(); root.coverSearch(editDlg.ids, editDlg.song) } }
                        MButton { text: "From a file"; icon: "folder_open"; kind: "outlined"; size: "xs"; onClicked: { imgDlg.ids = editDlg.ids; imgDlg.open() } } } }
            }
            Field { id: eTitle; width: parent.width; label: "Title"; surfaceColor: Style.c.surfaceContainerHigh }
            Row { spacing: 12; width: parent.width
                Field { id: eArtist; width: (parent.width - 12) / 2; label: "Artist" }
                Field { id: eAlbumArtist; width: (parent.width - 12) / 2; label: "Album artist" } }
            Field { id: eAlbum; width: parent.width; label: "Album" }
            Row { spacing: 12; width: parent.width
                Field { id: eGenre; width: (parent.width - 24) / 2; label: "Genre" }
                Field { id: eYear; width: (parent.width - 24) / 4; label: "Year" }
                Field { id: eTrack; width: (parent.width - 24) / 4; label: "Track" } }
        }
    }
    function lookUp(s) {
        Online.infoSearch(s.title, s.rawArtist, function(list) {
            if (!list.length) { app.toast("Nothing found"); return }
            pickDlg.items = list
            pickDlg.open()
        })
    }
    MDialog {
        id: pickDlg
        property var items: []
        title: "Use this info?"
        message: "Best match first"
        showButtons: false
        dialogWidth: 560
        ListView {
            width: parent.width; height: Math.min(420, contentHeight)
            clip: true
            model: pickDlg.items
            delegate: Item {
                width: ListView.view.width; height: 68
                Rectangle { anchors.fill: parent; radius: 16; color: "transparent"; StateLayer { radius: 16; hovered: pm.containsMouse; pressed: pm.pressed } }
                Cover { id: pc; x: 8; width: 52; height: 52; anchors.verticalCenter: parent.verticalCenter; source: modelData.thumb; radius: 10 }
                Column { anchors.left: pc.right; anchors.leftMargin: 12; anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter
                    MText { width: parent.width; text: modelData.title + " — " + modelData.artist; role: "bodyLarge" }
                    MText { width: parent.width; text: [modelData.album, modelData.year, modelData.genre].filter(function(x) { return !!x }).join(" · "); role: "bodySmall"; color: Style.c.onSurfaceVariant } }
                MouseArea { id: pm; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        eTitle.text = modelData.title; eArtist.text = modelData.artist; eAlbum.text = modelData.album; eAlbumArtist.text = modelData.albumArtist
                        eYear.text = modelData.year; eGenre.text = modelData.genre; if (modelData.track) eTrack.text = modelData.track
                        if (!editDlg.song.cover && modelData.cover) Online.useCover(editDlg.ids, modelData.cover)
                        pickDlg.close()
                    } }
            }
        }
        MButton { anchors.right: parent.right; kind: "text"; text: "Cancel"; onClicked: pickDlg.close() }
    }

    // ---------------------------------------------------------------- covers
    function coverSearch(ids, s) {
        coverDlg.ids = ids
        coverDlg.items = []
        coverDlg.loading = true
        coverDlg.open()
        Online.coverSearch(s.rawArtist || s.artist, s.rawAlbum || s.title, function(list) { coverDlg.loading = false; coverDlg.items = list })
    }
    MDialog {
        id: coverDlg
        property var ids: []
        property var items: []
        property bool loading: false
        title: "Find a cover"
        message: "Pick one, or choose a picture from your computer"
        dialogWidth: 720
        acceptText: ""
        rejectText: "Close"
        Column {
            width: parent.width
            spacing: 12
            LoadingIndicator { visible: coverDlg.loading; anchors.horizontalCenter: parent.horizontalCenter; size: 56 }
            MText { visible: !coverDlg.loading && coverDlg.items.length === 0; text: "Nothing found"; role: "bodyLarge"; color: Style.c.onSurfaceVariant }
            GridView {
                width: parent.width; height: Math.min(380, Math.ceil(coverDlg.items.length / 4) * cellHeight)
                cellWidth: width / 4; cellHeight: cellWidth + 34
                clip: true
                model: coverDlg.items
                delegate: Item {
                    width: GridView.view.cellWidth; height: GridView.view.cellHeight
                    MaterialShape { id: cv; x: 6; width: parent.width - 12; height: width; shape: cm.containsMouse ? "cookie9" : "squircle"; source: modelData.thumb; color: Style.c.secondaryContainer }
                    MText { y: cv.height + 4; x: 6; width: parent.width - 12; text: modelData.source + " · " + modelData.title; role: "bodySmall"; color: Style.c.onSurfaceVariant }
                    MouseArea { id: cm; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: { Online.useCover(coverDlg.ids, modelData.url, function(ok) { if (ok) app.toast("Cover updated") }); coverDlg.close() } }
                }
            }
            MButton { text: "Choose a picture…"; icon: "folder_open"; kind: "tonal"; onClicked: { imgDlg.ids = coverDlg.ids; coverDlg.close(); imgDlg.open() } }
        }
    }

    // ---------------------------------------------------------------- wrong lyrics
    function lyricsSearch() {
        lyrDlg.items = []
        lyrField.text = (Player.current.title || "") + " " + (Player.current.artist || "")
        lyrDlg.open()
        lyrDlg.search()
    }
    MDialog {
        id: lyrDlg
        property var items: []
        property bool loading: false
        function search() { loading = true; items = []; Lyrics.search(lyrField.text, function(list) { lyrDlg.loading = false; lyrDlg.items = list }) }
        title: "Find the right lyrics"
        message: "Synced ones scroll along with the song"
        dialogWidth: 620
        acceptText: ""
        rejectText: "Close"
        Column {
            width: parent.width; spacing: 12
            Field { id: lyrField; width: parent.width; label: "Song and artist"; leading: "search"; onAccepted: lyrDlg.search() }
            LoadingIndicator { visible: lyrDlg.loading; anchors.horizontalCenter: parent.horizontalCenter; size: 48 }
            MText { visible: !lyrDlg.loading && lyrDlg.items.length === 0; text: "No lyrics found. Try just the song name."; role: "bodyMedium"; color: Style.c.onSurfaceVariant }
            ListView {
                width: parent.width; height: Math.min(360, contentHeight)
                clip: true
                model: lyrDlg.items
                delegate: Item {
                    width: ListView.view.width; height: 72
                    Rectangle { anchors.fill: parent; radius: 16; color: "transparent"; StateLayer { radius: 16; hovered: lm.containsMouse; pressed: lm.pressed } }
                    Column { x: 12; width: parent.width - 120; anchors.verticalCenter: parent.verticalCenter
                        MText { width: parent.width; text: modelData.title + " — " + modelData.artist; role: "bodyLarge" }
                        MText { width: parent.width; text: modelData.preview; role: "bodySmall"; color: Style.c.onSurfaceVariant } }
                    Rectangle { anchors.right: parent.right; anchors.rightMargin: 12; anchors.verticalCenter: parent.verticalCenter; height: 26; width: st.implicitWidth + 16; radius: 13
                        color: modelData.synced ? Style.c.primaryContainer : Style.c.surfaceContainerHighest
                        MText { id: st; anchors.centerIn: parent; text: modelData.synced ? "Synced" : "Plain"; role: "labelMedium"; color: modelData.synced ? Style.c.onPrimaryContainer : Style.c.onSurfaceVariant } }
                    MouseArea { id: lm; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: { Lyrics.choose(modelData); lyrDlg.close(); app.toast("Lyrics saved for this song") } }
                }
            }
        }
    }

    // ---------------------------------------------------------------- smart playlists
    function smartPlaylist(def) {
        smartDlg.def = def ? JSON.parse(JSON.stringify(def)) : { name: "", rules: [{ field: "plays", op: ">", value: 0 }], matchAll: true, sort: "plays", desc: true, limit: 50 }
        smartName.text = smartDlg.def.name || ""
        smartDlg.rules = smartDlg.def.rules || []
        smartDlg.open()
    }
    MDialog {
        id: smartDlg
        property var def: ({})
        property var rules: []
        title: def.id ? "Edit smart playlist" : "New smart playlist"
        dialogWidth: 680
        acceptText: "Save"
        onAccepted: {
            var d = def
            d.name = smartName.text
            d.rules = rules
            var id = Library.saveSmartPlaylist(d)
            app.openPlaylist(id)
        }
        readonly property var fields: [{ text: "Plays", value: "plays" }, { text: "Days since added", value: "added" }, { text: "Days since played", value: "lastPlayed" }, { text: "Favorite", value: "liked" },
                                       { text: "Artist", value: "artist" }, { text: "Album", value: "album" }, { text: "Genre", value: "genre" }, { text: "Year", value: "year" }, { text: "Length (s)", value: "duration" }, { text: "Skips", value: "skips" }]
        function textField(f) { return ["artist", "album", "genre", "title"].indexOf(f) >= 0 }
        Column {
            width: parent.width
            spacing: 12
            Field { id: smartName; width: parent.width; label: "Name" }
            Row { spacing: 8
                MText { text: "Songs that match"; role: "bodyLarge"; anchors.verticalCenter: parent.verticalCenter }
                ButtonGroup { h: 36; options: [{ text: "all", value: true }, { text: "any", value: false }]; value: smartDlg.def.matchAll !== false; onPicked: (v) => { var d = smartDlg.def; d.matchAll = v; smartDlg.def = d } }
                MText { text: "of these rules"; role: "bodyLarge"; anchors.verticalCenter: parent.verticalCenter } }
            Repeater {
                model: smartDlg.rules
                delegate: Row {
                    spacing: 8
                    readonly property bool isText: smartDlg.textField(modelData.field)
                    MButton { kind: "tonal"; size: "xs"; text: (smartDlg.fields.filter(function(f) { return f.value === modelData.field })[0] || {}).text || modelData.field
                        onClicked: { var p = mapToItem(null, 0, height); var i = index; menu.show(smartDlg.fields.map(function(f) { return { text: f.text, run: function() { var r = smartDlg.rules.slice(); r[i] = { field: f.value, op: smartDlg.textField(f.value) ? "contains" : ">", value: smartDlg.textField(f.value) ? "" : 0 }; smartDlg.rules = r } } }), p.x, p.y, app.contentItem) } }
                    MButton { kind: "outlined"; size: "xs"; text: ({ ">": "more than", "<": "less than", "==": "is", "!=": "is not", "contains": "contains", "!contains": "doesn't contain" })[modelData.op] || modelData.op
                        onClicked: { var p = mapToItem(null, 0, height); var i = index; var ops = parent.isText ? [["contains", "contains"], ["!contains", "doesn't contain"], ["==", "is"], ["!=", "is not"]] : [[">", "more than"], ["<", "less than"], ["==", "is"], ["!=", "is not"]]
                            menu.show(ops.map(function(o) { return { text: o[1], run: function() { var r = smartDlg.rules.slice(); r[i].op = o[0]; smartDlg.rules = r } } }), p.x, p.y, app.contentItem) } }
                    Rectangle { width: 160; height: 32; radius: 8; color: Style.c.surfaceContainerHighest
                        TextInput { anchors.fill: parent; anchors.leftMargin: 10; anchors.rightMargin: 10; verticalAlignment: Text.AlignVCenter; text: modelData.value; font.family: Style.font; font.pixelSize: 14; color: Style.c.onSurface; clip: true; selectByMouse: true
                            onEditingFinished: { var r = smartDlg.rules.slice(); r[index].value = parent.parent.isText ? text : (parseFloat(text) || 0); smartDlg.rules = r } } }
                    IconButton { icon: "close"; size: 32; onClicked: { var r = smartDlg.rules.slice(); r.splice(index, 1); smartDlg.rules = r } }
                }
            }
            MButton { kind: "text"; icon: "add"; text: "Add a rule"; onClicked: { var r = smartDlg.rules.slice(); r.push({ field: "plays", op: ">", value: 0 }); smartDlg.rules = r } }
            Row { spacing: 8
                MText { text: "Sort by"; role: "bodyLarge"; anchors.verticalCenter: parent.verticalCenter }
                ButtonGroup { h: 36; options: [{ text: "Plays", value: "plays" }, { text: "Added", value: "added" }, { text: "Last played", value: "lastPlayed" }, { text: "Random", value: "random" }]; value: smartDlg.def.sort || "added"; onPicked: (v) => { var d = smartDlg.def; d.sort = v; smartDlg.def = d } } }
            Row { spacing: 8
                MText { text: "At most"; role: "bodyLarge"; anchors.verticalCenter: parent.verticalCenter }
                Rectangle { width: 80; height: 32; radius: 8; color: Style.c.surfaceContainerHighest
                    TextInput { anchors.fill: parent; anchors.margins: 6; text: smartDlg.def.limit || ""; font.family: Style.font; font.pixelSize: 14; color: Style.c.onSurface; validator: IntValidator { bottom: 0; top: 100000 }
                        onEditingFinished: { var d = smartDlg.def; d.limit = parseInt(text) || 0; smartDlg.def = d } } }
                MText { text: "songs (empty = no limit)"; role: "bodyMedium"; color: Style.c.onSurfaceVariant; anchors.verticalCenter: parent.verticalCenter } }
        }
    }

    // ---------------------------------------------------------------- first start
    function welcome() { welcomeDlg.open() }
    MDialog {
        id: welcomeDlg
        title: "Welcome to Strata Music"
        dialogWidth: 560
        acceptText: "Let's go"
        rejectText: ""
        Column {
            width: parent.width
            spacing: 16
            Item {
                width: parent.width; height: 150
                Repeater {
                    model: ["cookie9", "clover4", "sunny", "flower", "softBurst"]
                    MaterialShape {
                        width: 70 + index * 6; height: width
                        x: 20 + index * (parent.width - 140) / 4; y: index % 2 ? 50 : 10
                        shape: modelData
                        color: [Style.c.primary, Style.c.tertiaryContainer, Style.c.secondaryContainer, Style.c.primaryContainer, Style.c.tertiary][index]
                        RotationAnimation on rotation { paused: running && !Frames.drawing; from: 0; to: index % 2 ? -360 : 360; duration: 16000 + index * 3000; loops: Animation.Infinite; running: welcomeDlg.visible && Style.motion }
                    }
                }
            }
            MText { width: parent.width; wrapMode: Text.Wrap; elide: Text.ElideNone; role: "bodyLarge"; color: Style.c.onSurfaceVariant
                text: (Library.folders.length ? "Strata is reading your Music folder now. " : "") + "Add more folders with Add Music, drop songs or music packs on the window, or find something new in Search & Download. Colours follow " + (Theme.kernora ? "Kernora" : "your desktop") + " (or the album cover — see Settings › Look)." }
        }
    }

    // Strata Sphere: pair a phone
    function sphere() { sphereDlg.open() }
    SphereDialog { id: sphereDlg }

    // ---------------------------------------------------------------- password (when the system has no prompt of its own to show)
    property var passFn: null
    property var passCancel: null
    function password(title, msg, fn, cancelFn) {
        passDlg.title = title; passDlg.message = msg; passField.text = ""; passFn = fn; passCancel = cancelFn || null; passDlg.open(); passField.forceActiveFocus()
    }
    MDialog {
        id: passDlg
        icon: "lock"
        acceptText: "Continue"
        onAccepted: if (root.passFn) root.passFn(passField.text)
        onRejected: if (root.passCancel) root.passCancel()
        Rectangle {
            width: parent.width; height: 56; radius: 8; color: "transparent"
            border.width: passField.activeFocus ? 2 : 1; border.color: passField.activeFocus ? Style.c.primary : Style.c.outline
            B.TextField {
                id: passField
                anchors.fill: parent; anchors.leftMargin: 12; anchors.rightMargin: 12
                echoMode: TextInput.Password; placeholderText: "Password"
                color: Style.c.onSurface; background: null; font.pixelSize: 16
                onAccepted: { var f = root.passFn; passDlg.close(); if (f) f(text) }
            }
        }
    }
    Connections { target: Sphere; function onPasswordNeeded(e) { root.password("Allow your phone through the firewall", e || "Strata needs your computer's password to open its connection ports.", function(pw) { Sphere.openFirewallWithPassword(pw) }) } }
    Connections { target: Updater
        function onChanged() { if (Updater.state === "password") root.password("Install the update", Updater.error || "Strata needs your computer's password to install it.", function(pw) { Updater.installWithPassword(pw) }, function() { Updater.cancelPassword() }) } }
}
