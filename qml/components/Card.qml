// Material 3 card surface: filled (surface container) or outlined, with an optional hover layer.
import QtQuick
import "."

Rectangle {
    id: root
    property bool hoverable: false
    property string kind: "filled"     // filled, outlined, elevated
    default property alias content: inner.data
    signal clicked()
    radius: Style.lg
    color: kind === "outlined" ? "transparent" : kind === "elevated" ? Style.c.surfaceContainerLow : Style.c.surfaceContainerHigh
    border.width: kind === "outlined" ? 1 : 0
    border.color: Style.c.outlineVariant
    StateLayer { radius: root.radius; hovered: root.hoverable && mouse.containsMouse; pressed: root.hoverable && mouse.pressed }
    MouseArea { id: mouse; anchors.fill: parent; enabled: root.hoverable; hoverEnabled: true; cursorShape: root.hoverable ? Qt.PointingHandCursor : Qt.ArrowCursor; onClicked: root.clicked() }
    Item { id: inner; anchors.fill: parent }
}
