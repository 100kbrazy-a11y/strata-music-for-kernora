// A Material Symbol (Rounded), tinted. `fill` uses the filled version.
import QtQuick
import "."

Image {
    id: root
    property string name: "music_note"
    property bool fill: false
    property color color: Style.c.onSurface
    property real size: 24
    width: size
    height: size
    sourceSize: Qt.size(Math.ceil(size * 2), Math.ceil(size * 2))
    source: name ? "image://icon/" + name + (fill ? "-fill" : "") + "/" + color : ""
    smooth: true
    mipmap: true
    asynchronous: false
    cache: true
}
