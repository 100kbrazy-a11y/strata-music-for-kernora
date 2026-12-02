// What's downloading from YouTube Music, and what finished or failed.
import QtQuick
import Strata.Core
import "../components"

Item {
    id: page
    ListView {
        id: list
        anchors.fill: parent
        clip: true
        model: YouTube.downloads
        bottomMargin: 132
        boundsBehavior: Flickable.StopAtBounds
        header: Column {
            width: list.width
            spacing: 16
            Item { width: 1; height: 24 }
            PageHeader {
                x: 36; width: parent.width - 72
                title: "Downloads"
                subtitle: YouTube.activeDownloads > 0 ? Style.plural(YouTube.activeDownloads, "song") + " to go" : "Songs you download from YouTube Music show up here"
                MButton { text: "Clear finished"; icon: "done_all"; kind: "tonal"; visible: YouTube.downloads.length > 0; onClicked: YouTube.clearFinished() }
                MButton { text: "Open folder"; icon: "folder_open"; kind: "outlined"; onClicked: Tools.openFolder(Library.downloadDir) }
            }
            Item { width: 1; height: 4 }
        }
        delegate: Item {
            width: ListView.view.width
            height: 76
            Cover { id: c; x: 32; width: 52; height: 52; anchors.verticalCenter: parent.verticalCenter; source: modelData.thumb; radius: 12 }
            Column {
                anchors.left: c.right; anchors.leftMargin: 16; anchors.right: acts.left; anchors.rightMargin: 16
                anchors.verticalCenter: parent.verticalCenter
                spacing: 6
                MText { width: parent.width; text: modelData.title; role: "bodyLarge" }
                MText { width: parent.width; text: modelData.state === "failed" ? modelData.error : modelData.state === "done" ? "In your library" : modelData.state === "finding" ? "Asking YouTube…" : modelData.state === "saving" ? "Saving…" : modelData.state === "waiting" ? "Waiting" : Math.round(modelData.progress * 100) + "%"
                    role: "bodySmall"; color: modelData.state === "failed" ? Style.c.error : Style.c.onSurfaceVariant }
                Rectangle {
                    visible: modelData.state === "downloading"
                    width: parent.width; height: 4; radius: 2; color: Style.c.secondaryContainer
                    Rectangle { width: parent.width * modelData.progress; height: 4; radius: 2; color: Style.c.primary; Behavior on width { NumberAnimation { duration: Style.ms(200); easing.type: Easing.BezierSpline; easing.bezierCurve: Style.easeInOut } } }
                }
            }
            Row {
                id: acts
                anchors.right: parent.right; anchors.rightMargin: 28; anchors.verticalCenter: parent.verticalCenter
                LoadingIndicator { visible: modelData.state === "finding" || modelData.state === "saving"; size: 32; anchors.verticalCenter: parent.verticalCenter }
                IconButton { visible: modelData.state === "done"; icon: "play_arrow"; iconFill: true; kind: "tonal"; onClicked: Player.playSong(modelData.songId) }
                IconButton { visible: modelData.state === "failed"; icon: "refresh"; tip: "Try again"; onClicked: YouTube.retry(modelData.id) }
                IconButton { visible: modelData.state !== "done"; icon: "close"; tip: "Cancel"; onClicked: YouTube.cancel(modelData.id) }
            }
        }

    }
    Loader {
        active: YouTube.downloads.length === 0
        width: Math.min(parent.width - 48, 480); x: (parent.width - width) / 2; y: (parent.height - height) / 2   // (centred by hand, at a set width: anchoring a Loader to its parent loops)
        sourceComponent: EmptyState { icon: "download"; shape: "clover8"; title: "Nothing downloading"; text: "Find music in Search & Download."; buttonText: YouTube.available ? "Search & Download" : ""; buttonIcon: "travel_explore"; onAction: app.go("youtube") }
    }
}
