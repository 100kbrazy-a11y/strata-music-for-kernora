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
                help: modelData.online ? "Connected now" : "Last seen " + new Date(modelData.seen).toLocaleString(Qt.locale(), Locale.ShortFormat)
                MButton { text: "Forget"; icon: "link_off"; kind: "text"; onClicked: Sphere.forget(modelData.key) }
            }
        }
    }
    MText { width: parent.width; wrapMode: Text.Wrap; role: "bodyMedium"; color: Style.c.onSurfaceVariant
        text: "Strata Sphere only talks to devices on your own network or your own VPN (Tailscale, ZeroTier, WireGuard), and only to phones you've paired. For a phone that isn't on the same Wi-Fi, install Tailscale on both and type this computer's Tailscale address on the phone. Songs sent from your phone land in “" + Library.downloadDir + "/From your phone”." }
}
