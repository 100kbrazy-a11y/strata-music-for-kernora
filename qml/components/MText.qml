// Text in Strata's font and Material 3 type scale: MText { role: "titleMedium" }
import QtQuick
import "."

Text {
    property string role: "bodyMedium"
    readonly property var spec: Style[role] || Style.bodyMedium
    font.family: Style.font
    font.pixelSize: spec.size
    font.weight: spec.weight
    font.letterSpacing: spec.spacing
    color: Style.c.onSurface
    elide: Text.ElideRight
    textFormat: Text.PlainText
    renderType: Text.QtRendering
}
