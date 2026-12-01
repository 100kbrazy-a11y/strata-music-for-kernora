#include "Integrations.h"
#include "Player.h"
#include "Prefs.h"
#include "Online.h"
#include "Library.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusInterface>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QUrl>
#include <QUuid>
#include <QtEndian>
#include <unistd.h>

static const char *kDiscordApp = "1573427664281407609";   // the same Discord application as the Mac and Android apps

// ---------------------------------------------------------------- Discord

Discord::Discord(Player *player, QObject *parent) : QObject(parent), m_player(player)
{
    connect(&m_sock, &QLocalSocket::connected, this, [this] { send(0, QJsonObject{{"v", 1}, {"client_id", QString::fromLatin1(kDiscordApp)}}); });
    connect(&m_sock, &QLocalSocket::readyRead, this, &Discord::onData);
    connect(&m_sock, &QLocalSocket::disconnected, this, [this] { m_ready = false; m_lastSent.clear(); emit connectedChanged(); m_retry.start(); });
    connect(&m_sock, &QLocalSocket::errorOccurred, this, [this] { if (m_sock.state() == QLocalSocket::UnconnectedState) m_retry.start(); });
    m_retry.setInterval(20000);
    m_retry.setSingleShot(true);
    connect(&m_retry, &QTimer::timeout, this, &Discord::tryConnect);
    m_debounce.setInterval(700);
    m_debounce.setSingleShot(true);
    connect(&m_debounce, &QTimer::timeout, this, &Discord::update);
    auto poke = [this] { m_debounce.start(); };
    connect(player, &Player::currentChanged, this, poke);
    connect(player, &Player::playingChanged, this, poke);
    connect(player, &Player::seeked, this, poke);
    connect(player, &Player::speedChanged, this, poke);
    connect(Prefs::instance(), &Prefs::changedKey, this, [this, poke](const QString &k) {
        if (!k.startsWith(QLatin1String("discord"))) return;
        if (k == QLatin1String("discord") && !Prefs::get("discord").toBool()) { if (m_ready) send(1, QJsonObject{{"cmd", "SET_ACTIVITY"}, {"args", QJsonObject{{"pid", int(getpid())}}}, {"nonce", QUuid::createUuid().toString(QUuid::WithoutBraces)}}); m_lastSent.clear(); return; }
        if (k == QLatin1String("discord")) tryConnect();
        poke();
    });
    QTimer::singleShot(3000, this, &Discord::tryConnect);
}

void Discord::tryConnect()
{
    if (!Prefs::get("discord").toBool() || m_sock.state() != QLocalSocket::UnconnectedState) return;
    // the Discord app (deb, Flatpak or Snap) listens on one of these
    QString runtime = qEnvironmentVariable("XDG_RUNTIME_DIR");
    if (runtime.isEmpty()) runtime = QStringLiteral("/run/user/") + QString::number(getuid());
    QStringList dirs = {runtime, runtime + QStringLiteral("/app/com.discordapp.Discord"), runtime + QStringLiteral("/app/com.discordapp.DiscordCanary"),
                        runtime + QStringLiteral("/snap.discord"), runtime + QStringLiteral("/.flatpak/dev.vencord.Vesktop/xdg-run"),
                        runtime + QStringLiteral("/app/dev.vencord.Vesktop"), QStringLiteral("/tmp")};
    for (const QString &d : dirs)
        for (int i = 0; i < 10; ++i) {
            const QString p = d + QStringLiteral("/discord-ipc-") + QString::number(i);
            if (QFile::exists(p)) { m_sock.connectToServer(p); return; }
        }
    m_retry.start();
}

void Discord::send(int op, const QJsonObject &o)
{
    const QByteArray body = QJsonDocument(o).toJson(QJsonDocument::Compact);
    QByteArray frame(8, 0);
    qToLittleEndian<qint32>(op, frame.data());
    qToLittleEndian<qint32>(qint32(body.size()), frame.data() + 4);
    m_sock.write(frame + body);
    m_sock.flush();
}

void Discord::onData()
{
    m_buf += m_sock.readAll();
    while (m_buf.size() >= 8) {
        const qint32 op = qFromLittleEndian<qint32>(m_buf.constData());
        const qint32 len = qFromLittleEndian<qint32>(m_buf.constData() + 4);
        if (m_buf.size() < 8 + len) break;
        const QJsonObject o = QJsonDocument::fromJson(m_buf.mid(8, len)).object();
        m_buf.remove(0, 8 + len);
        if (op == 1 && o.value("evt").toString() == QLatin1String("READY")) { m_ready = true; emit connectedChanged(); update(); }
        else if (op == 2) m_sock.disconnectFromServer();   // closed by Discord
        else if (op == 3) send(4, o);                      // ping → pong
    }
}

static QString pad(QString s)
{
    // Discord wants 2 to 128 characters
    if (s.size() < 2) s += QStringLiteral("  ");
    return s.left(128);
}

void Discord::update()
{
    if (!m_ready || !Prefs::get("discord").toBool()) return;
    const QVariantMap s = m_player->current();
    QJsonObject args{{"pid", int(getpid())}};
    const bool hide = s.isEmpty() || (!m_player->playing() && Prefs::get("discordHidePaused").toBool());
    if (!hide) {
        const QString title = s.value("title").toString(), artist = s.value("artist").toString(), album = s.value("rawAlbum").toString();
        // a cover address Discord can show (it can't see files on this computer): looked up once per album
        const QString key = artist + '|' + album + '|' + title;
        if (Prefs::get("discordCover").toBool() && m_coverFor != key) {
            m_coverFor = key;
            m_coverUrl.clear();
            Online::instance()->coverUrl(artist, album, title, [this, key](const QString &url) { if (m_coverFor == key) { m_coverUrl = url; update(); } });
        }
        QJsonObject act{{"type", 2}, {"details", pad(title)}, {"state", pad(artist)}, {"status_display_type", 1}};
        QJsonObject assets;
        if (Prefs::get("discordCover").toBool() && !m_coverUrl.isEmpty()) assets["large_image"] = m_coverUrl;
        if (!album.isEmpty()) assets["large_text"] = pad(album);
        if (!assets.isEmpty()) act["assets"] = assets;
        if (m_player->playing() && Prefs::get("discordTimeline").toBool()) {
            const double speed = std::max(0.25, m_player->speed());
            const qint64 now = QDateTime::currentMSecsSinceEpoch();
            const qint64 start = now - qint64(m_player->position() * 1000 / speed);
            act["timestamps"] = QJsonObject{{"start", start}, {"end", start + qint64(m_player->duration() * 1000 / speed)}};
        }
        args["activity"] = act;
    }
    const QString sig = QString::fromUtf8(QJsonDocument(args).toJson(QJsonDocument::Compact));
    if (sig == m_lastSent) return;
    m_lastSent = sig;
    send(1, QJsonObject{{"cmd", "SET_ACTIVITY"}, {"args", args}, {"nonce", QUuid::createUuid().toString(QUuid::WithoutBraces)}});
}

// ---------------------------------------------------------------- MPRIS

void MprisRoot::Raise() { emit raiseRequested(); }
void MprisRoot::Quit() { QCoreApplication::quit(); }

MprisPlayer::MprisPlayer(QObject *parent, Player *player) : QDBusAbstractAdaptor(parent), m_player(player)
{
    connect(player, &Player::playingChanged, this, [this] { changed({"PlaybackStatus"}); });
    connect(player, &Player::currentChanged, this, [this] { changed({"Metadata", "PlaybackStatus"}); });
    connect(player, &Player::modeChanged, this, [this] { changed({"LoopStatus", "Shuffle"}); });
    connect(player, &Player::volumeChanged, this, [this] { changed({"Volume"}); });
    connect(player, &Player::speedChanged, this, [this] { changed({"Rate"}); });
    connect(player, &Player::seeked, this, [this](double p) { emit Seeked(qlonglong(p * 1e6)); });
}

void MprisPlayer::changed(const QStringList &props)
{
    QVariantMap map;
    for (const QString &p : props) map[p] = property(p.toUtf8().constData());
    QDBusMessage sig = QDBusMessage::createSignal(QStringLiteral("/org/mpris/MediaPlayer2"), QStringLiteral("org.freedesktop.DBus.Properties"), QStringLiteral("PropertiesChanged"));
    sig << QStringLiteral("org.mpris.MediaPlayer2.Player") << map << QStringList();
    QDBusConnection::sessionBus().send(sig);
}

QString MprisPlayer::status() const
{
    if (!m_player->hasSong()) return QStringLiteral("Stopped");
    return m_player->playing() ? QStringLiteral("Playing") : QStringLiteral("Paused");
}
QString MprisPlayer::loop() const { return m_player->repeat() == 2 ? QStringLiteral("Track") : m_player->repeat() == 1 ? QStringLiteral("Playlist") : QStringLiteral("None"); }
void MprisPlayer::setLoop(const QString &v) { m_player->setRepeat(v == QLatin1String("Track") ? 2 : v == QLatin1String("Playlist") ? 1 : 0); }
double MprisPlayer::rate() const { return m_player->speed(); }
void MprisPlayer::setRate(double r) { if (r > 0) m_player->setSpeed(r); }
bool MprisPlayer::shuffle() const { return m_player->shuffle(); }
void MprisPlayer::setShuffle(bool on) { m_player->setShuffle(on); }
double MprisPlayer::volume() const { return m_player->volume(); }
void MprisPlayer::setVolume(double v) { m_player->setVolume(v); }
qlonglong MprisPlayer::position() const { return qlonglong(m_player->position() * 1e6); }

QVariantMap MprisPlayer::metadata() const
{
    const QVariantMap s = m_player->current();
    if (s.isEmpty()) return {};
    QVariantMap m;
    m["mpris:trackid"] = QVariant::fromValue(QDBusObjectPath(QStringLiteral("/org/strata/track/") + s.value("id").toString()));
    m["mpris:length"] = qlonglong(m_player->duration() * 1e6);
    m["xesam:title"] = s.value("title");
    m["xesam:artist"] = QStringList{s.value("artist").toString()};
    m["xesam:album"] = s.value("album");
    if (!s.value("albumArtist").toString().isEmpty()) m["xesam:albumArtist"] = QStringList{s.value("albumArtist").toString()};
    if (!s.value("genre").toString().isEmpty()) m["xesam:genre"] = QStringList{s.value("genre").toString()};
    if (s.value("track").toInt() > 0) m["xesam:trackNumber"] = s.value("track").toInt();
    m["xesam:url"] = QUrl::fromLocalFile(s.value("path").toString()).toString();
    if (!s.value("cover").toString().isEmpty()) m["mpris:artUrl"] = QUrl::fromLocalFile(s.value("cover").toString()).toString();
    m["xesam:useCount"] = s.value("plays");
    return m;
}

void MprisPlayer::Next() { m_player->next(); }
void MprisPlayer::Previous() { m_player->previous(); }
void MprisPlayer::Pause() { m_player->pause(); }
void MprisPlayer::PlayPause() { m_player->toggle(); }
void MprisPlayer::Stop() { m_player->pause(); m_player->seek(0); }
void MprisPlayer::Play() { m_player->play(); }
void MprisPlayer::Seek(qlonglong offset) { m_player->seekBy(offset / 1e6); }
void MprisPlayer::SetPosition(const QDBusObjectPath &, qlonglong position) { m_player->seek(position / 1e6); }
void MprisPlayer::OpenUri(const QString &uri) { Library::instance()->addFiles({uri}); }

Mpris::Mpris(Player *player, QObject *parent) : QObject(parent)
{
    m_root = new MprisRoot(this);
    new MprisPlayer(this, player);
    connect(m_root, &MprisRoot::raiseRequested, this, &Mpris::raiseRequested);
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) return;
    bus.registerObject(QStringLiteral("/org/mpris/MediaPlayer2"), this);
    bus.registerService(QStringLiteral("org.mpris.MediaPlayer2.strata_music"));
}

// ---------------------------------------------------------------- notifications

Notifier::Notifier(Player *player, QObject *parent) : QObject(parent), m_player(player)
{
    connect(player, &Player::songStarted, this, [this] {
        if (!Prefs::get("notifySong").toBool() || m_active) return;
        const QVariantMap s = m_player->current();
        notify(s.value("title").toString(), s.value("artist").toString() + QStringLiteral(" · ") + s.value("album").toString(), s.value("cover").toString());
    });
}

void Notifier::notify(const QString &title, const QString &body, const QString &icon)
{
    QDBusInterface n(QStringLiteral("org.freedesktop.Notifications"), QStringLiteral("/org/freedesktop/Notifications"), QStringLiteral("org.freedesktop.Notifications"));
    if (!n.isValid()) return;
    QVariantMap hints{{"desktop-entry", "strata-music"}, {"category", "x-gnome.music"}};
    QDBusMessage r = n.call(QStringLiteral("Notify"), QStringLiteral("Strata Music"), m_lastId, icon.isEmpty() ? QStringLiteral("strata-music") : icon,
                            title, body, QStringList(), hints, 5000);
    if (!r.arguments().isEmpty()) m_lastId = r.arguments().first().toUInt();
}
