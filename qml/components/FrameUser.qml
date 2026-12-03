// Tells the Frames clock that something on screen is moving, so it keeps frames coming (see src/Frames.h).
import QtQuick
import Strata.Core

QtObject {
    property bool active: false
    property bool _held: false
    function _sync() { if (active !== _held) { Frames.need(active ? 1 : -1); _held = active } }
    onActiveChanged: _sync()
    Component.onCompleted: _sync()
    Component.onDestruction: if (_held) Frames.need(-1)
}
