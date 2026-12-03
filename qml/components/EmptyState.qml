// A big playful shape with an icon, a line of text and an optional button, for pages with nothing on them yet.
import QtQuick
import Strata.Core
import "."

Column {
    id: root
    property string icon: "library_music"
    property string title
    property string text
    property string buttonText: ""
    property string buttonIcon: ""
    property string shape: "cookie9"
    signal action()
    spacing: 16
    width: Math.min(420, parent ? parent.width - 48 : 420)
    Item {
        width: 140; height: 140
        anchors.horizontalCenter: parent.horizontalCenter
        MaterialShape {
            anchors.fill: parent
            shape: root.shape
            color: Style.c.primaryContainer
            RotationAnimation on rotation { paused: running && !Frames.drawing; from: 0; to: 360; duration: 30000; loops: Animation.Infinite; running: Style.motion && root.visible }
        }
        Icon { anchors.centerIn: parent; name: root.icon; fill: true; size: 52; color: Style.c.onPrimaryContainer }
    }
    MText { width: parent.width; text: root.title; role: "headlineSmall"; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; elide: Text.ElideNone }
    MText { width: parent.width; text: root.text; role: "bodyLarge"; color: Style.c.onSurfaceVariant; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; elide: Text.ElideNone; visible: text !== "" }
    MButton { visible: root.buttonText !== ""; text: root.buttonText; icon: root.buttonIcon; size: "m"; anchors.horizontalCenter: parent.horizontalCenter; onClicked: root.action() }
}
