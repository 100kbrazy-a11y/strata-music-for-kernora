// A YouTube Music result: thumbnail, title and details, and what you can do (play now, download, or open).
import QtQuick
import Strata.Core
import "."

Item {
    id: root
    property var item: ({})
    readonly property string have: item.kind === "song" || !item.kind ? (YouTube.downloads.length >= 0 && Library.revision >= 0 ? YouTube.libraryIdFor(item.id) : "") : ""
    readonly property var job: { var d = YouTube.downloads; for (var i = 0; i < d.length; ++i) if (d[i].id === item.id) return d[i]; return null }
    signal open()
    signal menu(real x, real y)        // artists: clicking shows what you can do instead of opening a page
    function act(mx, my, from) { if (item.kind === "artist") { var p = from.mapToItem(null, mx, my); root.menu(p.x, p.y) } else root.open() }
    height: 68
    Rectangle { anchors.fill: parent; anchors.leftMargin: 4; anchors.rightMargin: 4; radius: 14; color: "transparent"
        StateLayer { radius: 14; hovered: m.containsMouse; pressed: m.pressed } }
    Cover {
        id: th
        x: 16; width: 52; height: 52
        anchors.verticalCenter: parent.verticalCenter
        shape: root.item.kind === "artist" ? "circle" : ""
        radius: 10
        source: root.item.thumb || ""
        placeholder: root.item.kind === "artist" ? "artist" : root.item.kind === "album" ? "album" : root.item.kind === "playlist" ? "queue_music" : "music_note"
    }
    Column {
        anchors.left: th.right; anchors.leftMargin: 16
        anchors.right: acts.left; anchors.rightMargin: 12
        anchors.verticalCenter: parent.verticalCenter
        spacing: 2
        MText { width: parent.width; text: root.item.title || ""; role: "bodyLarge" }
        MText { width: parent.width; text: root.job && root.job.state !== "done" ? (root.job.state === "failed" ? "Failed: " + root.job.error : root.job.state === "downloading" ? "Downloading " + Math.round(root.job.progress * 100) + "%" : root.job.state === "finding" ? "Asking YouTube…" : root.job.state === "saving" ? "Saving…" : "Waiting…") : root.have ? "In your library" : (root.item.sub || root.item.artist || ""); role: "bodyMedium"; color: root.job && root.job.state === "failed" ? Style.c.error : root.have ? Style.c.primary : Style.c.onSurfaceVariant }
    }
    Row {
        id: acts
        anchors.right: parent.right; anchors.rightMargin: 12
        anchors.verticalCenter: parent.verticalCenter
        spacing: 4
        LoadingIndicator { visible: !!root.job && root.job.state !== "done" && root.job.state !== "failed"; size: 32; anchors.verticalCenter: parent.verticalCenter }
        IconButton { visible: root.item.kind === "song"; icon: "play_arrow"; iconFill: true; kind: "tonal"; tip: root.have ? "Play" : "Download and play"; onClicked: YouTube.playNow(root.item); anchors.verticalCenter: parent.verticalCenter }
        IconButton { visible: root.item.kind === "song" && !root.have; icon: root.job && root.job.state === "failed" ? "refresh" : "download"; tip: "Download"; enabled: !root.job || root.job.state === "failed"; onClicked: root.job ? YouTube.retry(root.item.id) : YouTube.download([root.item]); anchors.verticalCenter: parent.verticalCenter }
        IconButton { id: openBtn; visible: root.item.kind !== "song"; icon: root.item.kind === "artist" ? "more_vert" : "chevron_right"; onClicked: root.act(openBtn.width / 2, openBtn.height, openBtn); anchors.verticalCenter: parent.verticalCenter }
    }
    MouseArea { id: m; anchors.fill: parent; z: -1; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
        onClicked: (ev) => root.item.kind === "song" ? (root.have ? Player.playSong(root.have) : YouTube.playNow(root.item)) : root.act(ev.x, ev.y, m) }
}
