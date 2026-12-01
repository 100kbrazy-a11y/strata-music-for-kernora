import QtQuick
import Strata.Core
import "../components"

Column {
    id: root
    property var cs: Theme.cover
    spacing: 8
    width: 300
    WavySeek { width: parent.width; height: 28; value: Player.position; duration: Player.duration; playing: Player.playing; wavy: Prefs.wavySeek; activeColor: root.cs.primary; trackColor: Style.alpha(root.cs.onSurface, 0.2); onSeek: (s) => Player.seek(s) }
    Row {
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: 12
        IconButton { icon: "skip_previous"; iconFill: true; size: 48; tint: root.cs.onSurface; onClicked: Player.previous(); anchors.verticalCenter: parent.verticalCenter }
        PlayButton { size: 64; color: root.cs.primary; iconColor: root.cs.onPrimary; onClicked: Player.toggle() }
        IconButton { icon: "skip_next"; iconFill: true; size: 48; tint: root.cs.onSurface; onClicked: Player.next(); anchors.verticalCenter: parent.verticalCenter }
    }
}
