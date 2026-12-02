// Material 3 dialog: a big rounded surface, an icon and headline, content, and buttons on the right.
import QtQuick
import QtQuick.Controls as B
import "."

B.Popup {
    id: root
    property string title
    property string icon: ""
    property string message: ""
    property string acceptText: "OK"
    property string rejectText: "Cancel"
    property bool destructive: false
    property bool showButtons: true
    property real dialogWidth: 440
    default property alias content: holder.data
    signal accepted()
    signal rejected()
    modal: true
    focus: true
    anchors.centerIn: B.Overlay.overlay
    padding: 24
    width: Math.min(dialogWidth, (parent ? parent.width : 800) - 48)
    closePolicy: B.Popup.CloseOnEscape | B.Popup.CloseOnPressOutside
    B.Overlay.modal: Rectangle { color: Style.alpha("#000000", 0.42) }
    enter: Transition {
        ParallelAnimation {
            NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Style.fast }
            NumberAnimation { property: "scale"; from: 0.9; to: 1; duration: Style.medium; easing.type: Easing.BezierSpline; easing.bezierCurve: Style.easeOut }
        }
    }
    exit: Transition { NumberAnimation { property: "opacity"; to: 0; duration: Style.exit; easing.type: Easing.BezierSpline; easing.bezierCurve: Style.easeOut } }
    background: Rectangle { radius: 28; color: Style.c.surfaceContainerHigh }
    contentItem: Column {
        spacing: 16
        Icon { visible: root.icon !== ""; name: root.icon; size: 24; color: Style.c.secondary; anchors.horizontalCenter: parent.horizontalCenter }
        MText {
            width: parent.width
            text: root.title
            role: "headlineSmall"
            wrapMode: Text.Wrap
            elide: Text.ElideNone
            horizontalAlignment: root.icon !== "" ? Text.AlignHCenter : Text.AlignLeft
        }
        MText {
            visible: root.message !== ""
            width: parent.width
            text: root.message
            role: "bodyMedium"
            color: Style.c.onSurfaceVariant
            wrapMode: Text.Wrap
            elide: Text.ElideNone
        }
        Item { id: holder; width: parent.width; height: childrenRect.height }
        Row {
            visible: root.showButtons
            anchors.right: parent.right
            spacing: 8
            MButton { kind: "text"; text: root.rejectText; visible: root.rejectText !== ""; onClicked: { root.close(); root.rejected() } }
            MButton { kind: "text"; text: root.acceptText; accent: root.destructive ? Style.c.error : Style.c.primary; onClicked: { root.close(); root.accepted() } }
        }
    }
}
