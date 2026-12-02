// Material 3 Expressive icon button: standard, filled, tonal or outlined; toggles turn from round to square when on.
import QtQuick
import "."

Item {
    id: root
    property string icon: "more_vert"
    property bool iconFill: false
    property string kind: "standard"     // standard, filled, tonal, outlined
    property real size: 40
    property real iconSize: size * 0.6
    property bool toggle: false
    property bool selected: false
    property bool enabled: true
    property bool wide: false            // M3 Expressive "wide" width
    property color tint: Style.c.onSurfaceVariant
    property color selectedTint: Style.c.primary
    property string tip: ""
    property bool tipAbove: false
    signal clicked()

    readonly property color bg: !enabled ? (kind === "standard" ? "transparent" : Style.alpha(Style.c.onSurface, 0.12))
        : kind === "filled" ? (toggle && !selected ? Style.c.surfaceContainerHighest : Style.c.primary)
        : kind === "tonal" ? (toggle && selected ? Style.c.secondary : Style.c.secondaryContainer)
        : kind === "outlined" && toggle && selected ? Style.c.inverseSurface
        : "transparent"
    readonly property color fg: !enabled ? Style.alpha(Style.c.onSurface, 0.38)
        : kind === "filled" ? (toggle && !selected ? Style.c.primary : Style.c.onPrimary)
        : kind === "tonal" ? (toggle && selected ? Style.c.onSecondary : Style.c.onSecondaryContainer)
        : kind === "outlined" && toggle && selected ? Style.c.inverseOnSurface
        : toggle && selected ? selectedTint : tint

    implicitWidth: wide ? size * 1.3 : size
    implicitHeight: size

    Rectangle {
        id: body
        anchors.fill: parent
        radius: mouse.pressed ? height * 0.22 : (root.toggle && root.selected) ? height * 0.3 : height / 2
        color: root.bg
        border.width: root.kind === "outlined" && !(root.toggle && root.selected) ? 1 : 0
        border.color: Style.c.outlineVariant
        Behavior on radius { enabled: Style.motion; SpringAnimation { spring: Style.springFast.s; damping: Style.springFast.d; epsilon: 0.2 } }
        Behavior on color { ColorAnimation { duration: Style.fast } }
        scale: mouse.pressed ? 0.92 : 1
        Behavior on scale { enabled: Style.motion; SpringAnimation { spring: Style.springFast.s; damping: Style.springFast.d; epsilon: 0.002 } }
        StateLayer {
            id: layer
            radius: body.radius
            color: root.fg
            hovered: mouse.containsMouse
            pressed: mouse.pressed
            enabled: root.enabled
        }
        Icon {
            anchors.centerIn: parent
            name: root.icon
            fill: root.iconFill || (root.toggle && root.selected)
            color: root.fg
            size: root.iconSize
        }
    }
    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        enabled: root.enabled
        cursorShape: Qt.PointingHandCursor
        onPressed: (m) => layer.ripple(m.x, m.y)
        onClicked: root.clicked()
    }
    Tooltip { above: root.tipAbove; text: root.tip; shown: root.tip !== "" && mouse.containsMouse && !mouse.pressed }
}
