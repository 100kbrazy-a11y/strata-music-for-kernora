// Synced lyrics: the line being sung sits a third of the way down, bigger and bright, and each word lights up as it's
// sung. Scroll to look around (it comes back by itself), click a line to jump there.
import QtQuick
import Strata.Core
import "../components"

Item {
    id: root
    property bool active: true
    property var cs: Theme.cover
    readonly property real pos: Player.position + Lyrics.offset
    readonly property int current: Lyrics.status === "synced" ? Lyrics.indexAt(Player.position) : -1
    property bool userScrolling: false
    Timer { id: backTimer; interval: 4000; onTriggered: root.userScrolling = false }

    ListView {
        id: list
        anchors.fill: parent
        visible: Lyrics.status === "synced"
        model: Lyrics.lines
        clip: true
        spacing: Math.round(Prefs.lyricsSize * 0.55)
        // the sung line glides to a third of the way down
        function follow() {
            if (root.userScrolling || root.current < 0) return
            var it = list.itemAtIndex(root.current)
            if (!it) { list.positionViewAtIndex(root.current, ListView.Center); return }
            glide.to = Math.max(list.originY, it.y - list.height * 0.3)
            glide.restart()
        }
        NumberAnimation { id: glide; target: list; property: "contentY"; duration: Style.motion ? 650 : 0; easing.type: Easing.BezierSpline; easing.bezierCurve: Style.easeOut }
        Connections { target: root; function onCurrentChanged() { list.follow() } function onUserScrollingChanged() { if (!root.userScrolling) list.follow() } }
        onHeightChanged: follow()
        onCountChanged: Qt.callLater(follow)
        header: Item { width: 1; height: list.height * 0.3 }
        footer: Item { width: 1; height: list.height * 0.6 }
        onMovementStarted: { root.userScrolling = true; backTimer.stop() }
        onMovementEnded: backTimer.restart()
        delegate: Item {
            id: line
            width: ListView.view.width
            height: flow.implicitHeight + 8
            readonly property bool on: index === root.current
            readonly property bool past: index < root.current
            scale: on ? 1.0 : 0.94
            transformOrigin: Prefs.lyricsAlign === "center" ? Item.Center : Item.Left
            Behavior on scale { enabled: Style.motion; SpringAnimation { spring: Style.springSpatial.s; damping: Style.springSpatial.d; epsilon: 0.002 } }
            opacity: on ? 1 : (past ? Prefs.lyricsDim * 0.9 : Prefs.lyricsDim)
            Behavior on opacity { NumberAnimation { duration: Style.medium; easing.type: Easing.BezierSpline; easing.bezierCurve: Style.easeOut } }
            Flow {
                id: flow
                width: parent.width
                spacing: Prefs.lyricsSize * 0.28
                layoutDirection: Qt.LeftToRight
                Repeater {
                    model: modelData.words
                    delegate: Item {
                        readonly property real prog: !line.on || !Prefs.lyricsWordHighlight ? (line.past || line.on ? 1 : 0) : Math.max(0, Math.min(1, (root.pos - modelData.t) / Math.max(0.05, modelData.e - modelData.t)))
                        width: base.implicitWidth
                        height: base.implicitHeight
                        MText { id: base; text: modelData.w; font.pixelSize: Prefs.lyricsSize; font.weight: Font.Bold; color: Style.alpha(root.cs.onSurface, line.on ? 0.38 : 1); elide: Text.ElideNone }
                        Item {
                            width: base.width * parent.prog
                            height: base.height
                            clip: true
                            visible: line.on
                            MText { text: modelData.w; font.pixelSize: Prefs.lyricsSize; font.weight: Font.Bold; color: root.cs.onSurface; elide: Text.ElideNone }
                        }
                    }
                }
            }
            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: { Player.seek(Math.max(0, modelData.t - Lyrics.offset)); root.userScrolling = false } }
        }
        // centre the text when asked
        Component.onCompleted: {}
    }
    Flickable {
        anchors.fill: parent
        visible: Lyrics.status === "plain"
        contentHeight: plain.implicitHeight + 200
        clip: true
        MText { id: plain; y: 40; width: parent.width; text: Lyrics.plain; font.pixelSize: Prefs.lyricsSize * 0.8; font.weight: Font.Bold; color: root.cs.onSurface; wrapMode: Text.Wrap; elide: Text.ElideNone; lineHeight: 1.35; opacity: 0.9 }
    }
    Column {
        anchors.centerIn: parent
        spacing: 16
        visible: Lyrics.status !== "synced" && Lyrics.status !== "plain"
        LoadingIndicator { anchors.horizontalCenter: parent.horizontalCenter; visible: Lyrics.status === "loading"; size: 64; color: root.cs.primary }
        MaterialShape {
            visible: Lyrics.status === "instrumental" || Lyrics.status === "none" || Lyrics.status === "offline"
            anchors.horizontalCenter: parent.horizontalCenter
            width: 120; height: 120; shape: Lyrics.status === "instrumental" ? "sunny" : "clover4"; color: root.cs.primaryContainer
            Icon { anchors.centerIn: parent; name: Lyrics.status === "instrumental" ? "music_note" : "lyrics"; size: 48; color: root.cs.onPrimaryContainer }
            RotationAnimation on rotation { paused: running && !Frames.drawing; from: 0; to: 360; duration: 20000; loops: Animation.Infinite; running: Style.motion && parent.visible && root.active }
        }
        MText { anchors.horizontalCenter: parent.horizontalCenter; text: Lyrics.status === "instrumental" ? "Instrumental" : Lyrics.status === "offline" ? "Can't look up lyrics while offline" : Lyrics.status === "loading" ? "Finding the lyrics…" : "No lyrics for this song"; role: "headlineSmall"; color: root.cs.onSurface }
        MButton { anchors.horizontalCenter: parent.horizontalCenter; visible: Lyrics.status === "none" || Lyrics.status === "offline"; text: "Find lyrics"; icon: "manage_search"; kind: "tonal"; container: root.cs.secondaryContainer; onContainer: root.cs.onSecondaryContainer; onClicked: dialogs.lyricsSearch() }
    }
}
