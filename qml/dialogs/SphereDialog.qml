// Strata Sphere: the pairing sheet. A Material You QR code (round dots, soft eyes, a cookie badge) sits on a slowly
// turning scalloped shape; scan it with Strata on your phone and the two become one player.
import QtQuick
import Strata.Core
import "../components"

MDialog {
    id: root
    title: ""
    showButtons: false
    dialogWidth: 760
    // the QR is always dark-on-light so every camera reads it, in the light version of the app's colours
    readonly property var lc: Theme.schemeFor(Theme.seed, false)
    property bool justPaired: false

    onOpened: { qr.reveal = 0; revealAnim.restart(); justPaired = false }
    Connections {
        target: Sphere
        function onPaired(name) { root.justPaired = true; doneTimer.restart() }
        function onPairChanged() { if (root.visible && !root.justPaired) revealAnim.restart() }
    }
    Timer { id: doneTimer; interval: 2600; onTriggered: root.justPaired = false }

    Row {
        width: parent.width
        spacing: 28

        // ---- the code
        Item {
            id: art
            width: 320; height: 340
            MaterialShape {
                id: blob
                anchors.centerIn: parent
                width: 336; height: 336
                shape: "cookie12"
                color: Style.c.primaryContainer
                RotationAnimation on rotation { paused: running && !Frames.drawing; from: 0; to: 360; duration: 40000; loops: Animation.Infinite; running: root.visible && Prefs.motion }
            }
            MaterialShape {
                anchors.centerIn: parent
                width: 260; height: 260
                shape: "clover4"; inset: 0.0
                color: Style.alpha(Style.c.tertiary, 0.28)
                RotationAnimation on rotation { paused: running && !Frames.drawing; from: 360; to: 0; duration: 26000; loops: Animation.Infinite; running: root.visible && Prefs.motion }
            }
            Rectangle {
                id: card
                anchors.centerIn: parent
                width: 244; height: 244
                radius: 44
                color: root.lc.surfaceContainerLowest
                scale: root.justPaired ? 0.92 : 1
                Behavior on scale { NumberAnimation { duration: Style.medium; easing.type: Easing.BezierSpline; easing.bezierCurve: Style.easeInOut } }
                QrCode {
                    id: qr
                    anchors.fill: parent
                    anchors.margins: 20
                    visible: Sphere.listening && !root.justPaired
                    text: Sphere.pairLink
                    color: root.lc.onPrimaryContainer
                    eyeColor: root.lc.primary
                    badgeColor: root.lc.primary
                    badgeInk: root.lc.onPrimary
                    NumberAnimation on reveal { id: revealAnim; from: 0; to: 1; duration: Prefs.motion ? 900 : 1; easing.type: Easing.BezierSpline; easing.bezierCurve: Style.easeOut; running: false }
                }
                // paired: the code turns into a big check
                Column {
                    anchors.centerIn: parent
                    spacing: 10
                    visible: root.justPaired
                    MaterialShape { width: 96; height: 96; shape: "cookie9"; color: root.lc.primary; anchors.horizontalCenter: parent.horizontalCenter
                        Icon { anchors.centerIn: parent; name: "mobile_check"; size: 44; color: root.lc.onPrimary } }
                    MText { text: "Paired!"; role: "titleLarge"; color: root.lc.onPrimaryContainer; anchors.horizontalCenter: parent.horizontalCenter }
                }
                Column {
                    anchors.centerIn: parent
                    spacing: 8
                    visible: !Sphere.listening
                    Icon { name: "wifi"; size: 40; color: root.lc.onPrimaryContainer; anchors.horizontalCenter: parent.horizontalCenter }
                    MText { width: 180; text: "Turn on Strata Sphere to show the code"; wrapMode: Text.Wrap; horizontalAlignment: Text.AlignHCenter; role: "bodyMedium"; color: root.lc.onPrimaryContainer }
                }
            }
        }

        // ---- the words
        Column {
            width: parent.width - art.width - 28
            anchors.verticalCenter: parent.verticalCenter
            spacing: 14
            Row {
                spacing: 10
                MaterialShape { width: 40; height: 40; shape: "cookie7"; color: Style.c.tertiaryContainer
                    Icon { anchors.centerIn: parent; name: "devices"; size: 22; color: Style.c.onTertiaryContainer } }
                MText { text: "Strata Sphere"; role: "headlineSmall"; anchors.verticalCenter: parent.verticalCenter }
            }
            MText { width: parent.width; wrapMode: Text.Wrap; role: "bodyLarge"; color: Style.c.onSurfaceVariant
                text: "Play this computer from your phone, move a song between them mid-listen, and sync music both ways." }
            Column {
                width: parent.width; spacing: 8
                Repeater {
                    model: [
                        { n: "1", t: "Open Strata Music on your Android phone" },
                        { n: "2", t: "Go to Settings › Strata Sphere › Pair with a computer" },
                        { n: "3", t: "Point the camera at this code" }
                    ]
                    delegate: Row {
                        spacing: 12
                        Rectangle { width: 28; height: 28; radius: 14; color: Style.c.secondaryContainer
                            MText { anchors.centerIn: parent; text: modelData.n; role: "labelLarge"; color: Style.c.onSecondaryContainer } }
                        MText { width: art.parent.width - art.width - 28 - 40; text: modelData.t; wrapMode: Text.Wrap; role: "bodyMedium"; anchors.verticalCenter: parent.verticalCenter }
                    }
                }
            }
            Rectangle {
                width: parent.width; height: codeCol.implicitHeight + 24; radius: 20
                color: Style.c.surfaceContainerHighest
                visible: Sphere.listening
                Column {
                    id: codeCol
                    x: 16; y: 12; width: parent.width - 32; spacing: 2
                    MText { text: "No camera? Type this on the phone"; role: "labelMedium"; color: Style.c.onSurfaceVariant }
                    Row {
                        spacing: 6
                        Repeater {
                            model: Sphere.pairCode.split("")
                            delegate: MText { text: modelData; role: "headlineMedium"; font.weight: Font.DemiBold; color: Style.c.primary; font.letterSpacing: 2 }
                        }
                        MText { visible: Sphere.address !== ""; text: "  ·  " + Sphere.address; role: "titleSmall"; color: Style.c.onSurfaceVariant; anchors.verticalCenter: parent.verticalCenter }
                    }
                }
            }
            MText { width: parent.width; wrapMode: Text.Wrap; role: "bodySmall"; color: Style.c.onSurfaceVariant
                text: "Same Wi-Fi works with no setup; for another network, use Tailscale on both. If the phone can't connect, Settings › Strata Sphere › Allow it opens the firewall. The code changes every few minutes and works once." }
            Row {
                spacing: 8
                MButton { text: "Done"; onClicked: root.close() }
                MButton { kind: "tonal"; icon: "sync"; text: "New code"; onClicked: { Sphere.newCode(); revealAnim.restart() } }
                MButton { kind: "text"; text: "Paired phones"; onClicked: { root.close(); app.go("settings", { page: "sphere" }) } }
            }
        }
    }
}
