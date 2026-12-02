// Material 3 Expressive menu: a rounded surface that springs open from where you clicked.
// open(items, x, y) with items like {icon, text, run, destructive, checked, separator, enabled, items: [...] (a sub-menu)}
import QtQuick
import QtQuick.Controls as B
import "."

B.Popup {
    id: root
    property var items: []
    property var stack: []
    padding: 0
    modal: false
    focus: true
    closePolicy: B.Popup.CloseOnEscape | B.Popup.CloseOnPressOutside
    property real menuWidth: 272
    width: menuWidth
    height: col.implicitHeight + 16

    function show(list, px, py, parentItem) {
        stack = []
        items = list.filter(function(i) { return i && i.visible !== false })
        if (parentItem) parent = parentItem
        var p = parent
        x = Math.max(8, Math.min(px, (p ? p.width : 800) - width - 8))
        y = Math.max(8, Math.min(py, (p ? p.height : 600) - Math.min(height, 560) - 8))
        open()
    }
    function sub(list, title) { stack.push({ items: items, title: title }); items = list.filter(function(i) { return i && i.visible !== false }) }

    enter: Transition {
        ParallelAnimation {
            NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Style.fast }
            NumberAnimation { property: "scale"; from: 0.85; to: 1; duration: Style.medium; easing.type: Easing.BezierSpline; easing.bezierCurve: Style.easeOut }
        }
    }
    exit: Transition { NumberAnimation { property: "opacity"; to: 0; duration: Style.exit; easing.type: Easing.BezierSpline; easing.bezierCurve: Style.easeOut } }
    transformOrigin: B.Popup.TopLeft

    background: Rectangle {
        radius: 16
        color: Style.c.surfaceContainer
        border.width: 1
        border.color: Style.alpha(Style.c.outlineVariant, 0.5)
        layer.enabled: false
    }
    contentItem: Flickable {
        clip: true
        contentHeight: col.implicitHeight
        implicitHeight: Math.min(col.implicitHeight, 560)
        boundsBehavior: Flickable.StopAtBounds
        Column {
            id: col
            width: parent.width
            topPadding: 8
            bottomPadding: 8
            Item {
                visible: root.stack.length > 0
                width: parent.width; height: 44
                Row {
                    anchors.verticalCenter: parent.verticalCenter; x: 12; spacing: 8
                    Icon { name: "arrow_back"; size: 20; color: Style.c.onSurfaceVariant; anchors.verticalCenter: parent.verticalCenter }
                    MText { text: root.stack.length ? root.stack[root.stack.length - 1].title : ""; role: "labelLarge"; color: Style.c.onSurfaceVariant; anchors.verticalCenter: parent.verticalCenter }
                }
                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: { var s = root.stack.pop(); root.items = s.items; root.stack = root.stack } }
            }
            Repeater {
                model: root.items
                delegate: Loader {
                    width: col.width
                    sourceComponent: modelData.separator ? sepC : itemC
                    property var it: modelData
                }
            }
        }
    }
    Component { id: sepC; Item { height: 9; Rectangle { anchors.centerIn: parent; width: parent.width - 24; height: 1; color: Style.c.outlineVariant } } }
    Component {
        id: itemC
        Item {
            id: row
            height: 44
            readonly property bool on: it.enabled !== false
            Rectangle {
                anchors.fill: parent
                anchors.leftMargin: 4; anchors.rightMargin: 4
                radius: 12
                color: it.checked ? Style.c.tertiaryContainer : "transparent"
                StateLayer { radius: 12; hovered: m.containsMouse; pressed: m.pressed; color: it.destructive ? Style.c.error : Style.c.onSurface }
            }
            Row {
                anchors.verticalCenter: parent.verticalCenter
                x: 16
                spacing: 12
                opacity: row.on ? 1 : 0.38
                Icon { visible: !!it.icon; name: it.icon || ""; fill: !!it.checked; size: 20; color: it.destructive ? Style.c.error : it.checked ? Style.c.onTertiaryContainer : Style.c.onSurfaceVariant; anchors.verticalCenter: parent.verticalCenter }
                MText { text: it.text || ""; role: "labelLarge"; color: it.destructive ? Style.c.error : it.checked ? Style.c.onTertiaryContainer : Style.c.onSurface; anchors.verticalCenter: parent.verticalCenter; width: Math.min(implicitWidth, root.width - 80 - (it.trailing ? 50 : 0)) }
            }
            Row {
                anchors.right: parent.right; anchors.rightMargin: 16; anchors.verticalCenter: parent.verticalCenter
                spacing: 4
                MText { text: it.trailing || ""; role: "labelMedium"; color: Style.c.onSurfaceVariant; anchors.verticalCenter: parent.verticalCenter }
                Icon { visible: !!it.items; name: "chevron_right"; size: 20; color: Style.c.onSurfaceVariant; anchors.verticalCenter: parent.verticalCenter }
            }
            MouseArea {
                id: m
                anchors.fill: parent
                hoverEnabled: true
                enabled: row.on
                cursorShape: Qt.PointingHandCursor
                onClicked: {
                    if (it.items) { root.sub(it.items, it.text); return }
                    root.close()
                    if (it.run) it.run()
                }
            }
        }
    }
}
