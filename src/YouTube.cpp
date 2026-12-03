#include "YouTube.h"
#include "YtDlp.h"
#include <QCoreApplication>
#include <QUrl>
#include <QElapsedTimer>
#include "Common.h"
#include "Library.h"
#include "Player.h"
#include "Prefs.h"

#include <QWebEnginePage>
#include <QWebEngineProfile>
#include <QWebEngineScript>
#include <QWebEngineScriptCollection>
#include <QWebChannel>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QBuffer>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QDateTime>
#include <QTimer>
#include <memory>

static YouTube *s_yt = nullptr;
static const char *kUA = "Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/130.0.0.0 Safari/537.36";

static QString jsq(const QString &s) { return QString::fromUtf8(QJsonDocument(QJsonArray{s}).toJson(QJsonDocument::Compact)).mid(1).chopped(1); }

static QString safeName(QString s, const QString &fallback)
{
    s.replace(QRegularExpression(QStringLiteral("[/\\\\:*?\"<>|\\x00-\\x1f]")), QStringLiteral("_"));
    s = s.trimmed().left(90);
    while (s.endsWith('.')) s.chop(1);
    return s.isEmpty() ? fallback : s;
}

YouTube::YouTube(QObject *parent) : QObject(parent)
{
    s_yt = this;
    // close the hidden YouTube page while the app is still quitting, before Qt's web engine shuts down
    // (closing it afterwards, in the destructor, crashed Strata on the way out)
    connect(qApp, &QCoreApplication::aboutToQuit, this, [this] { tearDown(QStringLiteral("quitting")); });
    // and stop any running downloads (yt-dlp) so they don't outlive the app
    connect(qApp, &QCoreApplication::aboutToQuit, this, [this] { for (Job &j : m_jobs) if (auto *p = qobject_cast<QProcess *>(j.reply.data())) p->kill(); });
    m_closer.setSingleShot(true);
    m_closer.setInterval(20000);
    connect(&m_closer, &QTimer::timeout, this, [this] { if (m_users == 0) tearDown(QStringLiteral("closed (not needed)")); });
    m_startTimeout.setSingleShot(true);
    m_startTimeout.setInterval(60000);
    connect(&m_startTimeout, &QTimer::timeout, this, [this] { if (!m_ready) tearDown(QStringLiteral("The YouTube page didn't start")); });
}

// (by the time this runs, Qt's web engine has already shut down: the page is closed while quitting, see the constructor)
YouTube::~YouTube() { m_page = nullptr; m_channel = nullptr; m_profile = nullptr; }
YouTube *YouTube::instance() { return s_yt; }

bool YouTube::available() const { return QFile::exists(QStringLiteral(":/engine.js")); }

void YouTube::addLog(const QString &line)
{
    m_log << QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss ")) + line;
    while (m_log.size() > 300) m_log.removeFirst();
    emit logChanged();
}

// ---------------------------------------------------------------- the hidden page

void YouTube::hold() { ++m_users; m_closer.stop(); }
void YouTube::release() { if (--m_users <= 0) { m_users = 0; m_closer.start(); } }

void YouTube::ensureOpen(std::function<void(QString)> ready)
{
    if (m_ready) { ready({}); return; }
    m_readyWaiters << ready;
    if (m_page) return;
    QFile ef(QStringLiteral(":/engine.js"));
    QFile cf(QStringLiteral(":/qtwebchannel/qwebchannel.js"));
    if (!ef.open(QIODevice::ReadOnly) || !cf.open(QIODevice::ReadOnly)) { tearDown(QStringLiteral("This copy of Strata Music has no YouTube engine inside")); return; }
    addLog(QStringLiteral("Opening the YouTube page"));
    m_profile = new QWebEngineProfile(this);   // no name: nothing is kept on disk, no cookies survive
    m_profile->setHttpUserAgent(QString::fromLatin1(kUA));
    m_page = new QWebEnginePage(m_profile, this);
    m_bridge = new EngineBridge(this);
    connect(m_bridge, &EngineBridge::message, this, &YouTube::onMessage);
    m_channel = new QWebChannel(this);
    m_channel->registerObject(QStringLiteral("strata"), m_bridge);
    m_page->setWebChannel(m_channel, QWebEngineScript::MainWorld);

    auto add = [this](const QString &name, const QString &src, QWebEngineScript::InjectionPoint at) {
        QWebEngineScript s;
        s.setName(name);
        s.setSourceCode(src);
        s.setInjectionPoint(at);
        s.setWorldId(QWebEngineScript::MainWorld);
        s.setRunsOnSubFrames(false);
        m_page->scripts().insert(s);
    };
    // engine.js talks to window.webkit.messageHandlers.strata (the Mac's name for it): here that goes through QWebChannel
    add(QStringLiteral("shim"), QStringLiteral(
        "window.__sq=[];window.webkit={messageHandlers:{strata:{postMessage:function(o){var s=JSON.stringify(o);"
        "if(window.__sp)window.__sp(s);else window.__sq.push(s);}}}};"), QWebEngineScript::DocumentCreation);
    add(QStringLiteral("qwebchannel"), QString::fromUtf8(cf.readAll()), QWebEngineScript::DocumentCreation);
    add(QStringLiteral("channel"), QStringLiteral(
        "new QWebChannel(qt.webChannelTransport,function(ch){window.__sp=function(s){ch.objects.strata.post(s);};"
        "var q=window.__sq;window.__sq=[];q.forEach(window.__sp);});"), QWebEngineScript::DocumentReady);
    add(QStringLiteral("engine"), QString::fromUtf8(ef.readAll()), QWebEngineScript::DocumentReady);
    connect(m_page, &QWebEnginePage::loadFinished, this, [this](bool ok) { if (!ok) addLog(QStringLiteral("The page didn't load")); });
    m_page->setHtml(QStringLiteral("<!doctype html><html><head><meta charset=utf-8></head><body></body></html>"), QUrl(QStringLiteral("https://www.youtube.com/")));
    m_startTimeout.start();
    emit openChanged();
}

void YouTube::tearDown(const QString &why)
{
    if (!m_page && m_readyWaiters.isEmpty() && m_calls.isEmpty()) return;
    addLog(QStringLiteral("Closed the YouTube page: ") + why);
    const auto calls = m_calls;
    m_calls.clear();
    for (const Done &d : calls) d({}, why);
    const auto waiters = m_readyWaiters;
    m_readyWaiters.clear();
    for (const auto &w : waiters) w(why);
    // the page has to go before its profile (QtWebEngine crashes otherwise)
    if (m_page) { m_page->setWebChannel(nullptr); delete m_page; m_page = nullptr; }
    if (m_channel) { delete m_channel; m_channel = nullptr; }
    if (m_bridge) { m_bridge->deleteLater(); m_bridge = nullptr; }
    if (m_profile) { delete m_profile; m_profile = nullptr; }
    m_ready = false;
    m_startTimeout.stop();
    emit openChanged();
}

void YouTube::reset() { tearDown(QStringLiteral("reset")); }

void YouTube::onMessage(const QString &json)
{
    const QJsonObject m = QJsonDocument::fromJson(json.toUtf8()).object();
    const QString t = m.value("t").toString();
    if (t == QLatin1String("ready")) {
        m_ready = true;
        m_startTimeout.stop();
        addLog(QStringLiteral("YouTube page ready"));
        const auto waiters = m_readyWaiters;
        m_readyWaiters.clear();
        for (const auto &w : waiters) w({});
    } else if (t == QLatin1String("result") || t == QLatin1String("fail")) {
        const int id = m.value("id").toInt();
        if (!m_calls.contains(id)) return;
        const Done d = m_calls.take(id);
        if (t == QLatin1String("result")) {
            m_failStreak = 0;
            d(QJsonDocument::fromJson(m.value("j").toString().toUtf8()).toVariant(), {});
            // QJsonDocument can't read a bare value: arrays and objects only, which is all the engine sends
        } else {
            const QString err = m.value("m").toString(QStringLiteral("YouTube didn't answer"));
            addLog(QStringLiteral("Failed: ") + err);
            if (++m_failStreak >= 3) { m_failStreak = 0; QTimer::singleShot(0, this, [this] { tearDown(QStringLiteral("Three failures in a row, starting over")); }); }
            d({}, err);
        }
    } else if (t == QLatin1String("log")) {
        addLog(QStringLiteral("[page] ") + m.value("m").toString());
    } else if (t == QLatin1String("fetch")) {
        pageFetch(m.value("id").toInt(), m.value("u").toString(), m.value("m").toString(QStringLiteral("GET")),
                  QJsonDocument::fromJson(m.value("h").toString().toUtf8()).object(), m.value("b").toString());
    }
}

void YouTube::pageFetch(int id, const QString &url, const QString &method, const QJsonObject &headers, const QString &body)
{
    // the page's requests go out from here: no cross-site blocking, no cookies
    QString to = url;
    if (qEnvironmentVariableIsSet("STRATA_YT_NET"))   // (build checks) send the page's requests to a local test server
        to.replace(QRegularExpression(QStringLiteral("^https://[^/]+")), qEnvironmentVariable("STRATA_YT_NET"));
    QNetworkRequest req(QUrl{to});
    req.setTransferTimeout(40000);
    req.setAttribute(QNetworkRequest::Http2AllowedAttribute, false);   // Qt's HTTP/2 can stall against Google's servers; HTTP/1.1 is fine here
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    req.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    req.setHeader(QNetworkRequest::UserAgentHeader, QString::fromLatin1(kUA));
    for (auto it = headers.begin(); it != headers.end(); ++it) {
        const QString k = it.key().toLower();
        if (k == QLatin1String("accept-encoding") || k == QLatin1String("host") || k == QLatin1String("content-length") || k == QLatin1String("connection")) continue;
        req.setRawHeader(it.key().toUtf8(), it.value().toVariant().toString().toUtf8());
    }
    QNetworkReply *r = method == QLatin1String("GET") ? m_net.get(req)
                     : method == QLatin1String("HEAD") ? m_net.head(req)
                     : m_net.sendCustomRequest(req, method.toUtf8(), body.toUtf8());
    QPointer<YouTube> self(this);
    QElapsedTimer *clock = new QElapsedTimer; clock->start();
    connect(r, &QNetworkReply::finished, this, [self, r, id, clock] {
        r->deleteLater();
        const qint64 took = clock->elapsed(); delete clock;
        if (self) self->addLog(QStringLiteral("[net] #%1 %2 (%3) %4 ms").arg(id).arg(r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt())
                                   .arg(r->error() == QNetworkReply::NoError ? QStringLiteral("ok") : r->errorString()).arg(took));
        if (!self || !self->m_page) return;
        QString js;
        const int status = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (r->error() != QNetworkReply::NoError && status == 0) {
            // built by joining, never QString::arg chains: a "%3D" inside the text would be taken for a placeholder
            js = QStringLiteral("__fxe(") + QString::number(id) + u',' + jsq(r->errorString()) + u')';
        } else {
            QJsonObject hs;
            for (const auto &p : r->rawHeaderPairs()) hs[QString::fromUtf8(p.first).toLower()] = QString::fromUtf8(p.second);
            // YouTube's headers are full of "%3D"-style escapes; a chain of .arg() calls used to put the body inside the
            // headers and leave a literal "%4" as the body, so the page never got its answer and search timed out
            js = QStringLiteral("__fx(") + QString::number(id) + u',' + QString::number(status ? status : 200) + u','
                 + jsq(QString::fromUtf8(QJsonDocument(hs).toJson(QJsonDocument::Compact))) + QStringLiteral(",\"")
                 + QString::fromLatin1(r->readAll().toBase64()) + QStringLiteral("\")");
        }
        self->m_page->runJavaScript(js);
    });
}

void YouTube::run(const QString &fn, const QVariant &arg, int timeoutMs, Done done)
{
    hold();
    QPointer<YouTube> self(this);
    auto finish = [self, done](const QVariant &r, const QString &e) { done(r, e); if (self) self->release(); };
    ensureOpen([self, fn, arg, timeoutMs, finish](const QString &err) {
        if (!self) return;
        if (!err.isEmpty() || !self->m_page) { finish({}, err.isEmpty() ? QStringLiteral("The YouTube page is closed") : err); return; }
        const int id = self->m_seq++;
        self->m_calls.insert(id, finish);
        const QString argJson = arg.typeId() == QMetaType::QString ? QString::fromUtf8(QJsonDocument(QJsonArray{arg.toString()}).toJson(QJsonDocument::Compact)).mid(1).chopped(1)
                                                                    : QString::fromUtf8(QJsonDocument::fromVariant(arg).toJson(QJsonDocument::Compact));
        self->m_page->runJavaScript(QStringLiteral("__eng.run(") + QString::number(id) + u',' + jsq(fn) + u',' + jsq(argJson) + u')');
        QTimer::singleShot(timeoutMs, self, [self, id] {
            if (self && self->m_calls.contains(id)) self->m_calls.take(id)({}, QStringLiteral("YouTube took too long to answer"));
        });
    });
}

// ---------------------------------------------------------------- for the pages

/** runs yt-dlp for JSON (search results, a playlist's tracks) and hands back what it printed */
void YouTube::dlpJson(const QStringList &extra, std::function<void(const QVariant &, const QString &)> done)
{
    QPointer<YouTube> self(this);
    YtDlp::instance()->ensure([self, extra, done](const QString &err) {
        if (!self) return;
        const QString bin = YtDlp::instance()->binary();
        if (bin.isEmpty()) { done({}, err.isEmpty() ? QStringLiteral("yt-dlp isn't available") : err); return; }
        auto *p = new QProcess(self);
        QObject::connect(p, &QProcess::finished, self, [p, done](int code) {
            const QByteArray out = p->readAllStandardOutput(); const QString e = QString::fromUtf8(p->readAllStandardError()).trimmed();
            p->deleteLater();
            const QVariant v = QJsonDocument::fromJson(out).toVariant();
            if (code != 0 || !v.isValid()) { done({}, e.section('\n', -1).isEmpty() ? QStringLiteral("yt-dlp failed") : e.section('\n', -1)); return; }
            done(v, {});
        });
        QObject::connect(p, &QProcess::errorOccurred, self, [p, done](QProcess::ProcessError e) { if (e == QProcess::FailedToStart) { p->deleteLater(); done({}, QStringLiteral("yt-dlp couldn't start")); } });
        p->start(bin, YtDlp::instance()->baseArgs() + QStringList{"--flat-playlist", "-J", "--playlist-end", "30"} + extra);
    });
}

/** yt-dlp's list entries in the shape the pages use: [{kind:"song", id, title, artist, album, duration, thumb}] */
static QVariantList dlpSongs(const QVariant &v)
{
    QVariantList out;
    for (const QVariant &e0 : v.toMap().value("entries").toList()) {
        const QVariantMap e = e0.toMap();
        const QString id = e.value("id").toString();
        if (!QRegularExpression(QStringLiteral("^[\\w-]{11}$")).match(id).hasMatch()) continue;
        QString artist = e.value("artists").toStringList().join(", ");
        if (artist.isEmpty()) artist = e.value("artist").toString();
        if (artist.isEmpty()) artist = e.value("channel").toString();
        if (artist.isEmpty()) artist = e.value("uploader").toString();
        artist.remove(QRegularExpression(QStringLiteral("\\s*-\\s*Topic$")));
        const QVariantList th = e.value("thumbnails").toList();
        const QString thumb = th.isEmpty() ? QStringLiteral("https://i.ytimg.com/vi/%1/hqdefault.jpg").arg(id) : th.last().toMap().value("url").toString();
        out << QVariantMap{{"kind", "song"}, {"id", id}, {"title", e.value("title")}, {"artist", artist}, {"album", e.value("album").toString()},
                           {"duration", e.value("duration").toDouble()}, {"thumb", thumb}, {"sub", artist}};
    }
    return out;
}

void YouTube::search(const QString &query, const QString &type, const QJSValue &callback)
{
    QJSValue cb = callback;
    searchCore(query, type, [cb](const QVariant &r, const QString &e) { QJSValue f = cb; if (f.isCallable() && Strata::engine()) f.call({Strata::engine()->toScriptValue(r), e}); });
}

void YouTube::searchCore(const QString &query, const QString &type, std::function<void(const QVariant &, const QString &)> give)
{
    QPointer<YouTube> self(this);
    const QString t = type.isEmpty() ? QStringLiteral("song") : type;
    run(QStringLiteral("search"), QVariantMap{{"q", query}, {"type", t}}, 60000, [self, query, t, give](const QVariant &r, const QString &e) {
        if (!self) return;
        if ((e.isEmpty() && !r.toList().isEmpty()) || t != QLatin1String("song")) { give(r, e); return; }
        // the built-in search failed or found nothing: yt-dlp searches YouTube Music (then all of YouTube)
        self->addLog(QStringLiteral("Searching with yt-dlp") + (e.isEmpty() ? QString() : QStringLiteral(" (") + e + QStringLiteral(")")));
        const QString url = QStringLiteral("https://music.youtube.com/search?q=") + QString::fromUtf8(QUrl::toPercentEncoding(query)) + QStringLiteral("#songs");
        self->dlpJson({url}, [self, query, give, e](const QVariant &v, const QString &e2) {
            if (!self) return;
            const QVariantList songs = dlpSongs(v);
            if (!songs.isEmpty()) { give(songs, {}); return; }
            self->addLog(QStringLiteral("yt-dlp, YouTube Music: ") + (e2.isEmpty() ? QStringLiteral("no results") : e2));
            self->dlpJson({QStringLiteral("ytsearch25:") + query}, [self, give, e, e2](const QVariant &v2, const QString &e3) {
                const QVariantList s2 = dlpSongs(v2);
                if (!s2.isEmpty()) { give(s2, {}); return; }
                if (self) self->addLog(QStringLiteral("yt-dlp, YouTube: ") + (e3.isEmpty() ? QStringLiteral("no results") : e3));
                // every way tried, every reason given
                QStringList why;
                if (!e.isEmpty()) why << QStringLiteral("built-in search: ") + e;
                if (!e2.isEmpty()) why << QStringLiteral("yt-dlp: ") + e2; else if (!e3.isEmpty()) why << QStringLiteral("yt-dlp: ") + e3;
                give(s2, why.join(QStringLiteral("; ")));
            });
        });
    });
}

void YouTube::tracks(const QString &kind, const QString &id, const QString &artist, const QJSValue &callback)
{
    QJSValue cb = callback;
    run(QStringLiteral("tracks"), QVariantMap{{"kind", kind}, {"id", id}, {"artist", artist}}, 180000,
        [cb](const QVariant &r, const QString &e) { QJSValue f = cb; if (f.isCallable() && Strata::engine()) f.call({Strata::engine()->toScriptValue(r), e}); });
}

void YouTube::link(const QString &url, const QJSValue &callback)
{
    QJSValue cb = callback;
    // an artist link goes to the artist page instead
    const QRegularExpressionMatch ch = QRegularExpression(QStringLiteral("/channel/(UC[\\w-]{20,})")).match(url);
    if (ch.hasMatch()) {
        run(QStringLiteral("artist"), ch.captured(1), 120000, [cb](const QVariant &r, const QString &e) {
            QVariantMap m = r.toMap();
            m["isArtist"] = true;
            QJSValue f = cb; if (f.isCallable() && Strata::engine()) f.call({Strata::engine()->toScriptValue(m), e});
        });
        return;
    }
    const QRegularExpressionMatch al = QRegularExpression(QStringLiteral("browse/(MPREb[\\w-]+)")).match(url);
    if (al.hasMatch()) { tracks(QStringLiteral("album"), al.captured(1), {}, callback); return; }
    QPointer<YouTube> self(this);
    run(QStringLiteral("tracks"), QVariantMap{{"link", url}}, 180000, [self, cb, url](const QVariant &r, const QString &e) {
        auto give = [cb](const QVariant &x, const QString &er) { QJSValue f = cb; if (f.isCallable() && Strata::engine()) f.call({Strata::engine()->toScriptValue(x), er}); };
        if (!self) return;
        if (e.isEmpty() && !r.toMap().value("tracks").toList().isEmpty()) { give(r, e); return; }
        self->addLog(QStringLiteral("Reading the link with yt-dlp"));
        self->dlpJson({url}, [give, e](const QVariant &v, const QString &e2) {
            const QVariantMap m = v.toMap();
            QVariantList tracks = dlpSongs(v);
            if (tracks.isEmpty() && QRegularExpression(QStringLiteral("^[\\w-]{11}$")).match(m.value("id").toString()).hasMatch())   // a single video
                tracks = dlpSongs(QVariantMap{{"entries", QVariantList{m}}});
            if (tracks.isEmpty()) { give({}, e.isEmpty() ? e2 : e); return; }
            give(QVariantMap{{"title", m.value("title")}, {"tracks", tracks}}, {});
        });
    });
}

void YouTube::artist(const QString &id, const QJSValue &callback)
{
    QJSValue cb = callback;
    run(QStringLiteral("artist"), id, 120000,
        [cb](const QVariant &r, const QString &e) { QJSValue f = cb; if (f.isCallable() && Strata::engine()) f.call({Strata::engine()->toScriptValue(r), e}); });
}

void YouTube::radio(const QString &v, const QJSValue &callback)
{
    QJSValue cb = callback;
    const bool isId = QRegularExpression(QStringLiteral("^[\\w-]{11}$")).match(v).hasMatch();
    run(QStringLiteral("radio"), isId ? QVariantMap{{"id", v}} : QVariantMap{{"q", v}}, 90000,
        [cb](const QVariant &r, const QString &e) { QJSValue f = cb; if (f.isCallable() && Strata::engine()) f.call({Strata::engine()->toScriptValue(r), e}); });
}

void YouTube::ping(const QString &url, const QJSValue &callback)
{
    QJSValue cb = callback;
    run(QStringLiteral("ping"), url, 30000,
        [cb](const QVariant &r, const QString &e) { QJSValue f = cb; if (f.isCallable() && Strata::engine()) f.call({Strata::engine()->toScriptValue(r), e}); });
}

void YouTube::test(const QJSValue &callback)
{
    // tests what downloads really use: the search (built-in, or yt-dlp), then yt-dlp finding a real song's audio
    QJSValue cb = callback;
    QPointer<YouTube> self(this);
    searchCore(QStringLiteral("never gonna give you up"), QStringLiteral("song"), [self, cb](const QVariant &r, const QString &e) {
        if (!self) return;
        const QVariantList list = r.toList();
        if (list.isEmpty()) { Strata::call(cb, QStringLiteral("Search failed: ") + (e.isEmpty() ? QStringLiteral("no results") : e) + QStringLiteral(". Check the internet connection, a VPN or firewall, and the date and time.")); return; }
        const QString vid = list.first().toMap().value("id").toString();
        YtDlp::instance()->ensure([self, cb, vid](const QString &err) {
            if (!self) return;
            const QString bin = YtDlp::instance()->binary();
            if (bin.isEmpty()) { Strata::call(cb, QStringLiteral("Search works, but downloads can't: ") + err); return; }
            auto *p = new QProcess(self);
            QObject::connect(p, &QProcess::finished, self, [p, cb](int code) {
                const QString out = QString::fromUtf8(p->readAllStandardOutput()).trimmed(), e = QString::fromUtf8(p->readAllStandardError()).trimmed();
                p->deleteLater();
                const QString ver = out.section('\n', 0, 0), fmt = out.section('\n', 1).trimmed();
                const bool deno = !YtDlp::instance()->deno().isEmpty();
                if (code == 0 && !fmt.isEmpty())
                    Strata::call(cb, QStringLiteral("Everything works: search, and downloads with yt-dlp %1%2 (audio found: %3)").arg(ver, deno ? QStringLiteral(" and Deno") : QStringLiteral(", without Deno"), fmt));
                else Strata::call(cb, QStringLiteral("Search works, but yt-dlp couldn't get the audio: ") + e.section('\n', -1)
                                      + (e.contains(QLatin1String("not a bot")) ? QStringLiteral(". Sign in to YouTube in Firefox or Chrome on this computer, then try again.") : QString()));
            });
            // its version, then a dry run on a real song: it finds the audio without saving anything
            p->start(QStringLiteral("sh"), QStringList{QStringLiteral("-c"), QStringLiteral("\"$0\" --version && exec \"$0\" \"$@\""), bin}
                     + YtDlp::instance()->baseArgs() + QStringList{"--simulate", "--print", "%(format_id)s %(ext)s", "-f", "bestaudio/best", QStringLiteral("https://music.youtube.com/watch?v=") + vid});
        });
    });
}

QString YouTube::libraryIdFor(const QString &ytId) const
{
    for (const Song &s : Library::instance()->songs()) if (s.yt == ytId) return s.id;
    return {};
}

// ---------------------------------------------------------------- downloads

YouTube::Job *YouTube::job(const QString &id)
{
    for (Job &j : m_jobs) if (j.id == id) return &j;
    return nullptr;
}

QVariantList YouTube::downloads() const
{
    QVariantList out;
    for (const Job &j : m_jobs)
        out << QVariantMap{{"id", j.id}, {"title", j.title}, {"artist", j.artist}, {"album", j.album}, {"thumb", j.thumb},
                           {"state", j.state}, {"progress", j.progress}, {"error", j.error}, {"songId", j.songId}};
    return out;
}

int YouTube::activeDownloads() const
{
    int n = 0;
    for (const Job &j : m_jobs) if (j.state != QLatin1String("done") && j.state != QLatin1String("failed")) ++n;
    return n;
}

void YouTube::download(const QVariantList &tracks)
{
    int added = 0, have = 0;
    for (const QVariant &v : tracks) {
        const QVariantMap t = v.toMap();
        const QString id = t.value("id").toString();
        if (id.isEmpty()) continue;
        if (!libraryIdFor(id).isEmpty()) { ++have; continue; }
        if (Job *j = job(id)) { if (j->state == QLatin1String("failed")) { j->state = QStringLiteral("waiting"); j->error.clear(); ++added; } continue; }
        Job j;
        j.id = id;
        j.title = t.value("title").toString();
        j.artist = t.value("artist").toString();
        j.album = t.value("album").toString();
        j.albumArtist = t.value("albumartist").toString();
        j.year = t.value("year").toString();
        j.track = t.value("track").toInt();
        j.thumb = t.value("thumb").toString();
        m_jobs << j;
        ++added;
    }
    emit downloadsChanged();
    if (added) emit message(added == 1 ? QStringLiteral("Downloading 1 song") : QStringLiteral("Downloading %1 songs").arg(added));
    else if (have) emit message(have == 1 ? QStringLiteral("Already in your library") : QStringLiteral("All %1 are already in your library").arg(have));
    pump();
}

void YouTube::downloadArtist(const QString &id)
{
    QPointer<YouTube> self(this);
    emit message(QStringLiteral("Reading the artist's albums…"));
    run(QStringLiteral("artist"), id, 120000, [self](const QVariant &r, const QString &e) {
        if (!self) return;
        if (!e.isEmpty()) { emit self->message(e); return; }
        const QVariantMap a = r.toMap();
        const QString name = a.value("name").toString();
        for (const QVariant &al : a.value("albums").toList()) {
            const QString aid = al.toMap().value("id").toString();
            self->run(QStringLiteral("tracks"), QVariantMap{{"kind", "album"}, {"id", aid}, {"artist", name}}, 180000, [self](const QVariant &t, const QString &e2) {
                if (self && e2.isEmpty()) self->download(t.toMap().value("tracks").toList());
            });
        }
    });
}

void YouTube::retry(const QString &id)
{
    if (Job *j = job(id)) { j->state = QStringLiteral("waiting"); j->error.clear(); j->progress = 0; emit downloadsChanged(); pump(); }
}

void YouTube::cancel(const QString &id)
{
    for (int i = 0; i < m_jobs.size(); ++i) {
        if (m_jobs[i].id != id) continue;
        if (auto *r = qobject_cast<QNetworkReply *>(m_jobs[i].reply.data())) r->abort();
        if (auto *p = qobject_cast<QProcess *>(m_jobs[i].reply.data())) p->kill();
        m_jobs.removeAt(i);
        break;
    }
    emit downloadsChanged();
    pump();
}

void YouTube::clearFinished()
{
    m_jobs.erase(std::remove_if(m_jobs.begin(), m_jobs.end(), [](const Job &j) { return j.state == QLatin1String("done"); }), m_jobs.end());
    emit downloadsChanged();
}

void YouTube::playNow(const QVariantMap &track)
{
    const QString id = track.value("id").toString();
    const QString have = libraryIdFor(id);
    if (!have.isEmpty()) { Player::instance()->playSong(have); return; }
    download({track});
    if (Job *j = job(id)) j->playWhenDone = true;
}

void YouTube::pump()
{
    const int max = std::clamp(Prefs::get("concurrentDownloads").toInt(), 1, 4);
    int running = 0;
    for (const Job &j : m_jobs) if (j.state == QLatin1String("finding") || j.state == QLatin1String("downloading") || j.state == QLatin1String("saving")) ++running;
    for (Job &j : m_jobs) {
        if (running >= max) break;
        if (j.state != QLatin1String("waiting")) continue;
        ++running;
        startJob(j.id);
    }
}

void YouTube::failJob(const QString &id, const QString &why)
{
    if (Job *j = job(id)) { j->state = QStringLiteral("failed"); j->error = why; }
    addLog(QStringLiteral("Download failed: ") + why);
    emit downloadsChanged();
    pump();
}

void YouTube::startJob(const QString &id)
{
    Job *j = job(id);
    if (!j) return;
    j->state = QStringLiteral("finding");
    emit downloadsChanged();
    QPointer<YouTube> self(this);
    YtDlp::instance()->ensure([self, id](const QString &err) {
        if (!self || !self->job(id)) return;
        if (!err.isEmpty()) { self->addLog(err + QStringLiteral(", trying the built-in downloader")); self->startJobEngine(id); return; }
        self->startJobDlp(id);
    });
}

/** yt-dlp downloads the best audio stream into the cache, then finishJob tags it and files it like before */
/** browsers on this computer whose YouTube sign-in yt-dlp can borrow when YouTube asks to "confirm you're not a bot" */
static QStringList browsersHere()
{
    const QString h = QDir::homePath();
    QStringList out;
    const QList<QPair<QString, QString>> all = {{"firefox", "/.mozilla/firefox"}, {"chrome", "/.config/google-chrome"}, {"chromium", "/.config/chromium"},
        {"brave", "/.config/BraveSoftware/Brave-Browser"}, {"vivaldi", "/.config/vivaldi"}, {"opera", "/.config/opera"}, {"edge", "/.config/microsoft-edge"},
        {"firefox:" + h + "/.var/app/org.mozilla.firefox/.mozilla/firefox", "/.var/app/org.mozilla.firefox/.mozilla/firefox"},
        {"firefox:" + h + "/.zen", "/.zen"}, {"firefox:" + h + "/.librewolf", "/.librewolf"}};
    for (const auto &b : all) if (QFileInfo::exists(h + b.second)) out << b.first;
    return out;
}

void YouTube::startJobDlp(const QString &id, int browser, int plan)
{
    Job *j = job(id);
    if (!j) return;
    const QString tmpDir = QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + QStringLiteral("/strata-music/downloads");
    QDir().mkpath(tmpDir);
    QStringList args = YtDlp::instance()->baseArgs();
    const QStringList browsers = browsersHere();
    if (browser >= 0 && browser < browsers.size()) args << "--cookies-from-browser" << browsers[browser];
    // YouTube treats its player types differently and changes which ones work; each plan asks as a different one
    if (plan == 1) args << "--extractor-args" << "youtube:player_client=tv,web_safari";
    else if (plan == 2) args << "--extractor-args" << "youtube:player_client=mweb,android_vr";
    args << "--retries" << "5" << "--fragment-retries" << "5" << "--socket-timeout" << "20";
    args << "--no-simulate" << "--newline" << "--progress"
         << "--progress-template" << "download:PROGRESS %(progress.downloaded_bytes)s %(progress.total_bytes,progress.total_bytes_estimate)s"
         << "--print" << "before_dl:META\t%(ext)s\t%(title)s\t%(artist,creator,uploader)s\t%(album)s\t%(thumbnail)s"
         << "--print" << "after_move:FILE\t%(filepath)s"
         << "-f" << "bestaudio[ext=m4a]/bestaudio[ext=webm]/bestaudio/best"
         << "-o" << tmpDir + QStringLiteral("/%(id)s.%(ext)s")
         << (plan == 0 ? QStringLiteral("https://music.youtube.com/watch?v=") : QStringLiteral("https://www.youtube.com/watch?v=")) + id;
    auto *p = new QProcess(this);
    j->reply = p;
    j->state = QStringLiteral("downloading");
    emit downloadsChanged();
    auto info = std::make_shared<QVariantMap>();
    auto file = std::make_shared<QString>();
    auto errs = std::make_shared<QString>();
    QPointer<YouTube> self(this);
    p->setProcessChannelMode(QProcess::MergedChannels);
    connect(p, &QProcess::readyReadStandardOutput, this, [self, p, id, info, file, errs] {
        while (p->canReadLine()) {
            const QString l = QString::fromUtf8(p->readLine()).trimmed();
            if (l.startsWith(QLatin1String("PROGRESS "))) {
                const QStringList v = l.split(' ');
                const double a = v.value(1).toDouble(), t = v.value(2).toDouble();
                if (Job *j = self ? self->job(id) : nullptr; j && t > 0) { j->progress = std::min(0.99, a / t); emit self->downloadsChanged(); }
            } else if (l.startsWith(QLatin1String("META\t"))) {
                const QStringList v = l.split('\t');
                (*info)["ext"] = v.value(1); (*info)["title"] = v.value(2); (*info)["artist"] = v.value(3) == QLatin1String("NA") ? QString() : v.value(3);
                (*info)["album"] = v.value(4) == QLatin1String("NA") ? QString() : v.value(4); (*info)["thumb"] = v.value(5) == QLatin1String("NA") ? QString() : v.value(5);
            } else if (l.startsWith(QLatin1String("FILE\t"))) *file = l.mid(5);
            else if (!l.isEmpty()) *errs += l + '\n';
        }
    });
    connect(p, &QProcess::finished, this, [self, p, id, info, file, errs, browser, browsers, plan](int code, QProcess::ExitStatus st) {
        p->deleteLater();
        if (!self) return;
        Job *j = self->job(id);
        if (!j) { if (!file->isEmpty()) QFile::remove(*file); return; }
        if (st != QProcess::NormalExit || code != 0 || file->isEmpty() || !QFile::exists(*file)) {
            const QString e = errs->trimmed().section('\n', -1).remove(QRegularExpression(QStringLiteral("^ERROR:\\s*(\\[[^\\]]*\\]\\s*)?(\\S+:\\s*)?")));
            self->addLog(QStringLiteral("yt-dlp: ") + errs->trimmed().right(600));
            // YouTube wants a signed-in browser: try each one on this computer before giving up on yt-dlp
            if ((errs->contains(QLatin1String("not a bot")) || errs->contains(QLatin1String("Sign in"))) && browser + 1 < browsers.size()) {
                self->addLog(QStringLiteral("YouTube asked to sign in: using ") + browsers[browser + 1].section(':', 0, 0) + QStringLiteral("'s YouTube sign-in"));
                self->startJobDlp(id, browser + 1, plan);
                return;
            }
            // anything else (no usable format, a player change, a hiccup): ask as a different YouTube player
            if (plan < 2) {
                self->addLog(QStringLiteral("Trying again a different way (%1 of 3)").arg(plan + 2));
                self->startJobDlp(id, browser, plan + 1);
                return;
            }
            self->addLog(QStringLiteral("Trying the built-in downloader"));
            j->dlpError = e;
            self->startJobEngine(id);
            return;
        }
        QVariantMap i = *info;
        i["ext"] = QFileInfo(*file).suffix();
        if (j->album.isEmpty()) j->album = i.value("album").toString();
        self->finishJob(id, *file, i);
    });
    connect(p, &QProcess::errorOccurred, this, [self, id](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart && self && self->job(id)) self->startJobEngine(id);
    });
    addLog(QStringLiteral("yt-dlp ") + id);
    p->start(YtDlp::instance()->binary(), args);
}

/** the old way, used if yt-dlp can't do it: the hidden YouTube page finds the stream and the app fetches it */
void YouTube::startJobEngine(const QString &id)
{
    Job *j = job(id);
    if (!j) return;
    j->state = QStringLiteral("finding");
    emit downloadsChanged();
    QPointer<YouTube> self(this);
    run(QStringLiteral("audio"), id, 150000, [self, id](const QVariant &r, const QString &e) {
        if (!self || !self->job(id)) return;
        if (!e.isEmpty()) {
            const QString first = self->job(id)->dlpError;
            self->failJob(id, first.isEmpty() ? e : first);
            return;
        }
        self->fetchAudio(id, r.toMap(), 0);
    });
}

void YouTube::fetchAudio(const QString &id, const QVariantMap &info, int)
{
    Job *j = job(id);
    if (!j) return;
    j->state = QStringLiteral("downloading");
    emit downloadsChanged();
    const QString tmpDir = QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + QStringLiteral("/strata-music/downloads");
    QDir().mkpath(tmpDir);
    const QString tmp = tmpDir + '/' + id + '.' + info.value("ext").toString();
    auto file = std::make_shared<QFile>(tmp);
    if (!file->open(QIODevice::WriteOnly | QIODevice::Truncate)) { failJob(id, QStringLiteral("Couldn't write the download")); return; }
    const qint64 size = qint64(info.value("size").toDouble());
    const QUrl url(info.value("url").toString());
    const QString ua = info.value("ua").toString(), origin = info.value("origin").toString();
    // YouTube slows down one big request: ask for it in 9 MB pieces
    constexpr qint64 piece = 9 * 1024 * 1024;
    auto pos = std::make_shared<qint64>(0);
    auto next = std::make_shared<std::function<void()>>();
    QPointer<YouTube> self(this);
    *next = [self, id, url, ua, origin, size, file, pos, next, tmp, info]() {
        if (!self) return;
        Job *j = self->job(id);
        if (!j) { file->close(); QFile::remove(tmp); return; }
        QNetworkRequest req(url);
        req.setAttribute(QNetworkRequest::Http2AllowedAttribute, false);
        req.setTransferTimeout(60000);
        req.setHeader(QNetworkRequest::UserAgentHeader, ua.isEmpty() ? QString::fromLatin1(kUA) : ua);
        if (!origin.isEmpty()) { req.setRawHeader("Origin", origin.toUtf8()); req.setRawHeader("Referer", (origin + '/').toUtf8()); }
        const qint64 end = size > 0 ? std::min(size - 1, *pos + piece - 1) : *pos + piece - 1;
        req.setRawHeader("Range", QStringLiteral("bytes=%1-%2").arg(*pos).arg(end).toUtf8());
        QNetworkReply *r = self->m_net.get(req);
        j->reply = r;
        QObject::connect(r, &QNetworkReply::readyRead, self, [r, file] { file->write(r->readAll()); });
        QObject::connect(r, &QNetworkReply::downloadProgress, self, [self, id, pos, size](qint64 a, qint64) {
            if (!self || size <= 0) return;
            if (Job *j = self->job(id)) { j->progress = double(*pos + a) / size; emit self->downloadsChanged(); }
        });
        QObject::connect(r, &QNetworkReply::finished, self, [self, r, id, file, pos, size, next, tmp, info] {
            r->deleteLater();
            if (!self) return;
            file->write(r->readAll());
            const int code = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            if (r->error() != QNetworkReply::NoError || (code != 200 && code != 206)) {
                file->close(); QFile::remove(tmp);
                if (r->error() != QNetworkReply::OperationCanceledError) self->failJob(id, code == 403 ? QStringLiteral("YouTube refused the download (403)") : r->errorString());
                return;
            }
            *pos = file->size();
            const bool more = size > 0 ? *pos < size : r->header(QNetworkRequest::ContentLengthHeader).toLongLong() >= 9 * 1024 * 1024;
            if (more) { (*next)(); return; }
            file->close();
            self->finishJob(id, tmp, info);
        });
    };
    (*next)();
}

void YouTube::finishJob(const QString &id, const QString &tmp, const QVariantMap &info)
{
    Job *j = job(id);
    if (!j) return;
    j->state = QStringLiteral("saving");
    j->progress = 1;
    emit downloadsChanged();
    if (j->title.isEmpty()) j->title = info.value("title").toString();
    if (j->artist.isEmpty()) j->artist = info.value("artist").toString().remove(QRegularExpression(QStringLiteral("\\s*-\\s*Topic$")));
    if (j->thumb.isEmpty()) j->thumb = info.value("thumb").toString();
    // where it goes: Strata Music/Artist/Album/NN Title.ext, like the music packs
    const QString srcExt = info.value("ext").toString();
    const QString fmt = Prefs::get("downloadFormat").toString();
    QString ext; QStringList codec;
    if (fmt == QLatin1String("mp3")) { ext = QStringLiteral("mp3"); codec = {"-c:a", "libmp3lame", "-q:a", "0", "-id3v2_version", "3"}; }
    else if (fmt == QLatin1String("m4a")) { ext = QStringLiteral("m4a"); codec = srcExt == QLatin1String("m4a") ? QStringList{"-c:a", "copy"} : QStringList{"-c:a", "aac", "-b:a", "256k"}; }
    else if (srcExt == QLatin1String("webm")) { ext = QStringLiteral("opus"); codec = {"-c:a", "copy"}; }
    else { ext = QStringLiteral("m4a"); codec = {"-c:a", "copy"}; }
    const QString artist = safeName(j->albumArtist.isEmpty() ? primaryArtist(j->artist) : j->albumArtist, QStringLiteral("Unknown Artist"));
    const QString album = safeName(j->album, QStringLiteral("Singles"));
    QString base = (j->track ? QStringLiteral("%1 ").arg(j->track, 2, 10, QLatin1Char('0')) : QString()) + safeName(j->title, id);
    const QString dir = Library::instance()->downloadDir() + '/' + artist + '/' + album;
    QDir().mkpath(dir);
    QString out = dir + '/' + base + '.' + ext;
    for (int n = 2; QFile::exists(out); ++n) out = dir + '/' + base + QStringLiteral(" (%1).").arg(n) + ext;
    QStringList args = {"-hide_banner", "-loglevel", "error", "-y", "-i", tmp, "-map", "0:a:0", "-vn"};
    args << codec;
    args << "-metadata" << "title=" + j->title << "-metadata" << "artist=" + j->artist << "-metadata" << "album=" + j->album
         << "-metadata" << "album_artist=" + j->albumArtist << "-metadata" << "date=" + j->year << "-metadata" << "comment=youtube:" + id;
    if (j->track) args << "-metadata" << "track=" + QString::number(j->track);
    args << out;
    auto *p = new QProcess(this);
    QPointer<YouTube> self(this);
    connect(p, &QProcess::finished, this, [self, p, id, tmp, out](int code) {
        const QString err = QString::fromUtf8(p->readAllStandardError()).trimmed();
        p->deleteLater();
        if (!self) return;
        QFile::remove(tmp);
        Job *j = self->job(id);
        if (!j) return;
        if (code != 0) { QFile::remove(out); self->failJob(id, err.isEmpty() ? QStringLiteral("Couldn't save the song (is ffmpeg installed?)") : err.section('\n', -1)); return; }
        // the cover: YouTube Music's square art in a big size (video thumbnails are cropped to a square)
        QString thumb = j->thumb;
        thumb.replace(QRegularExpression(QStringLiteral("=w\\d+-h\\d+.*$")), QStringLiteral("=w1200-h1200-l90-rj"));
        auto added = [self, id, out](const QByteArray &cover) {
            if (!self) return;
            Job *j = self->job(id);
            if (!j) return;
            const QVariantMap meta{{"title", j->title}, {"artist", j->artist}, {"album", j->album}, {"albumArtist", j->albumArtist},
                                   {"year", j->year}, {"track", j->track}, {"yt", id}};
            j->songId = Library::instance()->addDownloaded(out, meta, cover);
            j->state = QStringLiteral("done");
            emit self->downloadsChanged();
            emit self->downloaded(id, j->songId);
            if (j->playWhenDone) Player::instance()->playSong(j->songId);
            self->pump();
            if (self->activeDownloads() == 0) emit self->message(QStringLiteral("Downloads finished"));
        };
        if (thumb.isEmpty()) { added({}); return; }
        QNetworkReply *r = self->m_net.get(Strata::request(QUrl(thumb), 30000));
        QObject::connect(r, &QNetworkReply::finished, self, [r, added] {
            r->deleteLater();
            QByteArray data = r->readAll();
            QImage img;
            if (img.loadFromData(data) && std::abs(img.width() - img.height()) > 8) {
                const int s = std::min(img.width(), img.height());
                img = img.copy((img.width() - s) / 2, (img.height() - s) / 2, s, s);
                QBuffer b(&data);
                data.clear();
                b.open(QIODevice::WriteOnly);
                img.save(&b, "JPG", 92);
            }
            added(r->error() == QNetworkReply::NoError ? data : QByteArray());
        });
    });
    p->start(QStringLiteral("ffmpeg"), args);
}
