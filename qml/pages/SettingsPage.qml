// Settings: a list of pages on the left (like Kernora's Settings), the chosen page's cards on the right.
import QtQuick
import QtQuick.Controls.Basic as B
import Strata.Core
import "../components"

Item {
    id: page
    property string page: "look"
    readonly property var pagesList: [
        { key: "look", icon: "palette", text: "Look & colours", tint: "tertiary" },
        { key: "player", icon: "play_circle", text: "Player", tint: "primary" },
        { key: "visualizer", icon: "graphic_eq", text: "Visualizer", tint: "secondary" },
        { key: "lyrics", icon: "lyrics", text: "Lyrics", tint: "tertiary" },
        { key: "playback", icon: "equalizer", text: "Playback & sound", tint: "primary" },
        { key: "library", icon: "library_music", text: "Library", tint: "secondary" },
        { key: "downloads", icon: "download", text: "YouTube & downloads", tint: "error" },
        { key: "sphere", icon: "devices", text: "Strata Sphere", tint: "tertiary" },
        { key: "discord", icon: "forum", text: "Discord", tint: "primary" },
        { key: "desktop", icon: "keyboard", text: "Desktop & shortcuts", tint: "secondary" },
        { key: "updates", icon: "update", text: "Updates & what's new", tint: "tertiary" }
    ]
    function tint(t) { return t === "primary" ? [Style.c.primaryContainer, Style.c.onPrimaryContainer] : t === "secondary" ? [Style.c.secondaryContainer, Style.c.onSecondaryContainer] : t === "error" ? [Style.c.errorContainer, Style.c.onErrorContainer] : [Style.c.tertiaryContainer, Style.c.onTertiaryContainer] }

    Item {
        id: side
        width: Math.min(320, page.width * 0.32)
        height: parent.height
        MText { x: 28; y: 32; text: "Settings"; role: "displaySmall"; font.weight: Font.Medium }
        ListView {
            anchors.top: parent.top; anchors.topMargin: 100
            anchors.bottom: parent.bottom; anchors.bottomMargin: 120
            x: 12; width: parent.width - 12
            model: page.pagesList
            spacing: 2
            clip: true
            delegate: Item {
                width: ListView.view.width; height: 60
                readonly property bool on: page.page === modelData.key
                Rectangle { anchors.fill: parent; radius: 30; color: on ? Style.c.secondaryContainer : "transparent"
                    Behavior on color { ColorAnimation { duration: Style.fast } }
                    StateLayer { radius: 30; hovered: sm.containsMouse; pressed: sm.pressed } }
                Rectangle { id: dot; x: 12; width: 40; height: 40; radius: 20; anchors.verticalCenter: parent.verticalCenter; color: page.tint(modelData.tint)[0]
                    Icon { anchors.centerIn: parent; name: modelData.icon; size: 20; color: page.tint(modelData.tint)[1] } }
                MText { anchors.left: dot.right; anchors.leftMargin: 16; anchors.verticalCenter: parent.verticalCenter; text: modelData.text; role: "titleSmall"; color: on ? Style.c.onSecondaryContainer : Style.c.onSurface; width: parent.width - 80 }
                MouseArea { id: sm; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: page.page = modelData.key }
            }
        }
    }
    Rectangle {
        anchors.left: side.right
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.margins: 12
        anchors.bottomMargin: Player.hasSong ? 112 : 12
        radius: 24
        color: Style.c.surfaceContainerLowest
        Loader {
            id: body
            anchors.fill: parent
            source: "settings/" + ({ look: "LookSettings", player: "PlayerSettings", visualizer: "VisualizerSettings", lyrics: "LyricsSettings", playback: "PlaybackSettings", library: "LibrarySettings", downloads: "DownloadSettings", discord: "DiscordSettings", sphere: "SphereSettings", desktop: "DesktopSettings", updates: "UpdateSettings" })[page.page] + ".qml"
        }
    }
}
