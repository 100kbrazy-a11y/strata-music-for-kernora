// A titled horizontal row of cards (Home's shelves).
import QtQuick
import "."

Column {
    id: root
    property string title
    property string action: ""
    property alias model: lv.model
    property alias delegate: lv.delegate
    property int count: -1
    signal actionClicked()
    x: 40
    width: parent ? parent.width - 80 : 400
    spacing: 8
    SectionTitle { text: root.title; action: root.action; onClicked: root.actionClicked() }
    ListView {
        id: lv
        width: parent.width
        height: 250
        orientation: ListView.Horizontal
        spacing: 20
        clip: true
        boundsBehavior: Flickable.StopAtBounds
    }
}
