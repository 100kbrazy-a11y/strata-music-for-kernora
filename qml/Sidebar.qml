// The navigation drawer: search, the Add Music FAB, the library sections and your playlists. When the window is narrow
// it becomes a rail of icons. The chosen section's pill stretches in with a spring.
import QtQuick
import QtQuick.Controls.Basic as B
import Strata.Core
import "components"

Item {
    id: root
    property bool rail: false
    property string current: "home"
    function focusSearch() { if (root.rail) app.go("search"); searchInput.forceActiveFocus(); searchInput.selectAll() }
    function setSearch(t) { searchInput.text = t; searchInput.forceActiveFocus() }
    property string beforeSearch: "home"

    readonly property var sections: [
        { key: "home", icon: "home", text: "Home" },
        { key: "songs", icon: "music_note", text: "Songs" },
        { key: "albums", icon: "album", text: "Albums" },
        { key: "artists", icon: "artist", text: "Artists" },
        { key: "favorites", icon: "favorite", text: "Favorites" },
        { key: "playlists", icon: "queue_music", text: "Playlists" },
        { key: "youtube", icon: "travel_explore", text: "Search & Download", hidden: !YouTube.available },
        { key: "downloads", icon: "download", text: "Downloads", badge: YouTube.activeDownloads },
        { key: "replay", icon: "bar_chart", text: "Replay" }
    ]

    Column {
        id: top
        x: root.rail ? 12 : 16
        y: 16
        width: parent.width - x - 12
        spacing: 12

        // the app's own mark: a turning cookie with a note
        Row {
            spacing: 12
            height: 48
            MaterialShape {
                id: logo
                width: 44; height: 44
                shape: "cookie9"
                color: Style.c.primary
                anchors.verticalCenter: parent.verticalCenter
                RotationAnimation on rotation { paused: running && !Frames.drawing; from: 0; to: 360; duration: 24000; loops: Animation.Infinite; running: Player.playing && Style.motion }
                Icon { anchors.centerIn: parent; name: "music_note"; fill: true; size: 24; color: Style.c.onPrimary; rotation: -logo.rotation }
            }
            MText { visible: !root.rail; text: "Strata Music"; role: "titleLarge"; font.weight: Font.DemiBold; anchors.verticalCenter: parent.verticalCenter }
        }

        // search: a pill, like Kernora's settings search
        Rectangle {
            width: parent.width
            height: 56
            radius: 28
            color: Style.c.surfaceContainerHigh
            visible: !root.rail
            Icon { id: sIcon; x: 18; anchors.verticalCenter: parent.verticalCenter; name: "search"; color: Style.c.onSurfaceVariant }
            B.TextField {
                id: searchInput
                anchors.left: sIcon.right; anchors.leftMargin: 8
                anchors.right: clearBtn.left
                anchors.verticalCenter: parent.verticalCenter
                background: null
                font.family: Style.font; font.pixelSize: 16
                color: Style.c.onSurface
                placeholderText: app.section === "youtube" ? "Search YouTube Music or paste a link" : "Search your music"
                placeholderTextColor: Style.c.onSurfaceVariant
                selectionColor: Style.alpha(Style.c.primary, 0.35)
                onTextChanged: {
                    app.search = text
                    if (!activeFocus) return                       // (changed from elsewhere, e.g. "More on YouTube Music")
                    // on Search & Download the bar searches YouTube Music; anywhere else it opens Search, keeping the typing here
                    if (app.section === "youtube") return
                    if (text.length > 0 && app.section !== "search") { root.beforeSearch = app.section.indexOf(":") >= 0 ? "home" : app.section; app.go("search", undefined, true) }
                    else if (text.length === 0 && app.section === "search") app.go(root.beforeSearch, undefined, true)
                }
                Connections { target: app; function onSearchChanged() { if (searchInput.text !== app.search) searchInput.text = app.search } }
                Keys.onReturnPressed: app.searchSubmitted()
                Keys.onEnterPressed: app.searchSubmitted()
                Keys.onEscapePressed: { text = ""; focus = false }
            }
            IconButton { id: clearBtn; anchors.right: parent.right; anchors.rightMargin: 8; anchors.verticalCenter: parent.verticalCenter; icon: "close"; size: 36; visible: searchInput.text !== ""; onClicked: searchInput.text = "" }
        }
        IconButton { visible: root.rail; icon: "search"; size: 56; kind: "tonal"; anchors.horizontalCenter: parent.horizontalCenter; onClicked: app.go("search") }

        // Add Music: an extended FAB that turns into a round one on the rail
        Item {
            width: parent.width
            height: 56
            Rectangle {
                id: fab
                width: root.rail ? 56 : Math.min(parent.width, fabRow.implicitWidth + 40)
                height: 56
                anchors.horizontalCenter: root.rail ? parent.horizontalCenter : undefined
                radius: fabMouse.pressed ? 12 : 16
                color: Style.c.primaryContainer
                Behavior on radius { enabled: Style.motion; SpringAnimation { spring: Style.springFast.s; damping: Style.springFast.d; epsilon: 0.2 } }
                Behavior on width { NumberAnimation { duration: Style.medium; easing.type: Easing.BezierSpline; easing.bezierCurve: Style.easeInOut } }
                scale: fabMouse.pressed ? 0.95 : 1
                Behavior on scale { enabled: Style.motion; SpringAnimation { spring: Style.springFast.s; damping: Style.springFast.d; epsilon: 0.002 } }
                StateLayer { radius: parent.radius; color: Style.c.onPrimaryContainer; hovered: fabMouse.containsMouse; pressed: fabMouse.pressed }
                Row {
                    id: fabRow
                    anchors.centerIn: parent
                    spacing: 12
                    Icon { name: "add"; size: 24; color: Style.c.onPrimaryContainer; anchors.verticalCenter: parent.verticalCenter }
                    MText { visible: !root.rail; text: "Add Music"; role: "titleMedium"; color: Style.c.onPrimaryContainer; anchors.verticalCenter: parent.verticalCenter }
                }
                MouseArea { id: fabMouse; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: dialogs.addMusic() }
            }
        }
    }

    Flickable {
        id: navList
        anchors.top: top.bottom
        anchors.topMargin: 12
        anchors.bottom: bottomRow.top
        anchors.bottomMargin: 8
        width: parent.width
        contentHeight: navCol.implicitHeight
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        Column {
            id: navCol
            x: root.rail ? 12 : 12
            width: parent.width - x - 8
            spacing: 2
            Repeater {
                model: root.sections
                delegate: NavItem {
                    visible: !modelData.hidden
                    width: navCol.width
                    icon: modelData.icon
                    text: modelData.text
                    badge: modelData.badge || 0
                    rail: root.rail
                    active: root.current === modelData.key
                    onClicked: app.go(modelData.key)
                }
            }
            Item { width: 1; height: 12 }
            Item {
                visible: !root.rail && (Library.playlists.length > 0 || Library.smartPlaylists.length > 0)
                width: parent.width; height: 36
                MText { x: 16; anchors.verticalCenter: parent.verticalCenter; text: "PLAYLISTS"; role: "labelMedium"; color: Style.c.primary; font.letterSpacing: 1.2 }
                IconButton { anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; icon: "add"; size: 32; tip: "New playlist"; onClicked: dialogs.newPlaylist([]) }
            }
            Repeater {
                model: root.rail ? [] : Library.smartPlaylists
                delegate: NavItem {
                    width: navCol.width; small: true
                    icon: "wand_stars"; text: modelData.name
                    active: app.section === "smart:" + modelData.id
                    onClicked: { app.section = "smart:" + modelData.id; app.open("playlist", { playlistId: modelData.id }) }
                }
            }
            Repeater {
                model: root.rail ? [] : Library.playlists
                delegate: NavItem {
                    width: navCol.width; small: true
                    icon: "queue_music"; text: modelData.name
                    cover: modelData.covers.length ? modelData.covers[0] : ""
                    active: app.section === "pl:" + modelData.id
                    onClicked: { app.section = "pl:" + modelData.id; app.open("playlist", { playlistId: modelData.id }) }
                    // drop songs on a playlist in the sidebar
                    DropArea {
                        anchors.fill: parent
                        keys: ["strata/songs"]
                        onDropped: (d) => { var ids = d.getDataAsString("strata/songs").split(","); var n = Library.addToPlaylist(modelData.id, ids); app.toast(n ? "Added " + Style.plural(n, "song") + " to “" + modelData.name + "”" : "Already in “" + modelData.name + "”") }
                    }
                }
            }
        }
    }

    Row {
        id: bottomRow
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 16
        x: root.rail ? (parent.width - width) / 2 : 16
        spacing: 4
        IconButton { icon: "settings"; size: 48; tipAbove: true; toggle: true; selected: root.current === "settings"; tip: "Settings"; onClicked: app.go("settings") }
        IconButton { visible: Library.scanning; icon: "refresh"; size: 48; tipAbove: true; tip: Library.scanStatus
            RotationAnimation on rotation { paused: running && !Frames.drawing; from: 0; to: 360; duration: 1200; loops: Animation.Infinite; running: Library.scanning } }
        IconButton { visible: Updater.state === "available"; icon: "update"; kind: "tonal"; size: 48; tipAbove: true; tip: "Update to " + Updater.latest; onClicked: app.go("settings", { page: "updates" }) }
    }
}
