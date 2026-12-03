// The player's Artist page: the artist's picture in a big shape, and their music in your library.
import QtQuick
import Strata.Core
import "../components"

Item {
    id: root
    property var cs: Theme.cover
    property bool active: false      // on screen (or sliding in)
    property bool settled: false     // landed on: safe to do the heavy lookup now
    readonly property string name: Player.current.artistKey || ""
    // looked up once per artist, after the slide has finished, and kept when you leave (it used to be thrown away and
    // rebuilt on every visit, scanning the whole library at the start of each swipe)
    property var info: ({})
    property string infoFor: ""
    function refresh() { if (name && infoFor !== name) { info = Library.artistInfo(name); infoFor = name } }
    onSettledChanged: if (settled) Qt.callLater(refresh)
    Connections { target: Library; function onChanged() { root.infoFor = ""; if (root.settled) Qt.callLater(root.refresh) } }
    property string pic: ""
    onNameChanged: { if (settled) Qt.callLater(refresh); pic = ""; if (name) Online.artistPicture(name, function(p) { if (Player.current.artistKey === root.name) root.pic = p }) }
    Component.onCompleted: if (name) Online.artistPicture(name, function(p) { root.pic = p })
    Row {
        anchors.fill: parent
        anchors.margins: 48
        spacing: 48
        Column {
            width: Math.min(380, parent.width * 0.4)
            anchors.verticalCenter: parent.verticalCenter
            spacing: 20
            Cover { width: parent.width; height: width; source: root.pic !== "" ? root.pic : (Player.current.cover || ""); shape: Style.shapeFor(root.name); placeholder: "artist"; tint: root.cs.tertiaryContainer; onTint: root.cs.onTertiaryContainer
                RotationAnimation on rotation { paused: running && !Frames.drawing; from: 0; to: 360; duration: 60000; loops: Animation.Infinite; running: root.active && Style.motion } }
            MText { width: parent.width; text: root.name; role: "displaySmall"; font.weight: Font.DemiBold; color: root.cs.onSurface; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap }
            MText { width: parent.width; text: Style.plural(root.info.count || 0, "song") + " in your library"; role: "bodyLarge"; color: root.cs.onSurfaceVariant; horizontalAlignment: Text.AlignHCenter }
            Row {
                anchors.horizontalCenter: parent.horizontalCenter; spacing: 8
                MButton { text: "Play all"; icon: "shuffle"; accent: root.cs.primary; onAccent: root.cs.onPrimary; onClicked: Player.playSongs(root.info.ids, 0, root.name, true) }
                MButton { text: "Open"; icon: "open_in_new"; kind: "tonal"; container: root.cs.secondaryContainer; onContainer: root.cs.onSecondaryContainer; onClicked: { fullPlayer.closeRequested(); app.openArtist(root.name) } }
            }
        }
        Flickable {
            width: parent.width - Math.min(380, parent.width * 0.4) - 48
            height: parent.height
            contentHeight: rc.implicitHeight
            clip: true
            Column {
                id: rc
                width: parent.width
                spacing: 8
                MText { text: "Top songs"; role: "titleLarge"; color: root.cs.onSurface; height: 40 }
                Repeater {
                    model: (root.info.top || []).slice(0, 6)
                    delegate: Item {
                        width: rc.width; height: 60
                        property var s: Library.get(modelData)
                        Cover { id: c; width: 44; height: 44; anchors.verticalCenter: parent.verticalCenter; source: s.cover || ""; radius: modelData === Player.currentId ? 22 : 10 }
                        Column { anchors.left: c.right; anchors.leftMargin: 14; anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter
                            MText { width: parent.width; text: s.title || ""; role: "bodyLarge"; color: modelData === Player.currentId ? root.cs.primary : root.cs.onSurface }
                            MText { width: parent.width; text: (s.album || "") + " · " + (s.plays || 0) + " plays"; role: "bodySmall"; color: root.cs.onSurfaceVariant } }
                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: Player.playSongs(root.info.top, index, root.name) }
                    }
                }
                Item { width: 1; height: 12 }
                MText { text: "Albums"; role: "titleLarge"; color: root.cs.onSurface; height: 40; visible: (root.info.albums || []).length > 0 }
                Flow {
                    width: parent.width; spacing: 16
                    Repeater {
                        model: root.info.albums || []
                        delegate: Column {
                            spacing: 6
                            Cover { width: 120; height: 120; source: modelData.cover; shape: "squircle"
                                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: Player.playSongs(Library.idsOf("album:" + modelData.key), 0, modelData.title) } }
                            MText { width: 120; text: modelData.title; role: "labelLarge"; color: root.cs.onSurface }
                            MText { width: 120; text: modelData.year || ""; role: "bodySmall"; color: root.cs.onSurfaceVariant }
                        }
                    }
                }
            }
        }
    }
}
