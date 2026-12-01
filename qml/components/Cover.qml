// An album cover (or artist picture) in a rounded square or a Material shape, with a tinted music note when there's none.
import QtQuick
import Strata.Core
import "."

Item {
    id: root
    property string source: ""
    property string shape: ""           // "" = rounded rectangle with `radius`
    property real radius: 12
    property string placeholder: "music_note"
    property color tint: Style.c.secondaryContainer
    property color onTint: Style.c.onSecondaryContainer
    implicitWidth: 56
    implicitHeight: 56
    MaterialShape {
        id: img
        anchors.fill: parent
        shape: root.shape === "" ? "rect" : root.shape
        radius: root.radius
        source: root.source
        color: root.tint
    }
    Icon {
        visible: !img.loaded
        anchors.centerIn: parent
        name: root.placeholder
        fill: true
        size: Math.max(16, Math.min(root.width, root.height) * 0.42)
        color: root.onTint
    }
}
