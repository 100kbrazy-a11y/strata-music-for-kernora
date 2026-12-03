import QtQuick
import Strata.Core
import "../../components"

Page {
    title: "Look & colours"
    // a little preview of the colours in use
    Rectangle {
        width: parent.width; height: 160; radius: 28
        color: Style.c.surfaceContainer
        clip: true
        ShapesBackground { anchors.fill: parent; count: 5; strength: 0.3; seed: 9 }
        Row {
            x: 24; anchors.verticalCenter: parent.verticalCenter; spacing: 12
            Repeater {
                model: ["primary", "primaryContainer", "secondaryContainer", "tertiary", "tertiaryContainer", "surfaceContainerHighest"]
                Column { spacing: 6
                    MaterialShape { width: 56; height: 56; shape: Style.playful[index]; color: Style.c[modelData] }
                    MText { text: ["Primary", "Container", "Secondary", "Tertiary", "Container", "Surface"][index]; role: "labelSmall"; color: Style.c.onSurface; width: 60; horizontalAlignment: Text.AlignHCenter } }
            }
        }
    }
    SettingGroup {
        title: "Colours"
        SettingRow { title: "Where the colours come from"; help: Prefs.colorSource === "system" ? (Theme.kernora ? "Kernora's colour, like every other app" : "Your desktop's accent colour") : Prefs.colorSource === "cover" ? "The cover of the song that's playing" : "A colour you pick below"
            ButtonGroup { options: [{ text: Theme.kernora ? "Kernora" : "System", value: "system" }, { text: "Cover", value: "cover" }, { text: "My colour", value: "custom" }]; value: Prefs.colorSource; onPicked: (v) => Prefs.colorSource = v } }
        Item {
            visible: Prefs.colorSource === "custom"
            width: parent.width; height: swatches.implicitHeight + 24
            Flow {
                id: swatches
                x: 20; y: 8; width: parent.width - 40; spacing: 10
                Repeater {
                    model: Theme.swatches()
                    delegate: Item {
                        width: 48; height: 48
                        readonly property var sch: Theme.schemeFor(modelData, Theme.dark)
                        readonly property bool on: Qt.colorEqual(Prefs.customColor, modelData)
                        MaterialShape { anchors.fill: parent; shape: parent.on ? "cookie9" : "circle"; color: parent.sch.primaryContainer
                            Behavior on rotation { NumberAnimation { duration: Style.ms(400); easing.type: Easing.BezierSpline; easing.bezierCurve: Style.easeInOut } } rotation: parent.on ? 30 : 0 }
                        Rectangle { width: 24; height: 24; radius: 12; anchors.centerIn: parent; color: parent.sch.primary
                            Icon { anchors.centerIn: parent; visible: parent.parent.on; name: "check"; size: 16; color: parent.parent.sch.onPrimary } }
                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: Prefs.customColor = modelData.toString() }
                    }
                }
            }
        }
        SettingRow { title: "Theme"; help: "Dark, light, or the same as the system"
            ButtonGroup { options: [{ text: "System", icon: "contrast", value: "system" }, { text: "Dark", icon: "dark_mode", value: "dark" }, { text: "Light", icon: "light_mode", value: "light" }]; value: Prefs.themeMode; onPicked: (v) => Prefs.themeMode = v } }
    }
    SettingGroup {
        title: "Motion"
        SettingRow { title: "Motion effects"; help: "Springy buttons, morphing shapes, the wavy seek bar and sliding pages"
            MSwitch { checked: Prefs.motion; onToggled: (on) => Prefs.motion = on } }
        SettingRow { title: "Shapes in the background"; help: "Big soft shapes drifting behind the app"
            MSwitch { checked: Prefs.backgroundShapes; onToggled: (on) => Prefs.backgroundShapes = on } }
        SettingRow { title: "Seasonal effects"; help: "Things drifting down behind the player. Automatic follows the date: autumn leaves go from yellow to orange to brown, then winter snow, spring flowers and summer umbrellas"
            ButtonGroup { options: [{ text: "Automatic", value: "auto" }, { text: "Autumn", value: "leaves" }, { text: "Winter", value: "snow" }, { text: "Spring", value: "spring" }, { text: "Summer", value: "summer" }, { text: "Off", value: "off" }]; value: Prefs.leaves; onPicked: (v) => Prefs.leaves = v } }
    }
    SettingGroup {
        title: "Lists"
        SettingRow { title: "Covers in song lists"; MSwitch { checked: Prefs.listCovers; onToggled: (on) => Prefs.listCovers = on } }
        SettingRow { title: "Compact rows"; help: "Fit more songs on the screen"; MSwitch { checked: Prefs.density === "compact"; onToggled: (on) => Prefs.density = on ? "compact" : "comfortable" } }
        SettingRow { title: "Album size"; help: Prefs.albumSize + " px"
            MSlider { width: 220; from: 130; to: 280; stepSize: 10; value: Prefs.albumSize; onMoved: (v) => Prefs.albumSize = v } }
        SettingRow { title: "Open on"; help: "The page Strata starts on"
            ButtonGroup { options: [{ text: "Home", value: "home" }, { text: "Songs", value: "songs" }, { text: "Albums", value: "albums" }, { text: "Artists", value: "artists" }]; value: Prefs.startTab; onPicked: (v) => Prefs.startTab = v } }
    }
}
