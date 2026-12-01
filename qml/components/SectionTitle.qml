import QtQuick
import "."

Item {
    id: root
    property string text
    property string action: ""
    signal clicked()
    height: 48
    width: parent ? parent.width : 300
    MText { anchors.verticalCenter: parent.verticalCenter; text: root.text; role: "titleLarge"; font.weight: Font.Medium }
    MButton { visible: root.action !== ""; anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; kind: "text"; text: root.action; onClicked: root.clicked() }
}
