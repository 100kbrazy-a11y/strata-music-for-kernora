// One song in a list: cover, title, artist (and album), the heart, duration and a menu button.
// The playing song gets an animated equalizer and the primary colour.
import QtQuick
import Strata.Core
import "."

Item {
    id: root
    property string songId
    property string title
    property string artist
    property string album
    property string cover
    property real duration
    property bool liked
    property int number: 0              // album pages: the track number instead of the cover
    property bool showAlbum: true
    property bool selected: false
    property bool showCover: Prefs.listCovers
    readonly property bool current: songId === Player.currentId
    property var dragIds: [songId]
    property string path: ""
    signal play()
    signal menu(real x, real y)
    signal select(int modifiers)
    height: Style.compact ? 52 : 64

    Rectangle {
        anchors.fill: parent
        anchors.leftMargin: 4; anchors.rightMargin: 4
        radius: root.current ? 20 : 12
        color: root.selected ? Style.c.secondaryContainer : root.current ? Style.alpha(Style.c.primaryContainer, 0.55) : "transparent"
        Behavior on radius { NumberAnimation { duration: Style.medium; easing.type: Easing.BezierSpline; easing.bezierCurve: Style.easeInOut } }
        StateLayer { radius: parent.radius; hovered: mouse.containsMouse; pressed: mouse.pressed }
    }
    Item {
        id: lead
        x: 16
        width: root.number > 0 || !root.showCover ? 32 : (Style.compact ? 36 : 44)
        height: width
        anchors.verticalCenter: parent.verticalCenter
        Cover {
            anchors.fill: parent
            visible: root.number === 0 && root.showCover
            source: root.cover
            radius: root.current ? width / 2 : 10
            shape: root.current && Prefs.motion ? "cookie9" : ""
            RotationAnimation on rotation { paused: running && !Frames.drawing; running: root.current && Player.playing && Style.motion && parent.visible; from: 0; to: 360; duration: 9000; loops: Animation.Infinite }
            rotation: 0
        }
        MText {
            visible: root.number > 0 && !root.current
            anchors.centerIn: parent
            text: root.number
            role: "bodyLarge"
            color: Style.c.onSurfaceVariant
        }
        Row {   // a small dancing equalizer on the playing song (track numbers / no covers)
            visible: root.current && (root.number > 0 || !root.showCover)
            anchors.centerIn: parent
            spacing: 2
            Repeater {
                model: 3
                Rectangle {
                    width: 4; radius: 2
                    color: Style.c.primary
                    anchors.bottom: parent.bottom
                    height: 6
                    SequentialAnimation on height {
                        running: Player.playing && Style.motion && root.current
                        loops: Animation.Infinite
                        NumberAnimation { to: 16 - index * 3; duration: 260 + index * 90; easing.type: Easing.InOutSine }
                        NumberAnimation { to: 5; duration: 300 + index * 70; easing.type: Easing.InOutSine }
                    }
                }
            }
        }
    }
    Column {
        anchors.left: lead.right
        anchors.leftMargin: 16
        anchors.right: trail.left
        anchors.rightMargin: 12
        anchors.verticalCenter: parent.verticalCenter
        spacing: 2
        MText {
            width: parent.width
            text: root.title
            role: "bodyLarge"
            font.weight: root.current ? Font.DemiBold : Font.Normal
            color: root.current ? Style.c.primary : Style.c.onSurface
        }
        MText {
            width: parent.width
            text: root.showAlbum && root.album ? root.artist + "  ·  " + root.album : root.artist
            role: "bodyMedium"
            color: Style.c.onSurfaceVariant
        }
    }
    Row {
        id: trail
        anchors.right: parent.right
        anchors.rightMargin: 12
        anchors.verticalCenter: parent.verticalCenter
        spacing: 4
        IconButton {
            icon: "favorite"; iconFill: root.liked; size: 36
            tint: root.liked ? Style.c.primary : Style.c.onSurfaceVariant
            opacity: root.liked || mouse.containsMouse || hovered ? 1 : 0
            property bool hovered: false
            onClicked: Library.toggleLike(root.songId)
            anchors.verticalCenter: parent.verticalCenter
        }
        MText { text: Style.time(root.duration); role: "bodyMedium"; color: Style.c.onSurfaceVariant; width: 44; horizontalAlignment: Text.AlignRight; anchors.verticalCenter: parent.verticalCenter }
        IconButton { id: more; icon: "more_vert"; size: 36; anchors.verticalCenter: parent.verticalCenter
            onClicked: { var p = more.mapToItem(null, 0, more.height); root.menu(p.x - 200, p.y) } }
    }
    // drag songs onto a playlist in the sidebar, or out into the file manager
    Item {
        id: dragProxy
        Drag.dragType: Drag.Automatic
        Drag.supportedActions: Qt.CopyAction
        Drag.mimeData: ({ "strata/songs": root.dragIds.join(","), "text/uri-list": root.path ? "file://" + root.path : "" })
        Drag.onDragFinished: mouse.dragging = false
    }
    MouseArea {
        id: mouse
        anchors.fill: parent
        z: -1
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        cursorShape: Qt.PointingHandCursor
        property point start
        property bool dragging: false
        onPressed: (m) => { start = Qt.point(m.x, m.y) }
        onPositionChanged: (m) => {
            if (pressed && !dragging && Math.abs(m.y - start.y) + Math.abs(m.x - start.x) > 14) { dragging = true; dragProxy.Drag.active = true }
        }
        onReleased: { if (dragging) { dragProxy.Drag.active = false; dragging = false } }
        onClicked: (m) => {
            if (m.button === Qt.RightButton) { var p = mapToItem(null, m.x, m.y); root.menu(p.x, p.y) }
            else if (m.modifiers & (Qt.ControlModifier | Qt.ShiftModifier)) root.select(m.modifiers)
            else root.play()
        }
    }
}
