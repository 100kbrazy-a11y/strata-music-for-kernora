// The Now Playing page: the cover in a big shape that turns while music plays and morphs into a new shape for every
// song, the song's name, a thick wavy seek bar and the expressive controls.
import QtQuick
import Strata.Core
import "../components"

Item {
    id: root
    property var cs: Theme.cover
    property bool active: true
    readonly property bool wide: width > height * 1.25

    // every new song gets the next shape: the cover morphs into it
    property int shapeStep: 0
    readonly property var shapes: [Prefs.coverShape, "cookie12", "clover8", "flower", "softBurst", "cookie7", "sunny", "puffy"]
    Connections { target: Player; function onCurrentChanged() { if (Style.motion) { morphAnim.restart() } } }

    Item {
        id: art
        width: root.wide ? Math.min(root.height - 60, root.width * 0.42) : Math.min(root.width - 120, root.height * 0.48)
        height: width
        x: root.wide ? root.width * 0.27 - width / 2 : (root.width - width) / 2
        y: root.wide ? (root.height - height) / 2 - 10 : 20
        Cover {
            id: cover
            anchors.fill: parent
            source: Player.current.cover || ""
            shape: Prefs.coverShape
            tint: root.cs.primaryContainer
            onTint: root.cs.onPrimaryContainer
            scale: Player.playing ? 1 : 0.9
            Behavior on scale { enabled: Style.motion; SpringAnimation { spring: Style.springSlow.s; damping: Style.springSlow.d; epsilon: 0.001 } }
            RotationAnimation on rotation { paused: running && !Frames.drawing; from: 0; to: 360; duration: 32000; loops: Animation.Infinite; running: Player.playing && Prefs.spinCover && Style.motion && root.active }
        }
        // a quick bounce of shapes when the song changes
        SequentialAnimation {
            id: morphAnim
            NumberAnimation { target: cover; property: "scale"; to: 0.82; duration: 140; easing.type: Easing.InCubic }
            NumberAnimation { target: cover; property: "scale"; to: Player.playing ? 1 : 0.9; duration: 520; easing.type: Easing.OutBack; easing.overshoot: 2 }
        }
    }

    Column {
        id: info
        width: root.wide ? root.width * 0.42 : Math.min(640, root.width - 96)
        x: root.wide ? root.width * 0.52 : (root.width - width) / 2
        y: root.wide ? (root.height - height) / 2 - 10 : art.y + art.height + 28
        spacing: 14

        Item {
            width: parent.width; height: titleCol.implicitHeight
            Column {
                id: titleCol
                width: parent.width - 64
                spacing: 4
                MText { width: parent.width; text: Player.current.title || ""; role: (Player.current.title || "").length > 28 ? "headlineLarge" : "displaySmall"; font.weight: Font.DemiBold; color: root.cs.onSurface; wrapMode: Text.Wrap; maximumLineCount: 2 }
                MText {
                    width: parent.width; text: Player.current.artist || ""; role: "titleLarge"; color: root.cs.primary
                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: { fullPlayer.closeRequested(); app.openArtist(Player.current.artistKey) } }
                }
                MText {
                    width: parent.width; text: [Player.current.album, Player.current.year].filter(function(x) { return !!x }).join(" · "); role: "bodyLarge"; color: root.cs.onSurfaceVariant
                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: { fullPlayer.closeRequested(); app.openAlbum(Player.current.albumKey) } }
                }
            }
            IconButton {
                anchors.right: parent.right; anchors.top: parent.top
                icon: "favorite"; iconFill: Player.current.liked === true; size: 56
                kind: "tonal"
                toggle: true; selected: Player.current.liked === true
                onClicked: Library.toggleLike(Player.currentId)
            }
        }
        Item { width: 1; height: 8 }
        WavySeek {
            id: seek
            width: parent.width; height: 36
            value: Player.position; duration: Player.duration; playing: Player.playing; wavy: Prefs.wavySeek
            thickness: 8
            activeColor: root.cs.primary
            trackColor: Style.alpha(root.cs.onSurface, 0.2)
            onSeek: (s) => Player.seek(s)
        }
        Item {
            width: parent.width; height: 20
            MText { text: Style.time(seek.shown); role: "labelLarge"; color: root.cs.onSurfaceVariant }
            MText { anchors.right: parent.right; text: Prefs.remainingTime ? "-" + Style.time(Player.duration - seek.shown) : Style.time(Player.duration); role: "labelLarge"; color: root.cs.onSurfaceVariant
                MouseArea { anchors.fill: parent; onClicked: Prefs.remainingTime = !Prefs.remainingTime } }
        }
        // the big expressive controls: a button group where the play button is the hero
        Row {
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: 10
            IconButton { icon: "shuffle"; size: 52; toggle: true; selected: Player.shuffle; tint: root.cs.onSurfaceVariant; selectedTint: root.cs.primary; onClicked: Player.shuffle = !Player.shuffle; anchors.verticalCenter: parent.verticalCenter; tip: "Shuffle" }
            BigButton { icon: "skip_previous"; cs: root.cs; onClicked: Player.previous(); anchors.verticalCenter: parent.verticalCenter }
            PlayButton { size: 104; color: root.cs.primary; iconColor: root.cs.onPrimary; onClicked: Player.toggle(); anchors.verticalCenter: parent.verticalCenter }
            BigButton { icon: "skip_next"; cs: root.cs; onClicked: Player.next(); anchors.verticalCenter: parent.verticalCenter }
            IconButton { icon: Player.repeat === 2 ? "repeat_one" : "repeat"; size: 52; toggle: true; selected: Player.repeat > 0; tint: root.cs.onSurfaceVariant; selectedTint: root.cs.primary; onClicked: Player.cycleRepeat(); anchors.verticalCenter: parent.verticalCenter; tip: "Repeat" }
        }
        Item { width: 1; height: 4 }
        Row {
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: 8
            Chip { cs: root.cs; text: Player.speed === 1 ? "1×" : Player.speed.toFixed(2) + "×"; icon: "speed"; filter: false; selected: Player.speed !== 1; onClicked: { var p = mapToItem(null, 0, height); speedPop.openAt(p.x, p.y) } }
            Chip { cs: root.cs; text: Player.sleepAtEnd ? "End of song" : Player.sleepMinutesLeft ? Player.sleepMinutesLeft + " min" : "Sleep"; icon: "bedtime"; filter: false; selected: Player.sleepAtEnd || Player.sleepMinutesLeft > 0; onClicked: { var p = mapToItem(null, 0, height); menu.show(dialogs.sleepItems(), p.x, p.y, app.contentItem) } }
            Chip { cs: root.cs; text: Prefs.eqOn ? Prefs.eqPreset : "EQ"; icon: "equalizer"; filter: false; selected: Prefs.eqOn; onClicked: { var p = mapToItem(null, 0, height); menu.show(Player.eqPresets().map(function(e) { return { text: e.name, checked: Prefs.eqOn && Prefs.eqPreset === e.name, run: function() { Prefs.eqPreset = e.name; Prefs.eqGains = e.gains; Prefs.eqOn = e.name !== "Flat" } } }).concat([{ separator: true }, { text: "Turn off", icon: "close", run: function() { Prefs.eqOn = false } }]), p.x, p.y, app.contentItem) } }
            Item {
                width: 200; height: 40
                Icon { id: vi; name: Player.volume === 0 ? "volume_off" : "volume_up"; color: root.cs.onSurfaceVariant; anchors.verticalCenter: parent.verticalCenter }
                MSlider { anchors.left: vi.right; anchors.leftMargin: 8; anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; trackHeight: 10; value: Player.volume; activeColor: root.cs.primary; inactiveColor: root.cs.secondaryContainer; onMoved: (v) => Player.volume = v }
            }
        }
    }

    // speed: an expressive slider in a small sheet
    Rectangle {
        id: speedPop
        visible: opacity > 0
        opacity: 0
        z: 20
        width: 340; height: 150; radius: 28
        color: root.cs.surfaceContainerHigh
        function openAt(px, py) { var p = root.mapFromItem(null, px, py); x = Math.min(root.width - width - 16, p.x); y = Math.max(16, p.y - height - 60); opacity = 1 }
        Behavior on opacity { NumberAnimation { duration: Style.fast; easing.type: Easing.BezierSpline; easing.bezierCurve: Style.easeOut } }
        MText { x: 24; y: 20; text: "Speed  " + Player.speed.toFixed(2) + "×"; role: "titleMedium"; color: root.cs.onSurface }
        IconButton { anchors.right: parent.right; anchors.rightMargin: 12; y: 12; icon: "close"; size: 36; tint: root.cs.onSurfaceVariant; onClicked: speedPop.opacity = 0 }
        MSlider { x: 24; y: 56; width: parent.width - 48; from: 0.5; to: 2; stepSize: 0.05; value: Player.speed; activeColor: root.cs.primary; inactiveColor: root.cs.secondaryContainer; valueText: Player.speed.toFixed(2) + "×"; onMoved: (v) => Player.speed = v }
        Row { x: 24; y: 106; spacing: 6
            Repeater { model: [0.75, 1, 1.25, 1.5]; Chip { cs: root.cs; text: modelData + "×"; selected: Math.abs(Player.speed - modelData) < 0.01; onClicked: Player.speed = modelData } } }
    }
}
