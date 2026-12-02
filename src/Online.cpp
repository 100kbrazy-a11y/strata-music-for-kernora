#include "Online.h"
#include "Common.h"
#include "Library.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QUrlQuery>
#include <QPointer>
#include <memory>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QTimer>
#include <QRegularExpression>

static Online *s_online = nullptr;

Online::Online(QObject *parent) : QObject(parent) { s_online = this; }
Online *Online::instance() { return s_online; }

void Online::getJson(const QUrl &url, std::function<void(const QByteArray &, bool)> done)
{
    QNetworkReply *r = m_net.get(Strata::request(url));
    connect(r, &QNetworkReply::finished, this, [r, done] {
        r->deleteLater();
        done(r->readAll(), r->error() == QNetworkReply::NoError);
    });
}

static QString norm(QString s)
{
    s = s.toLower();
    s.remove(QRegularExpression(QStringLiteral("\\s*[\\(\\[].*?[\\)\\]]")));
    s.remove(QRegularExpression(QStringLiteral("[^\\w\\s]")));
    return s.simplified();
}

void Online::coverSearch(const QString &artist, const QString &album, const QJSValue &callback)
{
    // ask iTunes and Deezer at the same time, best match first
    struct State { QVariantList items; int left = 2; };
    auto st = std::make_shared<State>();
    QJSValue cb = callback;
    const QString want = norm(album), wantArtist = norm(primaryArtist(artist));
    auto finish = [st, cb, want, wantArtist] {
        if (--st->left > 0) return;
        std::stable_sort(st->items.begin(), st->items.end(), [&](const QVariant &a, const QVariant &b) {
            auto score = [&](const QVariantMap &m) { return (norm(m["title"].toString()) == want ? 2 : 0) + (norm(m["artist"].toString()) == wantArtist ? 1 : 0); };
            return score(a.toMap()) > score(b.toMap());
        });
        Strata::call(cb, st->items);
    };
    QUrl it(QStringLiteral("https://itunes.apple.com/search"));
    QUrlQuery q; q.addQueryItem("term", primaryArtist(artist) + ' ' + album); q.addQueryItem("entity", "album"); q.addQueryItem("limit", "12");
    it.setQuery(q);
    getJson(it, [st, finish](const QByteArray &d, bool) {
        for (const QJsonValue &v : QJsonDocument::fromJson(d).object().value("results").toArray()) {
            const QJsonObject o = v.toObject();
            QString art = o.value("artworkUrl100").toString();
            if (art.isEmpty()) continue;
            st->items << QVariantMap{{"url", QString(art).replace(QStringLiteral("100x100bb"), QStringLiteral("1200x1200bb"))},
                                     {"thumb", QString(art).replace(QStringLiteral("100x100bb"), QStringLiteral("300x300bb"))},
                                     {"title", o.value("collectionName").toString()}, {"artist", o.value("artistName").toString()}, {"source", "iTunes"}};
        }
        finish();
    });
    QUrl dz(QStringLiteral("https://api.deezer.com/search/album"));
    QUrlQuery dq; dq.addQueryItem("q", primaryArtist(artist) + ' ' + album); dq.addQueryItem("limit", "10");
    dz.setQuery(dq);
    getJson(dz, [st, finish](const QByteArray &d, bool) {
        for (const QJsonValue &v : QJsonDocument::fromJson(d).object().value("data").toArray()) {
            const QJsonObject o = v.toObject();
            if (o.value("cover_xl").toString().isEmpty()) continue;
            st->items << QVariantMap{{"url", o.value("cover_xl").toString()}, {"thumb", o.value("cover_medium").toString()},
                                     {"title", o.value("title").toString()}, {"artist", o.value("artist").toObject().value("name").toString()}, {"source", "Deezer"}};
        }
        finish();
    });
}

void Online::useCover(const QStringList &songIds, const QString &url, const QJSValue &done)
{
    QNetworkReply *r = m_net.get(Strata::request(QUrl(url), 30000));
    QJSValue cb = done;
    connect(r, &QNetworkReply::finished, this, [this, r, songIds, cb] {
        r->deleteLater();
        const bool ok = r->error() == QNetworkReply::NoError;
        if (ok) Library::instance()->setCoverData(songIds, r->readAll());
        else emit message(QStringLiteral("Couldn't download that cover"));
        Strata::call(cb, ok);
    });
}

void Online::infoSearch(const QString &title, const QString &artist, const QJSValue &callback)
{
    QUrl it(QStringLiteral("https://itunes.apple.com/search"));
    QUrlQuery q; q.addQueryItem("term", title + ' ' + primaryArtist(artist)); q.addQueryItem("entity", "song"); q.addQueryItem("limit", "15");
    it.setQuery(q);
    QJSValue cb = callback;
    getJson(it, [cb](const QByteArray &d, bool) {
        QVariantList out;
        for (const QJsonValue &v : QJsonDocument::fromJson(d).object().value("results").toArray()) {
            const QJsonObject o = v.toObject();
            out << QVariantMap{{"title", o.value("trackName").toString()}, {"artist", o.value("artistName").toString()},
                               {"album", QString(o.value("collectionName").toString()).remove(QRegularExpression(QStringLiteral(" - (Single|EP)$")))},
                               {"albumArtist", o.value("collectionArtistName").toString(o.value("artistName").toString())},
                               {"year", o.value("releaseDate").toString().left(4)}, {"genre", o.value("primaryGenreName").toString()},
                               {"track", o.value("trackNumber").toInt()}, {"disc", o.value("discNumber").toInt()},
                               {"cover", o.value("artworkUrl100").toString().replace(QStringLiteral("100x100bb"), QStringLiteral("1200x1200bb"))},
                               {"thumb", o.value("artworkUrl100").toString()}};
        }
        Strata::call(cb, out);
    });
}

void Online::findMissingCovers()
{
    const QStringList ids = Library::instance()->missingCoverIds();
    if (ids.isEmpty()) { emit message(QStringLiteral("Every album already has a cover")); return; }
    auto left = std::make_shared<int>(int(ids.size()));
    auto found = std::make_shared<int>(0);
    setBusy(QStringLiteral("Finding %1 covers…").arg(ids.size()));
    QPointer<Online> self(this);
    for (const QString &id : ids) {
        const Song *s = Library::instance()->song(id);
        if (!s) { --*left; continue; }
        const QString album = s->album.isEmpty() ? s->title : s->album;
        coverUrl(s->artist, album, s->title, [self, id, left, found](QString url) {
            if (!self) return;
            auto finish = [self, left, found] {
                if (--*left > 0) return;
                self->setBusy({});
                emit self->message(*found ? QStringLiteral("Found %1 covers").arg(*found) : QStringLiteral("No covers found"));
            };
            if (url.isEmpty()) { finish(); return; }
            QNetworkReply *r = self->m_net.get(Strata::request(QUrl(url), 30000));
            connect(r, &QNetworkReply::finished, self, [r, id, found, finish] {
                r->deleteLater();
                if (r->error() == QNetworkReply::NoError) {
                    const Song *s = Library::instance()->song(id);
                    QStringList all;
                    if (s) for (const QString &x : Library::instance()->idsOf(QStringLiteral("album:") + s->albumKey())) all << x;
                    Library::instance()->setCoverData(all.isEmpty() ? QStringList{id} : all, r->readAll());
                    ++*found;
                }
                finish();
            });
        });
    }
}

void Online::findCoversFor(const QStringList &songIds)
{
    QPointer<Online> self(this);
    for (const QString &id : songIds) {
        const Song *s = Library::instance()->song(id);
        if (!s || !s->cover.isEmpty()) continue;
        const QString album = s->album.isEmpty() ? s->title : s->album;
        coverUrl(s->artist, album, s->title, [self, id](QString url) {
            if (!self || url.isEmpty()) return;
            QNetworkReply *r = self->m_net.get(Strata::request(QUrl(url), 30000));
            connect(r, &QNetworkReply::finished, self, [r, id] {
                r->deleteLater();
                if (r->error() != QNetworkReply::NoError) return;
                const Song *s = Library::instance()->song(id);
                if (!s || !s->cover.isEmpty()) return;      // a cover arrived meanwhile (from the phone, say): keep it
                QStringList all = Library::instance()->idsOf(QStringLiteral("album:") + s->albumKey());
                if (all.isEmpty()) all << id;
                Library::instance()->setCoverData(all, r->readAll());
            });
        });
    }
}

void Online::findGenres()
{
    QStringList ids;
    for (const Song &s : Library::instance()->songs()) if (s.genre.isEmpty()) ids << s.id;
    if (ids.isEmpty()) { emit message(QStringLiteral("Every song already has a genre")); return; }
    setBusy(QStringLiteral("Finding genres for %1 songs…").arg(ids.size()));
    auto left = std::make_shared<int>(int(ids.size()));
    auto found = std::make_shared<int>(0);
    QPointer<Online> self(this);
    int delay = 0;
    for (const QString &id : ids) {
        // iTunes allows about 20 lookups a minute: space them out
        QTimer::singleShot(delay, this, [self, id, left, found] {
            if (!self) return;
            const Song *s = Library::instance()->song(id);
            if (!s) { if (--*left == 0) self->setBusy({}); return; }
            QUrl it(QStringLiteral("https://itunes.apple.com/search"));
            QUrlQuery q; q.addQueryItem("term", s->title + ' ' + primaryArtist(s->artist)); q.addQueryItem("entity", "song"); q.addQueryItem("limit", "3");
            it.setQuery(q);
            self->getJson(it, [self, id, left, found](const QByteArray &d, bool) {
                const QJsonArray a = QJsonDocument::fromJson(d).object().value("results").toArray();
                if (!a.isEmpty()) {
                    const QString g = a.first().toObject().value("primaryGenreName").toString();
                    if (!g.isEmpty()) { Library::instance()->editInfo({id}, {{"genre", g}}); ++*found; }
                }
                if (--*left == 0 && self) { self->setBusy({}); emit self->message(QStringLiteral("Found genres for %1 songs").arg(*found)); }
            });
        });
        delay += 3100;
    }
}

void Online::coverUrl(const QString &artist, const QString &album, const QString &title, std::function<void(QString)> done)
{
    const QString key = (primaryArtist(artist) + '|' + album).toLower();
    if (m_coverUrls.contains(key)) { done(m_coverUrls[key]); return; }
    QUrl it(QStringLiteral("https://itunes.apple.com/search"));
    QUrlQuery q; q.addQueryItem("term", primaryArtist(artist) + ' ' + (album.isEmpty() ? title : album));
    q.addQueryItem("entity", album.isEmpty() ? "song" : "album"); q.addQueryItem("limit", "5");
    it.setQuery(q);
    QPointer<Online> self(this);
    getJson(it, [self, key, artist, album, done](const QByteArray &d, bool) {
        QString url;
        const QJsonArray a = QJsonDocument::fromJson(d).object().value("results").toArray();
        const QString want = norm(primaryArtist(artist));
        for (const QJsonValue &v : a) {
            const QJsonObject o = v.toObject();
            if (!want.isEmpty() && !norm(o.value("artistName").toString()).contains(want.left(12))) continue;
            url = o.value("artworkUrl100").toString().replace(QStringLiteral("100x100bb"), QStringLiteral("1000x1000bb"));
            break;
        }
        if (!url.isEmpty() || !self) { if (self) self->m_coverUrls[key] = url; done(url); return; }
        // Deezer next
        QUrl dz(QStringLiteral("https://api.deezer.com/search/album"));
        QUrlQuery dq; dq.addQueryItem("q", primaryArtist(artist) + ' ' + album); dq.addQueryItem("limit", "3");
        dz.setQuery(dq);
        self->getJson(dz, [self, key, done](const QByteArray &d, bool) {
            const QJsonArray a = QJsonDocument::fromJson(d).object().value("data").toArray();
            const QString url = a.isEmpty() ? QString() : a.first().toObject().value("cover_xl").toString();
            if (self) self->m_coverUrls[key] = url;
            done(url);
        });
    });
}

QString Online::artistPictureFile(const QString &name)
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + QStringLiteral("/strata-music/artists");
    return dir + '/' + QString::fromLatin1(QCryptographicHash::hash(name.toLower().toUtf8(), QCryptographicHash::Sha1).toHex().left(20)) + QStringLiteral(".jpg");
}

void Online::artistPicture(const QString &name, const QJSValue &callback)
{
    // saved as a file in the cache, so the pages can clip it into a shape
    QJSValue cb = callback;
    const QString file = artistPictureFile(name);
    if (QFile::exists(file)) { Strata::call(cb, file); return; }
    if (m_artistPics.contains(name)) { Strata::call(cb, QString()); return; }   // looked before, nothing found
    // Deezer allows about 50 requests in 5 seconds: big libraries ask one artist at a time
    if (!m_picTimer) {
        m_picTimer = new QTimer(this);
        m_picTimer->setInterval(150);
        connect(m_picTimer, &QTimer::timeout, this, [this] {
            if (m_picQueue.isEmpty()) { m_picTimer->stop(); return; }
            const auto job = m_picQueue.takeFirst();
            fetchArtistPicture(job.first, job.second);
        });
    }
    for (const auto &j : m_picQueue) if (j.first == name) { m_picWaiters[name] << cb; return; }
    m_picQueue << qMakePair(name, cb);
    if (!m_picTimer->isActive()) m_picTimer->start();
}

void Online::fetchArtistPicture(const QString &name, const QJSValue &first)
{
    QList<QJSValue> waiting = m_picWaiters.take(name);
    waiting.prepend(first);
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + QStringLiteral("/strata-music/artists");
    const QString file = dir + '/' + QString::fromLatin1(QCryptographicHash::hash(name.toLower().toUtf8(), QCryptographicHash::Sha1).toHex().left(20)) + QStringLiteral(".jpg");
    auto cb = std::make_shared<QList<QJSValue>>(waiting);
    auto callAll = [cb](const QString &v) { for (const QJSValue &f : *cb) Strata::call(f, v); };
    QUrl dz(QStringLiteral("https://api.deezer.com/search/artist"));
    QUrlQuery dq; dq.addQueryItem("q", name); dq.addQueryItem("limit", "1");
    dz.setQuery(dq);
    QPointer<Online> self(this);
    getJson(dz, [self, name, callAll, dir, file](const QByteArray &d, bool) {
        if (!self) return;
        const QJsonArray a = QJsonDocument::fromJson(d).object().value("data").toArray();
        QString url;
        if (!a.isEmpty() && norm(a.first().toObject().value("name").toString()) == norm(name)) url = a.first().toObject().value("picture_xl").toString();
        // Deezer's stand-in picture for artists without one has this in its address
        if (url.contains(QLatin1String("/artist//"))) url.clear();
        self->m_artistPics[name] = url;
        if (url.isEmpty()) { callAll(QString()); return; }
        QNetworkReply *r = self->m_net.get(Strata::request(QUrl(url), 30000));
        QObject::connect(r, &QNetworkReply::finished, self, [r, callAll, dir, file] {
            r->deleteLater();
            const QByteArray data = r->readAll();
            if (r->error() != QNetworkReply::NoError || data.isEmpty()) { callAll(QString()); return; }
            QDir().mkpath(dir);
            QFile f(file);
            if (f.open(QIODevice::WriteOnly)) { f.write(data); f.close(); }
            callAll(file);
        });
    });
}
