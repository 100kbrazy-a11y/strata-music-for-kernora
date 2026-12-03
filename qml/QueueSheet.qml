// Up Next as a side sheet: what's playing, the songs after it (drag the handle to reorder) and what played before.
import QtQuick
import Strata.Core
import "components"

Item {
    id: root
    property bool open: false
    property bool dark: false           // inside the full player it takes the cover's colours
    property var cs: dark ? Theme.cover : Theme.c
    signal closeRequested()
    visible: x < (parent ? parent.width : 9999)
    Behavior on x { enabled: Style.motion; SpringAnimation { spring: Style.springSpatial.s; damping: Style.springSpatial.d; epsilon: 0.5 } }

    Rectangle { anchors.fill: sheet; anchors.margins: -1; anchors.topMargin: 6; anchors.bottomMargin: -6; radius: 28; color: "#000"; opacity: root.dark ? 0 : 0.16 }
    Rectangle {
        id: sheet
        anchors.fill: parent
        radius: 28
        color: root.dark ? Style.alpha(root.cs.surfaceContainer, 0.82) : root.cs.surfaceContainer
        Item {
            id: head
            width: parent.width; height: 72
            MText { x: 24; anchors.verticalCenter: parent.verticalCenter; anchors.verticalCenterOffset: Player.context ? -9 : 0; text: "Up Next"; role: "titleLarge"; color: root.cs.onSurface }
            MText { x: 24; anchors.verticalCenter: parent.verticalCenter; anchors.verticalCenterOffset: 13; visible: Player.context !== ""; text: "Playing from " + Player.context; role: "bodySmall"; color: root.cs.onSurfaceVariant; width: parent.width - 160 }
            Row {
                anchors.right: parent.right; anchors.rightMargin: 12; anchors.verticalCenter: parent.verticalCenter
                IconButton { icon: "shuffle"; toggle: true; selected: Player.shuffle; tint: root.cs.onSurfaceVariant; selectedTint: root.cs.primary; onClicked: Player.shuffle = !Player.shuffle; tip: "Shuffle" }
                IconButton { icon: "playlist_remove"; tint: root.cs.onSurfaceVariant; onClicked: Player.clearUpNext(); tip: "Clear Up Next" }
                IconButton { icon: "close"; tint: root.cs.onSurfaceVariant; onClicked: root.closeRequested() }
            }
        }
        ListView {
            id: list
            anchors.top: head.bottom
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 12
            width: parent.width
            clip: true
            model: Player.upNext
            currentIndex: -1
            property int dragFrom: -1
            property int dragTo: -1
            boundsBehavior: Flickable.StopAtBounds
            header: Column {
                width: list.width
                // the song playing now
                Rectangle {
                    x: 12; width: parent.width - 24; height: 76
                    radius: 20
                    color: root.cs.primaryContainer
                    visible: Player.hasSong
                    Cover { id: nc; x: 10; width: 56; height: 56; anchors.verticalCenter: parent.verticalCenter; source: Player.current.cover || ""; shape: "cookie9"
                        RotationAnimation on rotation { paused: running && !Frames.drawing; from: 0; to: 360; duration: 18000; loops: Animation.Infinite; running: Player.playing && Style.motion } }
                    Column { anchors.left: nc.right; anchors.leftMargin: 14; anchors.right: parent.right; anchors.rightMargin: 12; anchors.verticalCenter: parent.verticalCenter
                        MText { width: parent.width; text: Player.current.title || ""; role: "titleMedium"; color: root.cs.onPrimaryContainer }
                        MText { width: parent.width; text: Player.current.artist || ""; role: "bodyMedium"; color: root.cs.onPrimaryContainer; opacity: 0.8 } }
                }
                Item { width: 1; height: 8 }
                MText { x: 24; visible: list.count === 0; text: "Nothing after this song"; role: "bodyMedium"; color: root.cs.onSurfaceVariant; height: 40; verticalAlignment: Text.AlignVCenter }
            }
            delegate: Item {
                id: row
                width: list.width
                height: 60
                Rectangle {
                    anchors.fill: parent; anchors.leftMargin: 8; anchors.rightMargin: 8
                    radius: 14
                    color: list.dragTo === index && list.dragFrom !== index ? Style.alpha(root.cs.primary, 0.16) : "transparent"
                    StateLayer { radius: 14; color: root.cs.onSurface; hovered: rm.containsMouse; pressed: rm.pressed }
                }
                Cover { id: qc; x: 20; width: 40; height: 40; anchors.verticalCenter: parent.verticalCenter; source: modelData.cover; radius: 10 }
                Column {
                    anchors.left: qc.right; anchors.leftMargin: 12; anchors.right: actions.left; anchors.rightMargin: 8; anchors.verticalCenter: parent.verticalCenter
                    MText { width: parent.width; text: modelData.title; role: "bodyLarge"; color: root.cs.onSurface }
                    MText { width: parent.width; text: modelData.artist; role: "bodySmall"; color: root.cs.onSurfaceVariant }
                }
                MouseArea { id: rm; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onDoubleClicked: Player.jumpTo(index); onClicked: Player.jumpTo(index) }
                Row {
                    id: actions
                    anchors.right: parent.right; anchors.rightMargin: 12; anchors.verticalCenter: parent.verticalCenter
                    IconButton { icon: "close"; size: 32; tint: root.cs.onSurfaceVariant; opacity: rm.containsMouse || hovered ? 1 : 0; property bool hovered: false; onClicked: Player.removeFromQueue(index) }
                    Item {
                        width: 32; height: 32
                        Icon { anchors.centerIn: parent; name: "drag_indicator"; size: 20; color: root.cs.onSurfaceVariant }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.SizeVerCursor
                            preventStealing: true
                            onPressed: { list.dragFrom = index; list.dragTo = index }
                            onPositionChanged: (m) => { var p = mapToItem(list.contentItem, m.x, m.y); var i = list.indexAt(10, p.y); if (i >= 0) list.dragTo = i }
                            onReleased: { if (list.dragTo >= 0 && list.dragTo !== list.dragFrom) Player.moveInQueue(list.dragFrom, list.dragTo); list.dragFrom = -1; list.dragTo = -1 }
                        }
                    }
                }
            }
            footer: Column {
                width: list.width
                visible: Player.history.length > 0
                Item { width: 1; height: 12 }
                MText { x: 24; text: "Played before"; role: "titleSmall"; color: root.cs.onSurfaceVariant; height: 36; verticalAlignment: Text.AlignVCenter }
                Repeater {
                    model: Player.history.slice(0, 20)
                    delegate: Item {
                        width: list.width; height: 52; opacity: 0.7
                        Cover { id: hc; x: 24; width: 36; height: 36; anchors.verticalCenter: parent.verticalCenter; source: modelData.cover; radius: 8 }
                        Column { anchors.left: hc.right; anchors.leftMargin: 12; anchors.right: parent.right; anchors.rightMargin: 16; anchors.verticalCenter: parent.verticalCenter
                            MText { width: parent.width; text: modelData.title; role: "bodyMedium"; color: root.cs.onSurface }
                            MText { width: parent.width; text: modelData.artist; role: "bodySmall"; color: root.cs.onSurfaceVariant } }
                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: Player.playNext([modelData.id]) }
                    }
                }
            }
        }
    }
}
