// Material 3 Expressive button: filled, tonal, outlined, elevated or text. Pressing squeezes its corners in
// (the shape morph) with a little spring.
import QtQuick
import "."

Item {
    id: root
    property string text: ""
    property string icon: ""
    property bool iconFill: false
    property string kind: "filled"          // filled, tonal, outlined, elevated, text
    property string size: "s"               // xs, s, m, l
    property bool square: false
    property bool selected: false            // toggle buttons: selected ones are square
    property bool toggle: false
    property color accent: Style.c.primary
    property color onAccent: Style.c.onPrimary
    property color container: Style.c.secondaryContainer
    property color onContainer: Style.c.onSecondaryContainer
    property bool enabled: true
    signal clicked()

    readonly property real h: size === "xs" ? 32 : size === "m" ? 56 : size === "l" ? 96 : 40
    readonly property real pad: size === "xs" ? 12 : size === "m" ? 24 : size === "l" ? 48 : 16
    readonly property real iconSize: size === "xs" ? 18 : size === "m" ? 24 : size === "l" ? 32 : 20
    readonly property string textRole: size === "m" ? "titleMedium" : size === "l" ? "headlineSmall" : "labelLarge"
    readonly property real roundR: h / 2
    readonly property real squareR: size === "xs" ? 12 : size === "m" ? 16 : size === "l" ? 28 : 12
    readonly property real pressedR: size === "xs" ? 8 : size === "m" ? 12 : size === "l" ? 16 : 8

    readonly property bool isOn: toggle ? selected : true
    readonly property color bg: !enabled ? Style.alpha(Style.c.onSurface, kind === "text" || kind === "outlined" ? 0 : 0.12)
        : kind === "filled" ? (toggle && !selected ? Style.c.surfaceContainer : accent)
        : kind === "tonal" ? (toggle && selected ? Style.c.secondary : container)
        : kind === "elevated" ? Style.c.surfaceContainerLow
        : "transparent"
    readonly property color fg: !enabled ? Style.alpha(Style.c.onSurface, 0.38)
        : kind === "filled" ? (toggle && !selected ? Style.c.onSurfaceVariant : onAccent)
        : kind === "tonal" ? (toggle && selected ? Style.c.onSecondary : onContainer)
        : kind === "outlined" ? Style.c.onSurfaceVariant
        : accent

    implicitHeight: h
    implicitWidth: Math.max(h, row.implicitWidth + pad * 2)
    opacity: enabled ? 1 : 1

    Rectangle {
        id: body
        anchors.centerIn: parent
        width: root.width
        height: root.height
        radius: mouse.pressed ? root.pressedR : (root.square || (root.toggle && root.selected)) ? root.squareR : root.roundR
        color: root.bg
        border.width: root.kind === "outlined" ? 1 : 0
        border.color: root.enabled ? Style.c.outlineVariant : Style.alpha(Style.c.onSurface, 0.12)
        Behavior on radius { enabled: Style.motion; SpringAnimation { spring: Style.springFast.s; damping: Style.springFast.d; epsilon: 0.2 } }
        Behavior on color { ColorAnimation { duration: Style.fast } }
        scale: mouse.pressed ? 0.96 : 1
        Behavior on scale { enabled: Style.motion; SpringAnimation { spring: Style.springFast.s; damping: Style.springFast.d; epsilon: 0.002 } }

        StateLayer {
            id: layer
            radius: body.radius
            color: root.fg
            hovered: mouse.containsMouse
            pressed: mouse.pressed
            enabled: root.enabled
        }
        Row {
            id: row
            anchors.centerIn: parent
            spacing: root.size === "l" ? 12 : 8
            Icon {
                visible: root.icon !== ""
                name: root.icon
                fill: root.iconFill
                color: root.fg
                size: root.iconSize
                anchors.verticalCenter: parent.verticalCenter
            }
            MText {
                visible: root.text !== ""
                text: root.text
                role: root.textRole
                color: root.fg
                anchors.verticalCenter: parent.verticalCenter
            }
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
}
