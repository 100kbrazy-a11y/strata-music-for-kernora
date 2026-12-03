#include "Sphere.h"
#include "Common.h"
#include "Player.h"
#include "Library.h"
#include "Prefs.h"
#include "Decoder.h"
#include "Online.h"
#include <QRegularExpression>
#include <QTcpSocket>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QNetworkInterface>
#include <QProcess>
#include <algorithm>
#include <QTimer>
#include <QElapsedTimer>
#include <memory>
#include <QHostInfo>
#include <QDateTime>
#include <QUrl>
#include <QUrlQuery>
#include <QRandomGenerator>
#include <QCryptographicHash>
#include <QStandardPaths>
#include <QTemporaryFile>
#include <QCoreApplication>
#include <QPainter>
#include <QPainterPath>
#include <QSvgRenderer>
#include <QtMath>
#include <qrencode.h>

static constexpr quint16 kPort = 8737;      // the HTTP API
static constexpr quint16 kBeacon = 8738;    // "I'm here" broadcasts
static constexpr qint64 kMaxUpload = 1024LL * 1024 * 1024;
static Sphere *s_instance = nullptr;

static qint64 nowMs() { return QDateTime::currentMSecsSinceEpoch(); }

static bool isLocal(const QHostAddress &a0)
{
    bool v4 = false;
    const QHostAddress a(a0.toIPv4Address(&v4));
    const QHostAddress x = v4 ? a : a0;
    if (x.isLoopback() || x.isLinkLocal() || x.isSiteLocal() || x.isUniqueLocalUnicast()) return true;
    if (!v4) return false;
    const quint32 n = a.toIPv4Address();   // 10/8, 172.16/12, 192.168/16 and 100.64/10 (hotspots, Tailscale)
    return (n >> 24) == 10 || (n >> 20) == 0xAC1 || (n >> 16) == 0xC0A8 || (n >> 22) == (0x6440 >> 6);
}

struct Sphere::Conn {
    QByteArray buf;
    bool headDone = false;
    QByteArray method, path;
    QUrlQuery query;
    QHash<QByteArray, QByteArray> headers;
    qint64 length = 0, got = 0;
    QByteArray body;
    QTemporaryFile *tmp = nullptr;   // uploads are written straight to disk
    QFile *sending = nullptr;        // a song going out, in pieces
    qint64 sendLeft = 0;
    bool handled = false;
    ~Conn() { delete tmp; delete sending; }
};

Sphere::Sphere(Player *player, Library *library, QObject *parent)
    : QObject(parent), m_player(player), m_library(library)
{
    s_instance = this;
    m_id = Prefs::get("sphereId").toString();
    if (m_id.isEmpty()) {
        m_id = QString::number(QRandomGenerator::global()->generate64(), 36);
        Prefs::set("sphereId", m_id);
    }
    m_phones = QJsonDocument::fromJson(Prefs::get("spherePhones").toString().toUtf8()).array().toVariantList();

    connect(&m_server, &QTcpServer::newConnection, this, &Sphere::onConnection);
    m_announce.setInterval(3000);
    connect(&m_announce, &QTimer::timeout, this, &Sphere::announce);
    m_codeTimer.setInterval(5 * 60 * 1000);                     // a code shown for a while stops working
    connect(&m_codeTimer, &QTimer::timeout, this, &Sphere::newCode);
    m_bumpTimer.setSingleShot(true);
    m_bumpTimer.setInterval(60);
    connect(&m_bumpTimer, &QTimer::timeout, this, [this] { ++m_rev; flushWaiters(); });
    m_waitTimer.setInterval(1000);
    connect(&m_waitTimer, &QTimer::timeout, this, &Sphere::flushWaiters);

    for (auto sig : {&Player::currentChanged, &Player::playingChanged, &Player::volumeChanged, &Player::modeChanged, &Player::queueChanged})
        connect(m_player, sig, this, &Sphere::bump);
    connect(m_player, &Player::seeked, this, &Sphere::bump);

    newCode();
    if (enabled()) start();
}

Sphere *Sphere::instance() { return s_instance; }

bool Sphere::enabled() const { return Prefs::get("sphereEnabled").toBool(); }
void Sphere::setEnabled(bool on)
{
    if (on == enabled()) return;
    Prefs::set("sphereEnabled", on);
    on ? start() : stop();
    emit changed();
}

void Sphere::start()
{
    if (m_server.isListening()) return;
    if (!m_server.listen(QHostAddress::Any, kPort)) {
        emit message(tr("Strata Sphere couldn't start: %1").arg(m_server.errorString()));
        emit changed();
        return;
    }
    m_udp.bind(QHostAddress::AnyIPv4, 0);
    m_announce.start();
    m_codeTimer.start();
    m_waitTimer.start();
    announce();
    emit changed();
    emit pairChanged();
}

void Sphere::openFirewall() { runFirewall(QString()); }
void Sphere::openFirewallWithPassword(const QString &password) { runFirewall(password); }

void Sphere::runFirewall(const QString &password)
{
    QProcess *p = Strata::startAsRoot(this, QStringLiteral("/usr/share/strata-music/kernora/strata-sphere-firewall"), {}, password);
    // artificial time: the firewall answers in a few ms, but "Working…" stays up long enough to be read, then a clear ✓
    auto clock = std::make_shared<QElapsedTimer>(); clock->start();
    auto say = [this, clock](const QString &m) { QTimer::singleShot(std::max<qint64>(0, 700 - clock->elapsed()), this, [this, m] { emit message(m); }); };
    auto started = std::make_shared<QProcess::ProcessError>(QProcess::UnknownError);
    connect(p, &QProcess::errorOccurred, this, [started](QProcess::ProcessError e) { if (e == QProcess::FailedToStart) *started = e; });
    connect(p, &QProcess::finished, this, [this, p, started, password, say](int code, QProcess::ExitStatus) {
        const QString out = QString::fromUtf8(p->readAllStandardOutput()).trimmed(), err = QString::fromUtf8(p->readAllStandardError()).trimmed();
        p->deleteLater();
        if (code == 0) { say(QStringLiteral("✓ ") + (out.isEmpty() ? tr("Done") : out)); return; }
        if (password.isEmpty() && Strata::needsOwnPrompt(code, err, *started)) { emit passwordNeeded(QString()); return; }
        if (!password.isEmpty() && Strata::wrongPassword(err)) { emit passwordNeeded(tr("That password didn't work")); return; }
        say(code == 126 ? tr("Cancelled") : tr("Couldn't change the firewall"));
    });
}

void Sphere::stop()
{
    m_server.close();
    m_announce.stop();
    m_waitTimer.stop();
    m_udp.close();
    for (QTcpSocket *s : m_conns.keys()) s->abort();
    emit changed();
}

QStringList Sphere::addresses() const
{
    QStringList out;
    for (const QNetworkInterface &i : QNetworkInterface::allInterfaces()) {
        const auto f = i.flags();
        if (!(f & QNetworkInterface::IsUp) || !(f & QNetworkInterface::IsRunning) || (f & QNetworkInterface::IsLoopBack)) continue;
        const bool overlay = i.name().startsWith("tailscale") || i.name().startsWith("zt") || i.name().startsWith("wg");   // VPNs that reach the phone from anywhere
        if ((i.type() == QNetworkInterface::Virtual && !overlay) || i.name().startsWith("docker") || i.name().startsWith("veth") || i.name().startsWith("br-")) continue;
        for (const QNetworkAddressEntry &e : i.addressEntries()) {
            const QHostAddress a = e.ip();
            if (a.protocol() == QAbstractSocket::IPv4Protocol && isLocal(a)) out << a.toString();
        }
    }
    // Wi-Fi first: wlan / wlp names
    std::stable_sort(out.begin(), out.end(), [](const QString &a, const QString &b) { return a.startsWith("192.168.") && !b.startsWith("192.168."); });
    return out;
}

QString Sphere::address() const
{
    const QStringList a = addresses();
    return a.isEmpty() ? QString() : a.first() + ":" + QString::number(kPort);
}

QString Sphere::computerName() const
{
    QString n = QHostInfo::localHostName();
    const QString user = qEnvironmentVariable("USER");
    if (n.isEmpty() || n == "localhost") n = user.isEmpty() ? tr("This computer") : user + tr("'s computer");
    return n;
}

void Sphere::newCode()
{
    m_code = QString::number(100000 + QRandomGenerator::global()->bounded(900000));
    m_badTries = 0;
    if (qEnvironmentVariableIsSet("STRATA_DEBUG")) qInfo("sphere code %s", qPrintable(m_code));
    emit pairChanged();
}

QString Sphere::pairLink() const
{
    // strata://sphere?h=192.168.1.20,10.0.0.4&p=8737&c=123456&n=Desk&id=abc
    QUrlQuery q;
    q.addQueryItem("h", addresses().join(','));
    q.addQueryItem("p", QString::number(kPort));
    q.addQueryItem("c", m_code);
    q.addQueryItem("n", computerName());
    q.addQueryItem("id", m_id);
    QUrl u("strata://sphere");
    u.setQuery(q);
    return u.toString(QUrl::FullyEncoded);
}

QVariantList Sphere::phones() const
{
    QVariantList out;
    const qint64 t = nowMs();
    for (const QVariant &v : m_phones) {
        QVariantMap m = v.toMap();
        const qint64 seen = m_seen.value(m.value("key").toString(), qint64(m.value("seen").toDouble()));
        m["seen"] = double(seen);
        m["online"] = t - seen < 40000;
        out << m;
    }
    return out;
}

QString Sphere::activePhone() const
{
    QString best; qint64 when = 0;
    for (const QVariant &v : m_phones) {
        const QVariantMap m = v.toMap();
        const qint64 s = m_seen.value(m.value("key").toString());
        if (s > when && nowMs() - s < 40000) { when = s; best = m.value("name").toString(); }
    }
    return best;
}

void Sphere::forget(const QString &key)
{
    for (int i = 0; i < m_phones.size(); ++i)
        if (m_phones[i].toMap().value("key").toString() == key) { m_phones.removeAt(i); break; }
    m_seen.remove(key);
    savePhones();
}

void Sphere::savePhones()
{
    Prefs::set("spherePhones", QString::fromUtf8(QJsonDocument(QJsonArray::fromVariantList(m_phones)).toJson(QJsonDocument::Compact)));
    emit phonesChanged();
}

void Sphere::announce()
{
    const QByteArray d = QJsonDocument(QJsonObject{{"strata", 1}, {"id", m_id}, {"name", computerName()}, {"port", kPort}}).toJson(QJsonDocument::Compact);
    for (const QNetworkInterface &i : QNetworkInterface::allInterfaces()) {
        if (!(i.flags() & QNetworkInterface::CanBroadcast) || !(i.flags() & QNetworkInterface::IsUp)) continue;
        for (const QNetworkAddressEntry &e : i.addressEntries())
            if (!e.broadcast().isNull() && isLocal(e.ip())) m_udp.writeDatagram(d, e.broadcast(), kBeacon);
    }
    static int tick = 0;
    if (++tick % 5 == 0) emit phonesChanged();   // the "online" dots
}

// ---------------------------------------------------------------- HTTP

void Sphere::onConnection()
{
    while (QTcpSocket *s = m_server.nextPendingConnection()) {
        if (!isLocal(s->peerAddress())) { s->abort(); s->deleteLater(); continue; }   // only the local network
        auto *c = new Conn;
        m_conns.insert(s, c);
        connect(s, &QTcpSocket::readyRead, this, [this, s] { onData(s); });
        connect(s, &QTcpSocket::bytesWritten, this, [this, s] {
            Conn *c = m_conns.value(s);
            if (!c || !c->sending) return;
            while (c->sendLeft > 0 && s->bytesToWrite() < 512 * 1024) {
                const QByteArray piece = c->sending->read(qMin<qint64>(c->sendLeft, 256 * 1024));
                if (piece.isEmpty()) { c->sendLeft = 0; break; }
                c->sendLeft -= piece.size();
                s->write(piece);
            }
            if (c->sendLeft <= 0 && s->bytesToWrite() == 0) { delete c->sending; c->sending = nullptr; s->disconnectFromHost(); }
        });
        connect(s, &QTcpSocket::disconnected, this, [this, s] {
            delete m_conns.take(s);
            s->deleteLater();
        });
    }
}

void Sphere::onData(QTcpSocket *s)
{
    Conn *c = m_conns.value(s);
    if (!c) return;
    if (!c->headDone) {
        c->buf += s->readAll();
        const int end = c->buf.indexOf("\r\n\r\n");
        if (end < 0) { if (c->buf.size() > 64 * 1024) s->abort(); return; }
        const QList<QByteArray> lines = c->buf.left(end).split('\n');
        const QList<QByteArray> first = lines.value(0).trimmed().split(' ');
        if (first.size() < 2) { s->abort(); return; }
        c->method = first[0];
        const QUrl u = QUrl::fromEncoded(first[1]);
        c->path = u.path().toUtf8();
        c->query = QUrlQuery(u);
        for (int i = 1; i < lines.size(); ++i) {
            const int k = lines[i].indexOf(':');
            if (k > 0) c->headers.insert(lines[i].left(k).trimmed().toLower(), lines[i].mid(k + 1).trimmed());
        }
        c->length = c->headers.value("content-length").toLongLong();
        c->headDone = true;
        const QByteArray rest = c->buf.mid(end + 4);
        c->buf.clear();
        if (c->length > kMaxUpload) { reply(s, 413, R"({"error":"too big"})"); return; }
        if (c->length > 1024 * 1024 || c->path == "/upload") {
            c->tmp = new QTemporaryFile(QDir::tempPath() + "/strata-sphere-XXXXXX");
            if (!c->tmp->open()) { reply(s, 500, R"({"error":"no space"})"); return; }
            c->tmp->write(rest);
        } else c->body = rest;
        c->got = rest.size();
    } else {
        const QByteArray d = s->readAll();
        c->got += d.size();
        if (c->tmp) c->tmp->write(d); else c->body += d;
    }
    if (c->got >= c->length && !c->handled) { c->handled = true; handle(s, c); }
}

void Sphere::reply(QTcpSocket *s, int code, const QByteArray &body, const QByteArray &type, const QList<QPair<QByteArray, QByteArray>> &headers)
{
    static const QHash<int, QByteArray> words{{200, "OK"}, {206, "Partial Content"}, {400, "Bad Request"}, {401, "Unauthorized"},
        {403, "Forbidden"}, {404, "Not Found"}, {413, "Payload Too Large"}, {416, "Range Not Satisfiable"}, {429, "Too Many Requests"}, {500, "Server Error"}};
    QByteArray h = "HTTP/1.1 " + QByteArray::number(code) + " " + words.value(code, "OK") + "\r\n";
    h += "Content-Type: " + type + "\r\nContent-Length: " + QByteArray::number(body.size()) + "\r\nConnection: close\r\nCache-Control: no-store\r\n";
    for (const auto &p : headers) h += p.first + ": " + p.second + "\r\n";
    s->write(h + "\r\n" + body);
    s->disconnectFromHost();
}

void Sphere::replyJson(QTcpSocket *s, const QVariant &v, int code)
{
    reply(s, code, QJsonDocument::fromVariant(v).toJson(QJsonDocument::Compact));
}

void Sphere::sendFile(QTcpSocket *s, const QString &path, const QByteArray &range, const QByteArray &type)
{
    auto *f = new QFile(path);
    if (!f->open(QIODevice::ReadOnly)) { delete f; reply(s, 404, R"({"error":"missing"})"); return; }
    const qint64 size = f->size();
    qint64 from = 0, to = size - 1;
    bool partial = false;
    if (range.startsWith("bytes=")) {
        const QList<QByteArray> p = range.mid(6).split(',').first().split('-');
        if (!p.value(0).isEmpty()) { from = p[0].toLongLong(); if (!p.value(1).isEmpty()) to = qMin(size - 1, p[1].toLongLong()); }
        else if (!p.value(1).isEmpty()) from = qMax<qint64>(0, size - p[1].toLongLong());
        if (from >= size || from > to) {
            delete f;
            reply(s, 416, "", "text/plain", {{"Content-Range", "bytes */" + QByteArray::number(size)}});
            return;
        }
        partial = true;
    }
    QByteArray h = partial ? "HTTP/1.1 206 Partial Content\r\n" : "HTTP/1.1 200 OK\r\n";
    h += "Content-Type: " + type + "\r\nContent-Length: " + QByteArray::number(to - from + 1) + "\r\nAccept-Ranges: bytes\r\nConnection: close\r\n";
    if (partial) h += "Content-Range: bytes " + QByteArray::number(from) + "-" + QByteArray::number(to) + "/" + QByteArray::number(size) + "\r\n";
    s->write(h + "\r\n");
    f->seek(from);
    Conn *c = m_conns.value(s);
    c->sending = f;
    c->sendLeft = to - from + 1;
    emit s->bytesWritten(0);   // starts the pump
}

QString Sphere::authorise(Conn *c)
{
    QString key = QString::fromUtf8(c->headers.value("x-strata-key"));
    if (key.isEmpty()) key = c->query.queryItemValue("k");
    if (key.isEmpty()) return {};
    for (int i = 0; i < m_phones.size(); ++i) {
        QVariantMap m = m_phones[i].toMap();
        if (m.value("key").toString() != key) continue;
        const qint64 t = nowMs();
        const bool wasOff = t - m_seen.value(key) > 40000;
        m_seen[key] = t;
        if (t - qint64(m.value("seen").toDouble()) > 10 * 60 * 1000) { m["seen"] = double(t); m_phones[i] = m; savePhones(); }
        else if (wasOff) emit phonesChanged();
        return key;
    }
    return {};
}

static QByteArray mimeOf(const QString &path)
{
    const QString e = QFileInfo(path).suffix().toLower();
    if (e == "mp3") return "audio/mpeg";
    if (e == "m4a" || e == "mp4" || e == "aac" || e == "alac") return "audio/mp4";
    if (e == "flac") return "audio/flac";
    if (e == "ogg" || e == "oga") return "audio/ogg";
    if (e == "opus") return "audio/ogg";
    if (e == "wav") return "audio/wav";
    if (e == "webm" || e == "weba") return "audio/webm";
    if (e == "aif" || e == "aiff") return "audio/aiff";
    return "application/octet-stream";
}

void Sphere::handle(QTcpSocket *s, Conn *c)
{
    const QByteArray p = c->path;
    const QByteArray m = c->method;

    if (p == "/hello") {
        replyJson(s, QVariantMap{{"app", "strata-music"}, {"id", m_id}, {"name", computerName()}, {"version", QCoreApplication::applicationVersion()},
                                 {"paired", !authorise(c).isEmpty()}});
        return;
    }
    if (p == "/pair" && m == "POST") {
        if (nowMs() < m_lockedUntil) { replyJson(s, QVariantMap{{"error", "wait"}}, 429); return; }
        const QVariantMap b = QJsonDocument::fromJson(c->body).toVariant().toMap();
        if (b.value("code").toString() != m_code) {
            if (++m_badTries >= 5) { m_lockedUntil = nowMs() + 60000; newCode(); }
            replyJson(s, QVariantMap{{"error", "code"}}, 403);
            return;
        }
        const QString name = b.value("name").toString().left(60).trimmed();
        const QString key = QCryptographicHash::hash(QByteArray::number(QRandomGenerator::global()->generate64()) + QByteArray::number(nowMs())
                                                     + QByteArray::number(QRandomGenerator::global()->generate64()), QCryptographicHash::Sha256).toHex().left(40);
        m_phones << QVariantMap{{"key", key}, {"name", name.isEmpty() ? tr("Phone") : name}, {"added", double(nowMs())}, {"seen", double(nowMs())}};
        m_seen[key] = nowMs();
        savePhones();
        newCode();   // a code only works once
        emit paired(name);
        replyJson(s, QVariantMap{{"key", key}, {"id", m_id}, {"name", computerName()}});
        return;
    }

    const QString who = authorise(c);
    if (who.isEmpty()) { replyJson(s, QVariantMap{{"error", "pair"}}, 401); return; }

    if (p == "/state") {
        const int since = c->query.queryItemValue("since").toInt();
        // long poll: answers when something changes (or when this phone has been asked to do something)
        if (since > 0 && since >= m_rev && m_jobs.value(who).isEmpty()) { m_waiters << Waiter{s, since, nowMs() + 25000, who}; return; }
        replyJson(s, stateFor(who));
        return;
    }
    // the phone tells this computer what it's playing and what songs it has, so the settings here can show and sync them
    if (p == "/phone/report" && m == "POST") {
        const QVariantMap b = QJsonDocument::fromJson(c->tmp ? (c->tmp->flush(), c->tmp->seek(0), c->tmp->readAll()) : c->body).toVariant().toMap();
        if (b.contains("now")) { QVariantMap n = b.value("now").toMap(); n["at"] = double(nowMs()); n["cover"] = m_now.value(who).value("cover"); if (n.value("id") != m_now.value(who).value("id")) n["cover"] = QString(); m_now[who] = n; }
        if (b.contains("songs")) m_songs[who] = b.value("songs").toList();
        replyJson(s, QVariantMap{{"ok", true}});
        emit phoneReport(who);
        return;
    }
    if (p == "/phone/cover" && m == "POST") {
        const QByteArray img = c->tmp ? (c->tmp->flush(), c->tmp->seek(0), c->tmp->readAll()) : c->body;
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + QStringLiteral("/strata-music/phones");
        QDir().mkpath(dir);
        const QString f = dir + '/' + who.left(12) + '-' + QString::number(nowMs()) + QStringLiteral(".jpg");
        QFile out(f);
        if (!img.isEmpty() && out.open(QIODevice::WriteOnly)) { out.write(img); out.close();
            const QString old = QUrl(m_now.value(who).value("cover").toString()).toLocalFile(); if (!old.isEmpty()) QFile::remove(old);
            m_now[who]["cover"] = QUrl::fromLocalFile(f).toString(); emit phoneReport(who); }
        replyJson(s, QVariantMap{{"ok", true}});
        return;
    }
    if (p == "/phone/ack" && m == "POST") {
        const QStringList done = QJsonDocument::fromJson(c->body).toVariant().toMap().value("ids").toStringList();
        QVariantList left;
        for (const QVariant &j : m_jobs.value(who)) if (!done.contains(j.toMap().value("job").toString())) left << j;
        m_jobs[who] = left;
        replyJson(s, QVariantMap{{"ok", true}});
        return;
    }
    if (p == "/library") { replyJson(s, library()); return; }
    // "what time is it there?": the phone asks a few times and works out how far apart the two clocks are, so the
    // device that isn't playing shows the lyrics at exactly the same moment as the one that is
    if (p == "/time") { replyJson(s, QVariantMap{{"now", double(nowMs())}}); return; }
    if (p == "/cmd" && m == "POST") {
        command(QJsonDocument::fromJson(c->body).toVariant().toMap());
        replyJson(s, QVariantMap{{"ok", true}});
        return;
    }
    if (p.startsWith("/song/")) {
        const Song *song = m_library->song(QString::fromUtf8(p.mid(6)));
        if (!song) { reply(s, 404, R"({"error":"missing"})"); return; }
        sendFile(s, song->path, c->headers.value("range"), mimeOf(song->path));
        return;
    }
    if (p.startsWith("/cover/")) {
        const Song *song = m_library->song(QString::fromUtf8(p.mid(7)));
        const QString f = song ? m_library->coverPath(*song) : QString();
        if (f.isEmpty() || !QFile::exists(f)) { reply(s, 404, "", "text/plain"); return; }
        sendFile(s, f, {}, "image/jpeg");
        return;
    }
    // artist pictures go both ways, so whichever device found one first shares it with the other
    if (p == "/artist") {
        const QString f = Online::artistPictureFile(c->query.queryItemValue("name", QUrl::FullyDecoded));
        if (!QFile::exists(f)) { reply(s, 404, "", "text/plain"); return; }
        sendFile(s, f, {}, "image/jpeg");
        return;
    }
    if (p == "/artistup" && m == "POST") {
        const QString f = Online::artistPictureFile(c->query.queryItemValue("name", QUrl::FullyDecoded));
        const QByteArray img = c->tmp ? (c->tmp->flush(), c->tmp->seek(0), c->tmp->readAll()) : c->body;
        bool saved = false;
        if (!img.isEmpty() && !QFile::exists(f)) {
            QDir().mkpath(QFileInfo(f).absolutePath());
            QFile out(f);
            if (out.open(QIODevice::WriteOnly)) { out.write(img); saved = true; }
        }
        replyJson(s, QVariantMap{{"ok", true}, {"saved", saved}});
        return;
    }
    if (p.startsWith("/coverup/") && m == "POST") {
        const QString id = QString::fromUtf8(p.mid(9));
        const Song *song = m_library->song(id);
        if (!song) { reply(s, 404, R"({"error":"missing"})"); return; }
        QByteArray img = c->tmp ? (c->tmp->flush(), c->tmp->seek(0), c->tmp->readAll()) : c->body;
        if (!img.isEmpty() && song->cover.isEmpty()) {
            QStringList all = m_library->idsOf(QStringLiteral("album:") + song->albumKey());
            if (all.isEmpty()) all << id;
            m_library->setCoverData(all, img);
        }
        replyJson(s, QVariantMap{{"ok", true}});
        return;
    }
    if (p == "/upload" && m == "POST") { finishUpload(s, c); return; }
    reply(s, 404, R"({"error":"what"})");
}

void Sphere::finishUpload(QTcpSocket *s, Conn *c)
{
    if (!c->tmp) { reply(s, 400, R"({"error":"empty"})"); return; }
    c->tmp->flush();
    const QUrlQuery &q = c->query;
    QString name = QFileInfo(q.queryItemValue("name", QUrl::FullyDecoded)).fileName();
    name.replace(QRegularExpression(R"([\\/:*?"<>|])"), "_");
    if (name.isEmpty()) name = "song.mp3";
    const QString artist = q.queryItemValue("artist", QUrl::FullyDecoded), title = q.queryItemValue("title", QUrl::FullyDecoded);
    const QString album = q.queryItemValue("album", QUrl::FullyDecoded);
    const QString dir = m_library->downloadDir() + "/From your phone";
    QDir().mkpath(dir);
    QString dest = dir + "/" + name;
    for (int n = 2; QFile::exists(dest); ++n) dest = dir + "/" + QFileInfo(name).completeBaseName() + " (" + QString::number(n) + ")." + QFileInfo(name).suffix();
    c->tmp->setAutoRemove(false);
    const QString from = c->tmp->fileName();
    c->tmp->close();
    if (!QFile::rename(from, dest)) { QFile::copy(from, dest); QFile::remove(from); }
    QFile::setPermissions(dest, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ReadGroup | QFileDevice::ReadOther);

    // the tags inside the file win; what the phone said fills the gaps
    const Decoder::Info info = Decoder::probe(dest, true);
    QVariantMap meta{{"title", info.title.isEmpty() ? (title.isEmpty() ? QFileInfo(dest).completeBaseName() : title) : info.title},
                     {"artist", info.artist.isEmpty() ? artist : info.artist}, {"album", info.album.isEmpty() ? album : info.album},
                     {"albumArtist", info.albumArtist}, {"year", info.year}, {"genre", info.genre}, {"track", info.track}};
    const QString id = m_library->addDownloaded(dest, meta, info.cover);
    replyJson(s, QVariantMap{{"id", id}});
    if (const Song *added = m_library->song(id); added && added->cover.isEmpty())
        QTimer::singleShot(4000, this, [id] { if (Online *o = Online::instance()) o->findCoversFor({id}); });   // gives the phone's own cover a moment to arrive first
    if (q.queryItemValue("play") == "1") {                 // "Play on computer" from the phone: carry on from the same second
        const double at = q.queryItemValue("at").toDouble();
        m_player->playSongs({id}, 0, tr("From your phone"));
        if (at > 1) QTimer::singleShot(250, m_player, [this, at] { m_player->seek(at); });
    }
    emit message(tr("%1 arrived from your phone").arg(meta.value("title").toString()));
}

static QVariantMap brief(const QVariantMap &m)
{
    return {{"id", m.value("id")}, {"title", m.value("title")}, {"artist", m.value("artist")}, {"album", m.value("album")},
            {"duration", m.value("duration")}, {"cover", !m.value("cover").toString().isEmpty()}};
}

QVariantMap Sphere::state() const
{
    QVariantList next;
    const QVariantList up = m_player->upNext();
    for (int i = 0; i < up.size() && i < 50; ++i) next << brief(up[i].toMap());
    return {{"rev", m_rev}, {"playing", m_player->playing()}, {"position", m_player->position()}, {"duration", m_player->duration()},
            {"at", double(nowMs())}, {"song", m_player->hasSong() ? QVariant(brief(m_player->current())) : QVariant()},
            {"volume", m_player->volume()}, {"shuffle", m_player->shuffle()}, {"repeat", m_player->repeat()},
            {"context", m_player->context()}, {"upNext", next}, {"name", computerName()}, {"library", m_library->revision()}};
}

QVariantMap Sphere::library() const
{
    QVariantList songs;
    for (const Song &s : m_library->songs())
        songs << QVariantMap{{"id", s.id}, {"title", s.title}, {"artist", s.shownArtist()}, {"album", s.shownAlbum()}, {"albumArtist", s.albumArtist},
                             {"track", s.track}, {"disc", s.disc}, {"year", s.year}, {"genre", s.genre}, {"duration", s.duration},
                             {"size", double(s.size)}, {"ext", QFileInfo(s.path).suffix().toLower()}, {"cover", !s.cover.isEmpty()}, {"liked", s.liked > 0}};
    QVariantList lists;
    for (const QVariant &v : m_library->playlistList()) {
        const QVariantMap p = v.toMap();
        lists << QVariantMap{{"id", p.value("id")}, {"name", p.value("name")}, {"songs", m_library->idsOf("playlist:" + p.value("id").toString())}};
    }
    return {{"rev", m_library->revision()}, {"name", computerName()}, {"songs", songs}, {"playlists", lists}};
}

void Sphere::command(const QVariantMap &m)
{
    const QString d = m.value("do").toString();
    if (d == "play") m_player->play();
    else if (d == "pause") m_player->pause();
    else if (d == "toggle") m_player->toggle();
    else if (d == "next") m_player->next();
    else if (d == "previous") m_player->previous();
    else if (d == "seek") m_player->seek(m.value("t").toDouble());
    else if (d == "volume") m_player->setVolume(qBound(0.0, m.value("v").toDouble(), 1.0));
    else if (d == "shuffle") m_player->setShuffle(m.value("on").toBool());
    else if (d == "repeat") m_player->setRepeat(qBound(0, m.value("mode").toInt(), 2));
    else if (d == "playSongs") {
        m_player->playSongs(m.value("ids").toStringList(), m.value("start").toInt(), m.value("context").toString(), m.value("shuffle").toBool());
        const double at = m.value("at").toDouble();
        if (at > 1) QTimer::singleShot(250, m_player, [this, at] { m_player->seek(at); });
    }
    else if (d == "playNext") m_player->playNext(m.value("ids").toStringList());
    else if (d == "queue") m_player->addToQueue(m.value("ids").toStringList());
    else if (d == "jump") m_player->jumpTo(m.value("row").toInt());
    else if (d == "like") m_library->setLiked(m.value("ids").toStringList(), m.value("on").toBool());
    else if (d == "fill") {
        // the phone knows something this computer doesn't (an artist for an "Unknown Artist" song, its album):
        // only empty or unknown fields are filled, nothing the computer already knows is overwritten
        const QString id = m.value("id").toString();
        const QVariantMap now = m_library->get(id), in = m.value("fields").toMap();
        QVariantMap f;
        auto unknown = [](const QString &v) { return v.trimmed().isEmpty() || v.startsWith(QLatin1String("Unknown"), Qt::CaseInsensitive); };
        for (const char *k : {"artist", "album", "albumArtist", "year", "genre"}) {
            const QString key = QString::fromLatin1(k);
            if (unknown(now.value(key).toString()) && !unknown(in.value(key).toString())) f[key] = in.value(key);
        }
        if (!now.isEmpty() && !f.isEmpty()) m_library->editInfo({id}, f);
    }
    bump();
}

void Sphere::bump() { m_bumpTimer.start(); }

QVariantMap Sphere::stateFor(const QString &key) const
{
    QVariantMap st = state();
    const QVariantList jobs = m_jobs.value(key);
    if (!jobs.isEmpty()) st["jobs"] = jobs;
    return st;
}

void Sphere::queueJob(const QString &key, QVariantMap job)
{
    job["job"] = QString::number(nowMs()) + QString::number(QRandomGenerator::global()->bounded(1000));
    m_jobs[key] << job;
    flushWaiters();   // a phone waiting for news hears it straight away
}

// a song's identity across devices: its title and first artist, lower-case, letters and digits only
static QString songKey(const QString &title, const QString &artist)
{
    auto tidy = [](QString t) {
        t = t.toLower();
        t.remove(QRegularExpression(QStringLiteral(R"(\s*[\(\[](feat|ft|with|remaster|official|audio|lyrics?|explicit)[^\)\]]*[\)\]])")));
        t.replace(QRegularExpression(QStringLiteral(R"([^\p{L}\p{N}]+)")), QStringLiteral(" "));
        return t.trimmed();
    };
    QString a = artist;
    for (const char *sep : {",", " & ", " feat", " ft.", " x ", ";", " / "}) { const int i = a.indexOf(QLatin1String(sep), 0, Qt::CaseInsensitive); if (i > 0) a = a.left(i); }
    return tidy(title) + QChar(1) + tidy(a);
}

QSet<QString> Sphere::songKeysHere() const
{
    QSet<QString> out;
    for (const QVariant &v : library().value("songs").toList()) { const QVariantMap m = v.toMap(); out << songKey(m.value("title").toString(), m.value("artist").toString()); }
    return out;
}

QVariantMap Sphere::phoneNow(const QString &key) const { return m_now.value(key); }

QVariantList Sphere::phoneSongs(const QString &key) const
{
    const QSet<QString> here = songKeysHere();
    QVariantList out;
    for (const QVariant &v : m_songs.value(key)) { QVariantMap m = v.toMap(); m["here"] = here.contains(songKey(m.value("title").toString(), m.value("artist").toString())); out << m; }
    return out;
}

int Sphere::phoneMissingHere(const QString &key) const
{
    const QSet<QString> here = songKeysHere(); int n = 0;
    for (const QVariant &v : m_songs.value(key)) { const QVariantMap m = v.toMap(); if (!here.contains(songKey(m.value("title").toString(), m.value("artist").toString()))) ++n; }
    return n;
}

int Sphere::phoneMissingThere(const QString &key) const
{
    if (!m_songs.contains(key)) return 0;
    QSet<QString> there; for (const QVariant &v : m_songs.value(key)) { const QVariantMap m = v.toMap(); there << songKey(m.value("title").toString(), m.value("artist").toString()); }
    int n = 0;
    for (const QVariant &v : library().value("songs").toList()) { const QVariantMap m = v.toMap(); if (!there.contains(songKey(m.value("title").toString(), m.value("artist").toString()))) ++n; }
    return n;
}

void Sphere::phoneControl(const QString &key, const QString &what) { queueJob(key, {{"do", what}}); }
void Sphere::playOnPhone(const QString &key, const QStringList &ids0, bool shuffle)
{
    QStringList ids = ids0.mid(0, 500);
    if (shuffle) std::shuffle(ids.begin(), ids.end(), *QRandomGenerator::global());
    if (ids.isEmpty()) return;
    if (m_player->playing()) m_player->pause();   // the music moves to the phone
    queueJob(key, {{"do", "playSongs"}, {"ids", ids}});
}

void Sphere::playPhoneHere(const QString &key) { queueJob(key, {{"do", "handoff"}}); emit message(tr("Asking the phone…")); }

void Sphere::getFromPhone(const QString &key, const QStringList &phoneIds)
{
    QStringList ids = phoneIds;
    if (ids.isEmpty()) for (const QVariant &v : phoneSongs(key)) { const QVariantMap m = v.toMap(); if (!m.value("here").toBool()) ids << m.value("id").toString(); }
    if (ids.isEmpty()) { emit message(tr("This computer already has all of them")); return; }
    queueJob(key, {{"do", "push"}, {"ids", ids}});
    emit message(tr("Asking the phone to send %n song(s)…", nullptr, ids.size()));
}

void Sphere::sendToPhone(const QString &key, const QStringList &ids0)
{
    QStringList ids = ids0;
    if (ids.isEmpty()) {
        QSet<QString> there; for (const QVariant &v : m_songs.value(key)) { const QVariantMap m = v.toMap(); there << songKey(m.value("title").toString(), m.value("artist").toString()); }
        for (const QVariant &v : library().value("songs").toList()) { const QVariantMap m = v.toMap(); if (!there.contains(songKey(m.value("title").toString(), m.value("artist").toString()))) ids << m.value("id").toString(); }
    }
    if (ids.isEmpty()) { emit message(tr("The phone already has all of them")); return; }
    queueJob(key, {{"do", "pull"}, {"ids", ids}});
    emit message(tr("Sending %n song(s) to the phone…", nullptr, ids.size()));
}

void Sphere::flushWaiters()
{
    const qint64 t = nowMs();
    for (int i = m_waiters.size() - 1; i >= 0; --i) {
        Waiter w = m_waiters[i];
        if (!w.sock || w.sock->state() != QAbstractSocket::ConnectedState) { m_waiters.removeAt(i); continue; }
        if (w.rev < m_rev || t > w.deadline || !m_jobs.value(w.key).isEmpty()) { m_waiters.removeAt(i); replyJson(w.sock, stateFor(w.key)); }
    }
}

// ---------------------------------------------------------------- the QR code

QrItem::QrItem(QQuickItem *parent) : QQuickPaintedItem(parent)
{
    setAntialiasing(true);
}

void QrItem::setText(const QString &t)
{
    if (t == m_text) return;
    m_text = t;
    m_grid.clear();
    // level H: the code still reads with a fifth of it hidden, so the badge in the middle is free
    if (QRcode *q = QRcode_encodeString(t.toUtf8().constData(), 0, QR_ECLEVEL_H, QR_MODE_8, 1)) {
        m_grid.resize(q->width);
        for (int y = 0; y < q->width; ++y) {
            m_grid[y].resize(q->width);
            for (int x = 0; x < q->width; ++x) m_grid[y][x] = q->data[y * q->width + x] & 1;
        }
        QRcode_free(q);
    }
    emit changed();
    update();
}

static QPainterPath cookie(QPointF c, qreal r, int bumps, qreal depth)
{
    QPainterPath p;
    const int steps = 180;
    for (int i = 0; i <= steps; ++i) {
        const qreal a = 2 * M_PI * i / steps - M_PI / 2;
        const qreal rr = r * (1 - depth + depth * (0.5 + 0.5 * qCos(bumps * a)));
        const QPointF pt(c.x() + rr * qCos(a), c.y() + rr * qSin(a));
        i ? p.lineTo(pt) : p.moveTo(pt);
    }
    p.closeSubpath();
    return p;
}

void QrItem::paint(QPainter *p)
{
    const int n = m_grid.size();
    if (!n) return;
    p->setRenderHint(QPainter::Antialiasing);
    const qreal side = qMin(width(), height());
    const qreal cell = side / n;
    const QPointF o((width() - side) / 2, (height() - side) / 2);
    auto inEye = [n](int x, int y) { return (x < 7 && y < 7) || (x >= n - 7 && y < 7) || (x < 7 && y >= n - 7); };
    // the badge covers a circle in the middle; level H gives room for up to ~20 %, this takes ~6 %
    const qreal badgeR = side * 0.135;
    const QPointF mid(o.x() + side / 2, o.y() + side / 2);
    const qreal maxD = side * 0.72;

    p->setPen(Qt::NoPen);
    for (int y = 0; y < n; ++y)
        for (int x = 0; x < n; ++x) {
            if (!m_grid[y][x] || inEye(x, y)) continue;
            const QPointF c(o.x() + (x + 0.5) * cell, o.y() + (y + 0.5) * cell);
            if (QLineF(c, mid).length() < badgeR + cell * 0.7) continue;
            // dots ripple out from the middle as reveal goes 0 → 1
            const qreal d = QLineF(c, mid).length() / maxD;
            const qreal k = qBound(0.0, (m_reveal * 1.6 - d * 0.6), 1.0);
            if (k <= 0) continue;
            const qreal ease = 1 - qPow(1 - k, 3);
            // dots next to each other melt into pills, so lines of the code read as soft strokes
            const bool right = x + 1 < n && m_grid[y][x + 1] && !inEye(x + 1, y);
            const bool down = y + 1 < n && m_grid[y + 1][x] && !inEye(x, y + 1);
            const qreal r = cell * 0.43 * ease;
            p->setBrush(m_color);
            p->drawEllipse(c, r, r);
            if (ease > 0.98) {
                if (right && QLineF(QPointF(c.x() + cell, c.y()), mid).length() >= badgeR + cell * 0.7)
                    p->drawRect(QRectF(c.x(), c.y() - r, cell, 2 * r));
                if (down && QLineF(QPointF(c.x(), c.y() + cell), mid).length() >= badgeR + cell * 0.7)
                    p->drawRect(QRectF(c.x() - r, c.y(), 2 * r, cell));
            }
        }

    // the three eyes: a soft squircle ring and a rounded "cookie-square" pupil
    const qreal ek = qBound(0.0, m_reveal * 1.4, 1.0);
    const qreal ee = 1 - qPow(1 - ek, 3);
    for (const QPoint e : {QPoint(0, 0), QPoint(n - 7, 0), QPoint(0, n - 7)}) {
        const QRectF outer(o.x() + e.x() * cell, o.y() + e.y() * cell, 7 * cell, 7 * cell);
        const QPointF ec = outer.center();
        p->save();
        p->translate(ec); p->scale(ee, ee); p->translate(-ec);
        QPainterPath ring;
        ring.addRoundedRect(outer.adjusted(cell * 0.05, cell * 0.05, -cell * 0.05, -cell * 0.05), cell * 2.4, cell * 2.4);
        QPainterPath hole;
        hole.addRoundedRect(outer.adjusted(cell, cell, -cell, -cell), cell * 1.6, cell * 1.6);
        p->setBrush(m_eye);
        p->drawPath(ring.subtracted(hole));
        QPainterPath pupil;
        pupil.addRoundedRect(outer.adjusted(cell * 2, cell * 2, -cell * 2, -cell * 2), cell * 1.15, cell * 1.15);
        p->drawPath(pupil);
        p->restore();
    }

    // the badge: a cookie with the Strata note
    const qreal bk = qBound(0.0, m_reveal * 2.0, 1.0);
    const qreal bounce = bk < 1 ? 1 - qPow(1 - bk, 3) * (1 - 0.0) : 1.0;
    const qreal br = badgeR * bounce;
    if (br > 1) {
        p->setBrush(m_badge);
        p->drawPath(cookie(mid, br, 9, 0.11));
        static QSvgRenderer note(QStringLiteral(":/icons/music_note-fill.svg"));
        QImage img(int(br * 2), int(br * 2), QImage::Format_ARGB32_Premultiplied);
        img.fill(Qt::transparent);
        { QPainter ip(&img); note.render(&ip, QRectF(br * 0.42, br * 0.42, br * 1.16, br * 1.16)); ip.setCompositionMode(QPainter::CompositionMode_SourceIn); ip.fillRect(img.rect(), m_badgeInk); }
        p->drawImage(QPointF(mid.x() - br, mid.y() - br), img);
    }
}
