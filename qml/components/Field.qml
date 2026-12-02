// Material 3 text field (filled or outlined) with a floating label.
import QtQuick
import QtQuick.Controls.Basic as B
import "."

Item {
    id: root
    property alias text: input.text
    property string label: ""
    property string placeholder: ""
    property string leading: ""
    property bool outlined: true
    property bool multiline: false
    property color surfaceColor: Style.c.surfaceContainerHigh
    property alias input: input
    signal accepted()
    implicitHeight: multiline ? 112 : 56
    implicitWidth: 280
    readonly property bool active: input.activeFocus || input.text.length > 0

    Rectangle {
        anchors.fill: parent
        radius: root.outlined ? 8 : 4
        color: root.outlined ? "transparent" : Style.c.surfaceContainerHighest
        border.width: root.outlined ? (input.activeFocus ? 2 : 1) : 0
        border.color: input.activeFocus ? Style.c.primary : Style.c.outline
        Rectangle { visible: !root.outlined; anchors.bottom: parent.bottom; width: parent.width; height: input.activeFocus ? 2 : 1; color: input.activeFocus ? Style.c.primary : Style.c.onSurfaceVariant }
    }
    Icon { id: lead; visible: root.leading !== ""; name: root.leading; x: 12; anchors.verticalCenter: parent.verticalCenter; color: Style.c.onSurfaceVariant }
    Rectangle {   // the floating label sits on the border
        visible: root.label !== ""
        x: (lead.visible ? 44 : 12) - 4
        y: root.active ? -height / 2 : (root.multiline ? 16 : (root.height - height) / 2)
        width: lbl.implicitWidth + 8
        height: lbl.implicitHeight
        color: root.active && root.outlined ? root.surfaceColor : "transparent"
        Behavior on y { NumberAnimation { duration: Style.fast; easing.type: Easing.BezierSpline; easing.bezierCurve: Style.easeOut } }
        MText {
            id: lbl
            x: 4
            text: root.label
            role: root.active ? "bodySmall" : "bodyLarge"
            color: input.activeFocus ? Style.c.primary : Style.c.onSurfaceVariant
        }
    }
    B.TextArea {
        id: input
        visible: true
        anchors.fill: parent
        anchors.leftMargin: lead.visible ? 44 : 12
        anchors.rightMargin: 12
        topPadding: root.multiline ? 14 : (root.height - contentHeight) / 2
        bottomPadding: 8
        leftPadding: 4
        rightPadding: 4
        wrapMode: root.multiline ? TextEdit.Wrap : TextEdit.NoWrap
        font.family: Style.font
        font.pixelSize: 16
        color: Style.c.onSurface
        selectionColor: Style.alpha(Style.c.primary, 0.35)
        selectedTextColor: Style.c.onSurface
        placeholderText: root.active || root.label === "" ? root.placeholder : ""
        placeholderTextColor: Style.c.onSurfaceVariant
        background: null
        Keys.onReturnPressed: (e) => { if (!root.multiline) { root.accepted(); e.accepted = true } else e.accepted = false }
        Keys.onEnterPressed: (e) => { if (!root.multiline) { root.accepted(); e.accepted = true } else e.accepted = false }
    }
}
