import QtQuick
import Strata.Core
import "../../components"

Page {
    title: "Updates & what's new"
    Rectangle {
        width: parent.width; height: 180; radius: 28
        color: Style.c.tertiaryContainer
        clip: true
        MaterialShape { width: 260; height: 260; x: parent.width - 200; y: -40; shape: "sunny"; color: Style.alpha(Style.c.onTertiaryContainer, 0.08)
            RotationAnimation on rotation { paused: running && !Frames.drawing; from: 0; to: 360; duration: 40000; loops: Animation.Infinite; running: Style.motion } }
        Row {
            x: 28; anchors.verticalCenter: parent.verticalCenter; spacing: 24
            MaterialShape { width: 96; height: 96; shape: "cookie9"; color: Style.c.tertiary
                Icon { anchors.centerIn: parent; name: "music_note"; fill: true; size: 48; color: Style.c.onTertiary } }
            Column {
                anchors.verticalCenter: parent.verticalCenter; spacing: 4
                MText { text: "Strata Music " + Updater.version; role: "headlineSmall"; color: Style.c.onTertiaryContainer }
                MText { text: Updater.versionName; role: "titleMedium"; color: Style.c.onTertiaryContainer }
                MText { text: Theme.kernora ? "for Kernora OS" : "for Debian and Kernora OS"; role: "bodyMedium"; color: Style.c.onTertiaryContainer; opacity: 0.8 }
            }
        }
    }
    SettingGroup {
        SettingRow {
            title: Updater.state === "available" ? "Strata Music " + Updater.latest + " is out" + (Updater.latestName ? " — " + Updater.latestName : "")
                 : Updater.state === "checking" ? "Checking…" : Updater.state === "latest" ? "You have the newest version"
                 : Updater.state === "downloading" ? "Downloading… " + Math.round(Updater.progress * 100) + "%" : Updater.state === "installing" ? "Installing (the system asks for your password)…"
                 : Updater.state === "installed" ? "Updated. Restart Strata to use the new version" : Updater.state === "failed" ? Updater.error : "Updates come from GitHub"
            help: Updater.state === "available" ? Updater.latestNotes.split("\n").slice(0, 4).join("\n") : ""
            icon: "update"
            Row { spacing: 8
                LoadingIndicator { visible: Updater.state === "checking" || Updater.state === "downloading" || Updater.state === "installing"; size: 32 }
                MButton { visible: Updater.state === "available"; text: "Update"; icon: "download"; onClicked: Updater.install() }
                MButton { visible: Updater.state === "installed"; text: "Restart"; icon: "restart_alt"; onClicked: Updater.restart() }
                MButton { visible: ["idle", "latest", "failed"].indexOf(Updater.state) >= 0; kind: "tonal"; text: "Check now"; onClicked: Updater.check(false) } } }
        SettingRow { title: "Check for updates when Strata opens"; MSwitch { checked: Prefs.autoUpdate; onToggled: (on) => Prefs.autoUpdate = on } }
    }
    MText { text: "What each update added"; role: "titleLarge"; font.weight: Font.Medium }
    Repeater {
        model: Updater.releases
        delegate: Rectangle {
            width: parent.width
            height: rc.implicitHeight + 40
            radius: 24
            color: Style.c.surfaceContainer
            Column {
                id: rc
                x: 24; y: 20; width: parent.width - 48
                spacing: 8
                Row { spacing: 12
                    Rectangle { height: 28; width: vt.implicitWidth + 20; radius: 14; color: Style.c.primary; MText { id: vt; anchors.centerIn: parent; text: modelData.version; role: "labelLarge"; color: Style.c.onPrimary } }
                    MText { text: modelData.name; role: "titleMedium"; anchors.verticalCenter: parent.verticalCenter }
                    MText { text: modelData.date || ""; role: "bodySmall"; color: Style.c.onSurfaceVariant; anchors.verticalCenter: parent.verticalCenter } }
                Repeater { model: modelData.notes
                    Row { spacing: 10; width: rc.width
                        MaterialShape { width: 10; height: 10; shape: "cookie4"; color: Style.c.tertiary; y: 6 }
                        MText { width: rc.width - 24; text: modelData; role: "bodyMedium"; color: Style.c.onSurfaceVariant; wrapMode: Text.Wrap; elide: Text.ElideNone } } }
            }
        }
    }
    MText { width: parent.width; wrapMode: Text.Wrap; role: "bodySmall"; color: Style.c.onSurfaceVariant
        text: "Strata Music for Kernora is open source. Lyrics from LRCLIB, covers from iTunes, Deezer and MusicBrainz, icons from Material Symbols (Apache 2.0), font Google Sans Flex (SIL OFL)." }
}
