import QtQuick
import Strata.Core
import "../../components"

Page {
    title: "Strata Sphere"
    SettingGroup {
        SettingRow { title: "Let my phone play and sync with this computer"; icon: "devices"
            help: Sphere.listening ? "On" + (Sphere.address ? " at " + Sphere.address : "") + " as “" + Sphere.computerName + "”" : (Sphere.enabled ? "Couldn't start: is another copy of Strata open?" : "Off: phones can't see this computer")
            MSwitch { checked: Sphere.enabled; onToggled: (on) => Sphere.enabled = on } }
        SettingRow { title: "Pair a phone"; help: "Shows a QR code to scan with Strata on Android"; icon: "qr_code_2"
            MButton { text: "Show code"; icon: "qr_code_2"; kind: "tonal"; enabled: Sphere.listening; onClicked: dialogs.sphere() } }
        SettingRow { title: "Phone can't connect?"; help: "Lets your phone through this computer's firewall (ufw or firewalld). Asks for your password"; icon: "shield"
            MButton { property bool working: false; text: working ? "Working…" : "Allow it"; icon: "shield"; kind: "tonal"; enabled: !working
                onClicked: { working = true; Sphere.openFirewall() }
                Connections { target: Sphere; function onMessage() { parent.working = false } function onPasswordNeeded() { parent.working = false } } } }
    }
    SectionTitle { text: "Paired phones" }
    SettingGroup {
        SettingRow { visible: Sphere.phones.length === 0; title: "No phones yet"; help: "Pair one and it shows up here"; icon: "mobile" }
        Repeater {
            model: Sphere.phones
            delegate: SettingRow {
                title: modelData.name
                icon: modelData.online ? "mobile_check" : "mobile"
                help: modelData.online ? "Connected now" : "Last seen " + new Date(modelData.seen).toLocaleString(Qt.locale(), Locale.ShortFormat) + ". Open Strata on it to connect"
                MButton { text: "Forget"; icon: "link_off"; kind: "text"; onClicked: Sphere.forget(modelData.key) }
            }
        }
    }

    // ---------------------------------------------------------------- each connected phone, like the phone's own Strata Sphere page
    property int rev: 0     // bumped when a phone reports in, so everything below re-reads
    Connections { target: Sphere; function onPhoneReport() { rev++ } }
    Connections { target: Library; function onChanged() { rev++ } }
    Repeater {
        model: Sphere.phones
        delegate: Column {
            id: ph
            required property var modelData
            readonly property string key: modelData.key
            readonly property var now: { rev; return Sphere.phoneNow(key) }
            readonly property var songs: { rev; return Sphere.phoneSongs(key) }
            readonly property int missingHere: { rev; return Sphere.phoneMissingHere(key) }
            readonly property int missingThere: { rev; return Sphere.phoneMissingThere(key) }
            visible: modelData.online
            width: parent.width
            spacing: 12

            SectionTitle { text: ph.modelData.name }

            // what's playing on the phone, with its controls
            Card {
                width: parent.width; height: 132
                visible: !!ph.now.title
                Row {
                    anchors.fill: parent; anchors.margins: 16; spacing: 16
                    Cover { width: 100; height: 100; source: ph.now.cover || ""; shape: "cookie9"; anchors.verticalCenter: parent.verticalCenter }
                    Column {
                        width: parent.width - 116 - controls.width - 16; anchors.verticalCenter: parent.verticalCenter; spacing: 4
                        MText { text: ph.now.playing ? "Playing on " + ph.modelData.name : "Paused on " + ph.modelData.name; role: "labelMedium"; color: Style.c.primary }
                        MText { width: parent.width; text: ph.now.title || ""; role: "titleLarge"; elide: Text.ElideRight }
                        MText { width: parent.width; text: ph.now.artist || ""; role: "bodyMedium"; color: Style.c.onSurfaceVariant; elide: Text.ElideRight }
                        MButton { text: "Play on this computer"; icon: "computer"; kind: "tonal"; onClicked: Sphere.playPhoneHere(ph.key) }
                    }
                    Row {
                        id: controls; spacing: 6; anchors.verticalCenter: parent.verticalCenter
                        IconButton { icon: "skip_previous"; onClicked: Sphere.phoneControl(ph.key, "previous"); tip: "Previous" }
                        IconButton { icon: ph.now.playing ? "pause" : "play_arrow"; iconFill: true; kind: "filled"; size: 52; onClicked: Sphere.phoneControl(ph.key, "toggle"); tip: ph.now.playing ? "Pause" : "Play" }
                        IconButton { icon: "skip_next"; onClicked: Sphere.phoneControl(ph.key, "next"); tip: "Next" }
                    }
                }
            }

            // keeping the two in step
            SettingGroup {
                width: parent.width
                SettingRow { title: "Get " + ph.modelData.name + "'s music"; icon: "download"
                    help: ph.songs.length === 0 ? "Waiting for the phone's song list…" : ph.missingHere === 0 ? "This computer has everything on the phone" : ph.missingHere + " song" + (ph.missingHere === 1 ? "" : "s") + " this computer doesn't have"
                    MButton { text: "Get them"; icon: "download"; kind: "tonal"; enabled: ph.missingHere > 0; onClicked: Sphere.getFromPhone(ph.key) } }
                SettingRow { title: "Send my music to " + ph.modelData.name; icon: "upload"
                    help: ph.songs.length === 0 ? "Waiting for the phone's song list…" : ph.missingThere === 0 ? "The phone has everything on this computer" : ph.missingThere + " song" + (ph.missingThere === 1 ? "" : "s") + " the phone doesn't have"
                    MButton { text: "Send them"; icon: "upload"; kind: "tonal"; enabled: ph.missingThere > 0; onClicked: Sphere.sendToPhone(ph.key) } }
            }

            // the phone's songs, each one gettable on its own
            SettingGroup {
                width: parent.width
                visible: ph.songs.length > 0
                SettingRow { title: "On " + ph.modelData.name; help: ph.songs.length + " song" + (ph.songs.length === 1 ? "" : "s"); icon: "library_music" }
                Repeater {
                    model: ph.songs.slice(0, 300)
                    delegate: SettingRow {
                        required property var modelData
                        title: modelData.title; help: (modelData.artist || "Unknown Artist") + (modelData.album ? " · " + modelData.album : "")
                        icon: modelData.here ? "check_circle" : "music_note"
                        MButton { visible: !modelData.here; text: "Get"; icon: "download"; kind: "text"; onClicked: Sphere.getFromPhone(ph.key, [modelData.id]) }
                        MText { visible: modelData.here; text: "On this computer"; role: "labelMedium"; color: Style.c.onSurfaceVariant }
                    }
                }
                SettingRow { visible: ph.songs.length > 300; title: "…and " + (ph.songs.length - 300) + " more"; icon: "more_horiz" }
            }
        }
    }

    MText { width: parent.width; wrapMode: Text.Wrap; role: "bodyMedium"; color: Style.c.onSurfaceVariant
        text: "Strata Sphere only talks to devices on your own network or your own VPN (Tailscale, ZeroTier, WireGuard), and only to phones you've paired. For a phone that isn't on the same Wi-Fi, install Tailscale on both and type this computer's Tailscale address on the phone. Songs sent from your phone land in “" + Library.downloadDir + "/From your phone”." }
}
