// The floating media bar: what's playing, the controls and a wavy seek bar. Click the song to open the full player.
import QtQuick
import Strata.Core
import "components"

Item {
    id: root
    signal openPlayer()
    signal openQueue()
    height: 88
    readonly property bool roomy: width > 820

    // soft shadow
    Rectangle { anchors.fill: bar; anchors.topMargin: 6; anchors.bottomMargin: -6; radius: bar.radius; color: "#000000"; opacity: 0.18 }
    Rectangle { anchors.fill: bar; anchors.margins: -2; anchors.topMargin: 4; anchors.bottomMargin: -10; radius: bar.radius + 2; color: "#000000"; opacity: 0.08 }

    Rectangle {
        id: bar
        anchors.fill: parent
        radius: 32
        color: Style.c.surfaceContainerHighest
        Behavior on color { ColorAnimation { duration: Style.ms(400); easing.type: Easing.BezierSpline; easing.bezierCurve: Style.easeInOut } }
        border.width: 1
        border.color: Style.alpha(Style.c.outlineVariant, 0.4)

        // the bar is a surface of its own: the pointer over it lights it up gently and never reaches the rows behind
        MouseArea { anchors.fill: parent; hoverEnabled: true; acceptedButtons: Qt.AllButtons; onWheel: (w) => w.accepted = true }
        HoverHandler { id: barHover }
        Rectangle {
            anchors.fill: parent; radius: parent.radius; color: Style.c.onSurface
            opacity: barHover.hovered ? 0.06 : 0
            Behavior on opacity { NumberAnimation { duration: Style.fast; easing.type: Easing.BezierSpline; easing.bezierCurve: Style.easeOut } }
        }

        Item {
            id: songArea
            x: 12
            width: Math.min(root.roomy ? 300 : 220, parent.width * 0.34)
            height: parent.height
            Cover {
                id: cover
                width: 64; height: 64
                anchors.verticalCenter: parent.verticalCenter
                source: Player.current.cover || ""
                shape: Prefs.coverShape
                RotationAnimation on rotation { paused: running && !Frames.drawing; from: 0; to: 360; duration: 20000; loops: Animation.Infinite; running: Player.playing && Prefs.spinCover && Style.motion }
            }
            Column {
                anchors.left: cover.right; anchors.leftMargin: 14
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                spacing: 2
                MText { width: parent.width; text: Player.current.title || ""; role: "titleMedium" }
                MText { width: parent.width; text: Player.current.artist || ""; role: "bodyMedium"; color: Style.c.onSurfaceVariant }
            }
            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: root.openPlayer() }
        }

        Row {
            id: controls
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.horizontalCenterOffset: root.roomy ? 0 : 40
            y: 10
            spacing: 8
            IconButton { visible: root.roomy; icon: "shuffle"; size: 40; toggle: true; selected: Player.shuffle; onClicked: Player.shuffle = !Player.shuffle; anchors.verticalCenter: parent.verticalCenter; tip: "Shuffle" }
            IconButton { icon: "skip_previous"; iconFill: true; size: 44; kind: "tonal"; wide: true; onClicked: Player.previous(); anchors.verticalCenter: parent.verticalCenter }
            PlayButton { size: 56; onClicked: Player.toggle(); anchors.verticalCenter: parent.verticalCenter }
            IconButton { icon: "skip_next"; iconFill: true; size: 44; kind: "tonal"; wide: true; onClicked: Player.next(); anchors.verticalCenter: parent.verticalCenter }
            IconButton { visible: root.roomy; icon: Player.repeat === 2 ? "repeat_one" : "repeat"; size: 40; toggle: true; selected: Player.repeat > 0; onClicked: Player.cycleRepeat(); anchors.verticalCenter: parent.verticalCenter; tip: "Repeat" }
        }

        Row {
            id: progressRow
            anchors.horizontalCenter: controls.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 4
            spacing: 10
            visible: root.roomy
            MText { text: Style.time(seek.shown); role: "labelMedium"; color: Style.c.onSurfaceVariant; anchors.verticalCenter: parent.verticalCenter; width: 40; horizontalAlignment: Text.AlignRight }
            WavySeek {
                id: seek
                width: Math.min(360, bar.width - songArea.width - right.width - 140)
                height: 20
                value: Player.position
                duration: Player.duration
                playing: Player.playing
                wavy: Prefs.wavySeek
                thickness: 4
                onSeek: (s) => Player.seek(s)
            }
            MText { text: Prefs.remainingTime ? "-" + Style.time(Player.duration - seek.shown) : Style.time(Player.duration); role: "labelMedium"; color: Style.c.onSurfaceVariant; anchors.verticalCenter: parent.verticalCenter; width: 40
                MouseArea { anchors.fill: parent; onClicked: Prefs.remainingTime = !Prefs.remainingTime } }
        }

        Row {
            id: right
            anchors.right: parent.right
            anchors.rightMargin: 16
            anchors.verticalCenter: parent.verticalCenter
            spacing: 2
            IconButton { icon: "favorite"; iconFill: Player.current.liked === true; tint: Player.current.liked ? Style.c.primary : Style.c.onSurfaceVariant; size: 40; onClicked: Library.toggleLike(Player.currentId); tip: "Favorite"; anchors.verticalCenter: parent.verticalCenter }
            IconButton { visible: root.width > 700; icon: "lyrics"; size: 40; tip: "Lyrics"; anchors.verticalCenter: parent.verticalCenter
                onClicked: { fullPlayer.page = "lyrics"; root.openPlayer() } }
            IconButton { icon: Sphere.activePhone !== "" ? "mobile_sound" : "devices"; size: 40; toggle: true; selected: Sphere.activePhone !== ""; tip: Sphere.activePhone !== "" ? "Connected to " + Sphere.activePhone : "Strata Sphere: pair your phone"; onClicked: dialogs.sphere(); anchors.verticalCenter: parent.verticalCenter }
            IconButton { icon: "queue_music"; size: 40; toggle: true; selected: app.queueOpen; tip: "Up Next"; onClicked: root.openQueue(); anchors.verticalCenter: parent.verticalCenter }
            Item {
                visible: root.width > 1100
                width: 140; height: 40
                anchors.verticalCenter: parent.verticalCenter
                IconButton { id: volIcon; icon: Player.volume === 0 ? "volume_off" : Player.volume < 0.5 ? "volume_down" : "volume_up"; size: 40; anchors.verticalCenter: parent.verticalCenter
                    property real before: 0.8
                    onClicked: { if (Player.volume > 0) { before = Player.volume; Player.volume = 0 } else Player.volume = before } }
                MSlider { anchors.left: volIcon.right; anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; trackHeight: 8; value: Player.volume; onMoved: (v) => Player.volume = v }
            }
            IconButton { icon: "keyboard_arrow_up"; size: 40; kind: "tonal"; tip: "Open the player"; onClicked: root.openPlayer(); anchors.verticalCenter: parent.verticalCenter }
        }

        WavySeek {   // narrow windows: a thin seek line along the bottom
            visible: !root.roomy
            anchors.left: parent.left; anchors.right: parent.right
            anchors.leftMargin: 28; anchors.rightMargin: 28
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 2
            height: 14
            thickness: 3
            value: Player.position; duration: Player.duration; playing: Player.playing; wavy: Prefs.wavySeek
            onSeek: (s) => Player.seek(s)
        }
    }
}
