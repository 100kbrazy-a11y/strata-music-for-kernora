import QtQuick
import Strata.Core
import "../../components"

Page {
    title: "Playback & sound"
    SettingGroup {
        title: "Between songs"
        SettingRow { title: "Gapless playback"; help: "The next song starts on the very next sample (live albums, DJ mixes)"; MSwitch { checked: Prefs.gapless; onToggled: (on) => Prefs.gapless = on } }
        SettingRow { title: "Crossfade"; help: Prefs.crossfade > 0 ? "The end of each song fades into the next over " + Prefs.crossfade + " s" : "Off"
            MSlider { width: 240; from: 0; to: 12; stepSize: 1; value: Prefs.crossfade; valueText: Prefs.crossfade + " s"; onMoved: (v) => Prefs.crossfade = v } }
    }
    SettingGroup {
        title: "Speed"
        SettingRow { title: "Speed"; help: Player.speed.toFixed(2) + "×"
            MSlider { width: 240; from: 0.5; to: 2; stepSize: 0.05; value: Player.speed; valueText: Player.speed.toFixed(2) + "×"; onMoved: (v) => Player.speed = v } }
        SettingRow { title: "Pitch follows speed"; help: Prefs.pitchFollows ? "Faster is higher and slower is lower, like a record" : "The pitch stays the same at any speed"
            MSwitch { checked: Prefs.pitchFollows; onToggled: (on) => Prefs.pitchFollows = on } }
    }
    SettingGroup {
        title: "Equalizer"
        SettingRow { title: "Equalizer"; help: Prefs.eqOn ? Prefs.eqPreset : "Off"; MSwitch { checked: Prefs.eqOn; onToggled: (on) => Prefs.eqOn = on } }
        Flow {
            x: 20; width: parent.width - 40; spacing: 8; bottomPadding: 8
            Repeater {
                model: Player.eqPresets()
                Chip { text: modelData.name; selected: Prefs.eqPreset === modelData.name; onClicked: { Prefs.eqPreset = modelData.name; Prefs.eqGains = modelData.gains; Prefs.eqOn = true } }
            }
        }
        Item {
            width: parent.width; height: 260
            opacity: Prefs.eqOn ? 1 : 0.45
            Row {
                anchors.centerIn: parent
                spacing: Math.max(6, (parent.width - 60 - 10 * 44) / 10)
                Repeater {
                    model: 10
                    delegate: Column {
                        spacing: 6
                        readonly property real g: (Prefs.eqGains[index] || 0)
                        MText { anchors.horizontalCenter: parent.horizontalCenter; text: (g > 0 ? "+" : "") + g.toFixed(0); role: "labelMedium"; color: Style.c.onSurfaceVariant }
                        Item {
                            width: 44; height: 180
                            // a vertical expressive slider: drag the pill up or down
                            Rectangle { anchors.horizontalCenter: parent.horizontalCenter; width: 12; height: parent.height; radius: 6; color: Style.c.secondaryContainer }
                            Rectangle {
                                anchors.horizontalCenter: parent.horizontalCenter; width: 12; radius: 6; color: Style.c.primary
                                y: g >= 0 ? parent.height / 2 - (g / 12) * parent.height / 2 : parent.height / 2
                                height: Math.abs(g / 12) * parent.height / 2
                            }
                            Rectangle {
                                anchors.horizontalCenter: parent.horizontalCenter
                                width: 36; height: vm.pressed ? 6 : 10; radius: 5; color: Style.c.primary
                                y: parent.height / 2 - (g / 12) * parent.height / 2 - height / 2
                                Behavior on height { NumberAnimation { duration: Style.ms(120); easing.type: Easing.BezierSpline; easing.bezierCurve: Style.easeInOut } }
                            }
                            MouseArea {
                                id: vm
                                anchors.fill: parent
                                cursorShape: Qt.SizeVerCursor
                                preventStealing: true
                                function set(y) {
                                    var v = Math.round(Math.max(-12, Math.min(12, (parent.height / 2 - y) / (parent.height / 2) * 12)))
                                    var gains = Prefs.eqGains.slice()
                                    while (gains.length < 10) gains.push(0)
                                    gains[index] = v
                                    Prefs.eqGains = gains
                                    Prefs.eqPreset = "Custom"
                                    Prefs.eqOn = true
                                }
                                onPressed: (m) => set(m.y)
                                onPositionChanged: (m) => { if (pressed) set(m.y) }
                                onDoubleClicked: { var gains = Prefs.eqGains.slice(); gains[index] = 0; Prefs.eqGains = gains }
                            }
                        }
                        MText { anchors.horizontalCenter: parent.horizontalCenter; text: ["32", "64", "125", "250", "500", "1k", "2k", "4k", "8k", "16k"][index]; role: "labelMedium"; color: Style.c.onSurfaceVariant }
                    }
                }
            }
        }
        SettingRow { title: "Preamp"; help: (Prefs.eqPreamp > 0 ? "+" : "") + Prefs.eqPreamp + " dB"
            MSlider { width: 240; from: -12; to: 6; stepSize: 1; value: Prefs.eqPreamp; onMoved: (v) => Prefs.eqPreamp = v } }
    }
    SettingGroup {
        title: "Controls"
        SettingRow { title: "Previous goes back to the start after"; help: Prefs.prevRestarts + " s into a song"
            MSlider { width: 240; from: 0; to: 10; stepSize: 1; value: Prefs.prevRestarts; onMoved: (v) => Prefs.prevRestarts = v } }
        SettingRow { title: "Pick up where I left off"; help: "Opens with the last song loaded (paused) at the place you stopped"; MSwitch { checked: Prefs.resumeLast; onToggled: (on) => Prefs.resumeLast = on } }
        SettingRow { title: "Sleep timer"; help: Player.sleepAtEnd ? "Stops after this song" : Player.sleepMinutesLeft > 0 ? "Stops in " + Player.sleepMinutesLeft + " min" : "Off"
            MButton { kind: "tonal"; icon: "bedtime"; text: "Set…"; onClicked: { var p = mapToItem(null, 0, height); dialogs.sleepMenu(p.x, p.y) } } }
    }
    SettingGroup {
        title: "Output"
        Repeater {
            model: ["System default"].concat(Player.outputDevices)
            SettingRow {
                title: modelData
                icon: index === 0 ? "speaker" : "headphones"
                clickable: true
                onClicked: Player.setOutput(index - 1)
                Icon { name: "check"; color: Style.c.primary; visible: index === 0 ? Prefs.outputDevice === "" : false }
            }
        }
    }
}
