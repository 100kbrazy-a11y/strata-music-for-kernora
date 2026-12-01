#include "Library.h"
#include "Decoder.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QBuffer>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QUrl>
#include <QSaveFile>
#include <QtConcurrent>
#include <QRandomGenerator>
#include <QProcess>
#include <QCoreApplication>
#include <algorithm>
#include <numeric>
#include <QRegularExpression>
#include <QTextStream>

static Library *s_instance = nullptr;

static const QStringList kAudioExt = {"mp3", "m4a", "m4b", "aac", "alac", "flac", "ogg", "oga", "opus", "webm", "weba", "wav", "aif", "aiff", "wma", "mka", "ape", "wv", "mpc"};

static double now() { return QDateTime::currentMSecsSinceEpoch() / 1000.0; }

static QString toPath(const QString &s)
{
    if (s.startsWith(QLatin1String("file:"))) return QUrl(s).toLocalFile();
    return s;
}

static QString hashId(const QString &s, int len = 16)
{
    return QString::fromLatin1(QCryptographicHash::hash(s.toUtf8(), QCryptographicHash::Sha1).toHex().left(len));
}

QString primaryArtist(const QString &s)
{
    QString out = s;
    static const char *seps[] = {" feat.", " feat ", " ft.", " featuring ", ", ", " & ", ";", " x "};
    for (const char *sep : seps) {
        const int i = out.indexOf(QLatin1String(sep), 0, Qt::CaseInsensitive);
        if (i > 0) out = out.left(i);
    }
    return out.trimmed();
}

QString Song::shownArtist() const { return artist.isEmpty() ? QStringLiteral("Unknown Artist") : artist; }
QString Song::shownAlbum() const { return album.isEmpty() ? QStringLiteral("Unknown Album") : album; }
QString Song::albumKey() const { return (albumArtist.isEmpty() ? primaryArtist(artist) : primaryArtist(albumArtist)) + QStringLiteral("||") + album; }
QString Song::artistKey() const
{
    const QString a = primaryArtist(albumArtist.isEmpty() ? artist : albumArtist);
    return a.isEmpty() ? QStringLiteral("Unknown Artist") : a;
}
void Song::buildKey() { searchKey = (title + ' ' + artist + ' ' + album + ' ' + albumArtist + ' ' + genre + ' ' + year).toLower(); }

// ---------------------------------------------------------------- JSON

static QJsonObject songToJson(const Song &s)
{
    QJsonObject o{{"id", s.id}, {"path", s.path}, {"title", s.title}, {"artist", s.artist}, {"album", s.album},
                  {"duration", s.duration}, {"added", s.added}};
    if (!s.albumArtist.isEmpty()) o["albumArtist"] = s.albumArtist;
    if (!s.genre.isEmpty()) o["genre"] = s.genre;
    if (!s.year.isEmpty()) o["year"] = s.year;
    if (!s.cover.isEmpty()) o["cover"] = s.cover;
    if (!s.yt.isEmpty()) o["yt"] = s.yt;
    if (s.track) o["track"] = s.track;
    if (s.disc) o["disc"] = s.disc;
    if (s.plays) o["plays"] = s.plays;
    if (s.skips) o["skips"] = s.skips;
    if (s.lastPlayed > 0) o["lastPlayed"] = s.lastPlayed;
    if (s.liked > 0) o["liked"] = s.liked;
    if (s.size) o["size"] = double(s.size);
    if (s.mtime > 0) o["mtime"] = s.mtime;
    return o;
}

static Song songFromJson(const QJsonObject &o)
{
    Song s;
    s.id = o["id"].toString();
    s.path = o["path"].toString();
    s.title = o["title"].toString();
    s.artist = o["artist"].toString();
    s.album = o["album"].toString();
    s.albumArtist = o["albumArtist"].toString();
    s.genre = o["genre"].toString();
    s.year = o["year"].toString();
    s.cover = o["cover"].toString();
    s.yt = o["yt"].toString();
    s.track = o["track"].toInt();
    s.disc = o["disc"].toInt();
    s.plays = o["plays"].toInt();
    s.skips = o["skips"].toInt();
    s.duration = o["duration"].toDouble();
    s.added = o["added"].toDouble();
    s.lastPlayed = o["lastPlayed"].toDouble();
    s.liked = o["liked"].toDouble();
    s.size = qint64(o["size"].toDouble());
    s.mtime = o["mtime"].toDouble();
    s.buildKey();
    return s;
}

// ---------------------------------------------------------------- set up

Library::Library(QObject *parent) : QObject(parent)
{
    s_instance = this;
    QDir().mkpath(dataDir());
    QDir().mkpath(coverDir());
    m_saveTimer.setSingleShot(true);
    m_saveTimer.setInterval(1500);
    connect(&m_saveTimer, &QTimer::timeout, this, &Library::saveNow);
    // new or deleted files in the folders show up by themselves
    m_watchTimer.setSingleShot(true);
    m_watchTimer.setInterval(2500);
    connect(&m_watchTimer, &QTimer::timeout, this, &Library::rescan);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this] { m_watchTimer.start(); });
    load();
    QTimer::singleShot(800, this, &Library::rescan);
    // anything not saved yet is saved when the app closes
    connect(qApp, &QCoreApplication::aboutToQuit, this, [this] { if (m_saveTimer.isActive()) { m_saveTimer.stop(); saveNow(); } });
}

Library *Library::instance() { return s_instance; }

QString Library::dataDir() const
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/strata-music");
}
QString Library::coverDir() const { return dataDir() + QStringLiteral("/covers"); }
QString Library::downloadDir() const
{
    QString music = QStandardPaths::writableLocation(QStandardPaths::MusicLocation);
    if (music.isEmpty()) music = QDir::homePath() + QStringLiteral("/Music");
    return music + QStringLiteral("/Strata Music");
}
QString Library::coverPath(const Song &s) const { return s.cover.isEmpty() ? QString() : coverDir() + '/' + s.cover; }

void Library::load()
{
    QFile f(dataDir() + QStringLiteral("/library.json"));
    if (f.open(QIODevice::ReadOnly)) {
        const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
        for (const QJsonValue &v : root["songs"].toArray()) m_songs.push_back(songFromJson(v.toObject()));
        for (const QJsonValue &v : root["folders"].toArray()) m_folders << v.toString();
        for (const QJsonValue &v : root["playlists"].toArray()) {
            const QJsonObject o = v.toObject();
            Playlist p;
            p.id = o["id"].toString(); p.name = o["name"].toString(); p.description = o["description"].toString();
            p.created = o["created"].toDouble();
            for (const QJsonValue &x : o["songs"].toArray()) p.songIds << x.toString();
            m_playlists << p;
        }
        for (const QJsonValue &v : root["smart"].toArray()) {
            const QJsonObject o = v.toObject();
            SmartPlaylist p;
            p.id = o["id"].toString(); p.name = o["name"].toString();
            p.rules = o["rules"].toArray().toVariantList();
            p.matchAll = o["matchAll"].toBool(true);
            p.sort = o["sort"].toString(QStringLiteral("added"));
            p.desc = o["desc"].toBool(true);
            p.limit = o["limit"].toInt();
            m_smart << p;
        }
        m_history = root["history"].toArray().toVariantList();
    }
    if (m_smart.isEmpty()) {
        // the built-in ones, like on the Mac
        auto add = [this](const char *id, const char *name, QVariantList rules, const char *sort, int limit) {
            SmartPlaylist p; p.id = QLatin1String(id); p.name = QLatin1String(name); p.rules = rules; p.sort = QLatin1String(sort); p.limit = limit; m_smart << p;
        };
        add("most-played", "Most Played", {QVariantMap{{"field", "plays"}, {"op", ">"}, {"value", 0}}}, "plays", 50);
        add("recently-played", "Recently Played", {QVariantMap{{"field", "lastPlayed"}, {"op", ">"}, {"value", 0}}}, "lastPlayed", 50);
        add("never-played", "Never Played", {QVariantMap{{"field", "plays"}, {"op", "=="}, {"value", 0}}}, "added", 0);
    }
    if (m_folders.isEmpty()) {
        const QString music = QStandardPaths::writableLocation(QStandardPaths::MusicLocation);
        if (!music.isEmpty() && QDir(music).exists()) m_folders << music;
    }
    rebuild();
}

void Library::saveSoon() { m_saveTimer.start(); }

void Library::saveNow()
{
    QJsonArray songs, folders, pls, smart;
    for (const Song &s : m_songs) songs.append(songToJson(s));
    for (const QString &f : m_folders) folders.append(f);
    for (const Playlist &p : m_playlists)
        pls.append(QJsonObject{{"id", p.id}, {"name", p.name}, {"description", p.description}, {"created", p.created}, {"songs", QJsonArray::fromStringList(p.songIds)}});
    for (const SmartPlaylist &p : m_smart)
        smart.append(QJsonObject{{"id", p.id}, {"name", p.name}, {"rules", QJsonArray::fromVariantList(p.rules)}, {"matchAll", p.matchAll},
                                 {"sort", p.sort}, {"desc", p.desc}, {"limit", p.limit}});
    while (m_history.size() > 20000) m_history.removeFirst();
    QJsonObject root{{"version", 1}, {"songs", songs}, {"folders", folders}, {"playlists", pls}, {"smart", smart},
                     {"history", QJsonArray::fromVariantList(m_history)}};
    QSaveFile f(dataDir() + QStringLiteral("/library.json"));
    if (f.open(QIODevice::WriteOnly)) { f.write(QJsonDocument(root).toJson(QJsonDocument::Compact)); f.commit(); }
}

void Library::rebuild()
{
    m_byId.clear(); m_byPath.clear();
    m_byId.reserve(m_songs.size());
    for (int i = 0; i < m_songs.size(); ++i) { m_byId.insert(m_songs[i].id, i); m_byPath.insert(m_songs[i].path, i); }
    // albums
    m_albums.clear(); m_albumIndex.clear();
    for (int i = 0; i < m_songs.size(); ++i) {
        const Song &s = m_songs[i];
        const QString key = s.albumKey();
        auto it = m_albumIndex.find(key);
        if (it == m_albumIndex.end()) {
            Album a;
            a.key = key; a.title = s.shownAlbum();
            a.artist = primaryArtist(s.albumArtist.isEmpty() ? s.artist : s.albumArtist);
            if (a.artist.isEmpty()) a.artist = QStringLiteral("Unknown Artist");
            it = m_albumIndex.insert(key, m_albums.size());
            m_albums.push_back(a);
        }
        Album &a = m_albums[*it];
        a.songs << i; a.count++; a.duration += s.duration;
        a.added = std::max(a.added, s.added);
        if (a.cover.isEmpty() && !s.cover.isEmpty()) a.cover = coverPath(s);
        if (a.year.isEmpty()) a.year = s.year;
        if (a.genre.isEmpty()) a.genre = s.genre;
    }
    for (Album &a : m_albums)
        std::sort(a.songs.begin(), a.songs.end(), [this](int x, int y) {
            const Song &p = m_songs[x], &q = m_songs[y];
            if (p.disc != q.disc) return p.disc < q.disc;
            if (p.track != q.track) return p.track < q.track;
            return p.title.localeAwareCompare(q.title) < 0;
        });
    // artists
    QHash<QString, int> ai;
    m_artists.clear();
    for (const Album &a : m_albums) {
        auto it = ai.find(a.artist);
        if (it == ai.end()) { it = ai.insert(a.artist, m_artists.size()); m_artists.push_back(Artist{a.artist, {}, 0, 0, 0, 0}); }
        Artist &ar = m_artists[*it];
        ar.count += a.count; ar.albums++;
        ar.added = std::max(ar.added, a.added);
        if (ar.cover.isEmpty()) ar.cover = a.cover;
        for (int i : a.songs) ar.plays += m_songs[i].plays;
    }
    // watch the folders (and the ones inside, up to a sensible amount)
    if (!m_watcher.directories().isEmpty()) m_watcher.removePaths(m_watcher.directories());
    QStringList dirs;
    for (const QString &f : m_folders) {
        if (!QDir(f).exists()) continue;
        dirs << f;
        QDirIterator it(f, QDir::Dirs | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
        while (it.hasNext() && dirs.size() < 600) dirs << it.next();
    }
    if (!dirs.isEmpty()) m_watcher.addPaths(dirs);
    ++m_revision;
    emit changed();
}

const Song *Library::song(const QString &id) const
{
    auto it = m_byId.constFind(id);
    return it == m_byId.constEnd() ? nullptr : &m_songs[*it];
}
Song *Library::songMut(const QString &id)
{
    auto it = m_byId.constFind(id);
    return it == m_byId.constEnd() ? nullptr : &m_songs[*it];
}
const Library::Album *Library::album(const QString &key) const
{
    auto it = m_albumIndex.constFind(key);
    return it == m_albumIndex.constEnd() ? nullptr : &m_albums[*it];
}

// ---------------------------------------------------------------- what QML reads

static QVariantMap songMap(const Song &s, const QString &cover)
{
    return {{"id", s.id}, {"path", s.path}, {"title", s.title}, {"artist", s.shownArtist()}, {"rawArtist", s.artist},
            {"album", s.shownAlbum()}, {"rawAlbum", s.album}, {"albumArtist", s.albumArtist}, {"albumKey", s.albumKey()},
            {"artistKey", s.artistKey()}, {"genre", s.genre}, {"year", s.year}, {"track", s.track}, {"disc", s.disc},
            {"duration", s.duration}, {"cover", cover}, {"liked", s.liked > 0}, {"plays", s.plays}, {"added", s.added},
            {"lastPlayed", s.lastPlayed}, {"yt", s.yt}, {"size", double(s.size)}};
}

QVariantMap Library::get(const QString &id) const
{
    const Song *s = song(id);
    return s ? songMap(*s, coverPath(*s)) : QVariantMap();
}

QVariantMap Library::albumInfo(const QString &key) const
{
    const Album *a = album(key);
    if (!a) return {};
    QStringList ids;
    for (int i : a->songs) ids << m_songs[i].id;
    return {{"key", a->key}, {"title", a->title}, {"artist", a->artist}, {"year", a->year}, {"cover", a->cover}, {"genre", a->genre},
            {"count", a->count}, {"duration", a->duration}, {"ids", ids}};
}

QVariantMap Library::artistInfo(const QString &name) const
{
    QVariantList albums;
    QStringList ids;
    int count = 0;
    QString cover;
    QVector<const Album *> list;
    for (const Album &a : m_albums) if (a.artist == name) list << &a;
    std::sort(list.begin(), list.end(), [](const Album *x, const Album *y) { return x->year > y->year; });
    for (const Album *a : list) {
        albums << QVariantMap{{"key", a->key}, {"title", a->title}, {"year", a->year}, {"cover", a->cover}, {"count", a->count}};
        for (int i : a->songs) ids << m_songs[i].id;
        count += a->count;
        if (cover.isEmpty()) cover = a->cover;
    }
    // songs where they're only featured
    QStringList featured;
    for (const Song &s : m_songs)
        if (s.artistKey() != name && s.artist.contains(name, Qt::CaseInsensitive)) featured << s.id;
    // most played first, for "Top songs"
    QStringList top = ids;
    std::stable_sort(top.begin(), top.end(), [this](const QString &a, const QString &b) { return song(a)->plays > song(b)->plays; });
    return {{"name", name}, {"albums", albums}, {"ids", ids}, {"top", top.mid(0, 10)}, {"featured", featured}, {"count", count}, {"cover", cover}};
}

QVariantMap Library::playlistInfo(const QString &id) const
{
    for (const Playlist &p : m_playlists) {
        if (p.id != id) continue;
        QStringList covers;
        double dur = 0;
        for (const QString &sid : p.songIds) {
            const Song *s = song(sid);
            if (!s) continue;
            dur += s->duration;
            const QString c = coverPath(*s);
            if (!c.isEmpty() && !covers.contains(c) && covers.size() < 4) covers << c;
        }
        return {{"id", p.id}, {"name", p.name}, {"description", p.description}, {"count", p.songIds.size()}, {"covers", covers},
                {"duration", dur}, {"ids", p.songIds}, {"smart", false}};
    }
    for (const SmartPlaylist &p : m_smart) {
        if (p.id != id) continue;
        const QStringList ids = idsOf(QStringLiteral("smart:") + id);
        QStringList covers;
        for (const QString &sid : ids) { const Song *s = song(sid); if (s && !s->cover.isEmpty() && !covers.contains(coverPath(*s)) && covers.size() < 4) covers << coverPath(*s); }
        return {{"id", p.id}, {"name", p.name}, {"count", ids.size()}, {"covers", covers}, {"ids", ids}, {"smart", true},
                {"rules", p.rules}, {"matchAll", p.matchAll}, {"sort", p.sort}, {"desc", p.desc}, {"limit", p.limit}};
    }
    return {};
}

QVariantList Library::playlistList() const
{
    QVariantList out;
    for (const Playlist &p : m_playlists) out << playlistInfo(p.id);
    return out;
}

QVariantList Library::smartList() const
{
    QVariantList out;
    for (const SmartPlaylist &p : m_smart) out << QVariantMap{{"id", p.id}, {"name", p.name}};
    return out;
}

static double fieldValue(const Song &s, const QString &f)
{
    const double t = now();
    if (f == QLatin1String("plays")) return s.plays;
    if (f == QLatin1String("skips")) return s.skips;
    if (f == QLatin1String("duration")) return s.duration;
    if (f == QLatin1String("year")) return s.year.toDouble();
    if (f == QLatin1String("added")) return (t - s.added) / 86400.0;               // days ago
    if (f == QLatin1String("lastPlayed")) return s.lastPlayed > 0 ? (t - s.lastPlayed) / 86400.0 : 0;
    if (f == QLatin1String("liked")) return s.liked > 0 ? 1 : 0;
    return 0;
}

static QString fieldText(const Song &s, const QString &f)
{
    if (f == QLatin1String("artist")) return s.artist;
    if (f == QLatin1String("album")) return s.album;
    if (f == QLatin1String("genre")) return s.genre;
    if (f == QLatin1String("title")) return s.title;
    return {};
}

static bool ruleMatches(const Song &s, const QVariantMap &r)
{
    const QString f = r.value("field").toString(), op = r.value("op").toString();
    if (f == QLatin1String("artist") || f == QLatin1String("album") || f == QLatin1String("genre") || f == QLatin1String("title")) {
        const QString v = fieldText(s, f), want = r.value("value").toString();
        if (op == QLatin1String("contains")) return v.contains(want, Qt::CaseInsensitive);
        if (op == QLatin1String("!contains")) return !v.contains(want, Qt::CaseInsensitive);
        if (op == QLatin1String("==")) return v.compare(want, Qt::CaseInsensitive) == 0;
        if (op == QLatin1String("!=")) return v.compare(want, Qt::CaseInsensitive) != 0;
        return false;
    }
    if (f == QLatin1String("lastPlayed") && s.lastPlayed <= 0 && op != QLatin1String("==")) return op == QLatin1String(">") ? false : false;
    const double v = fieldValue(s, f), want = r.value("value").toDouble();
    if (op == QLatin1String(">")) return v > want;
    if (op == QLatin1String("<")) return v < want;
    if (op == QLatin1String(">=")) return v >= want;
    if (op == QLatin1String("<=")) return v <= want;
    if (op == QLatin1String("==")) return std::abs(v - want) < 1e-9;
    if (op == QLatin1String("!=")) return std::abs(v - want) >= 1e-9;
    return false;
}

QVector<int> Library::indexesFor(const QString &source) const
{
    QVector<int> out;
    const QString kind = source.section(':', 0, 0), arg = source.section(':', 1);
    if (source.isEmpty() || kind == QLatin1String("all")) {
        out.resize(m_songs.size());
        std::iota(out.begin(), out.end(), 0);
    } else if (kind == QLatin1String("favorites")) {
        for (int i = 0; i < m_songs.size(); ++i) if (m_songs[i].liked > 0) out << i;
        std::sort(out.begin(), out.end(), [this](int a, int b) { return m_songs[a].liked > m_songs[b].liked; });
    } else if (kind == QLatin1String("recent")) {
        const double since = now() - 60 * 86400;
        for (int i = 0; i < m_songs.size(); ++i) if (m_songs[i].added >= since) out << i;
        std::sort(out.begin(), out.end(), [this](int a, int b) { return m_songs[a].added > m_songs[b].added; });
        if (out.size() < 30) {   // a library added long ago still shows its newest songs
            out.clear();
            out.resize(m_songs.size());
            std::iota(out.begin(), out.end(), 0);
            std::sort(out.begin(), out.end(), [this](int a, int b) { return m_songs[a].added > m_songs[b].added; });
            out.resize(std::min<int>(out.size(), 100));
        }
    } else if (kind == QLatin1String("playlist")) {
        for (const Playlist &p : m_playlists)
            if (p.id == arg) { for (const QString &id : p.songIds) { auto it = m_byId.constFind(id); if (it != m_byId.constEnd()) out << *it; } break; }
    } else if (kind == QLatin1String("smart")) {
        for (const SmartPlaylist &p : m_smart) {
            if (p.id != arg) continue;
            for (int i = 0; i < m_songs.size(); ++i) {
                bool any = false, all = true;
                for (const QVariant &r : p.rules) { const bool m = ruleMatches(m_songs[i], r.toMap()); any |= m; all &= m; }
                if (p.rules.isEmpty() || (p.matchAll ? all : any)) out << i;
            }
            const QString key = p.sort;
            std::sort(out.begin(), out.end(), [&](int a, int b) {
                const Song &x = m_songs[a], &y = m_songs[b];
                double vx = 0, vy = 0;
                if (key == QLatin1String("plays")) { vx = x.plays; vy = y.plays; }
                else if (key == QLatin1String("lastPlayed")) { vx = x.lastPlayed; vy = y.lastPlayed; }
                else if (key == QLatin1String("duration")) { vx = x.duration; vy = y.duration; }
                else if (key == QLatin1String("random")) { vx = qHash(x.id); vy = qHash(y.id); }
                else { vx = x.added; vy = y.added; }
                return p.desc ? vx > vy : vx < vy;
            });
            if (p.limit > 0 && out.size() > p.limit) out.resize(p.limit);
            break;
        }
    } else if (kind == QLatin1String("album")) {
        if (const Album *a = album(arg)) out = a->songs;
    } else if (kind == QLatin1String("artist")) {
        for (const Album &a : m_albums) if (a.artist == arg) out += a.songs;
    } else if (kind == QLatin1String("genre")) {
        for (int i = 0; i < m_songs.size(); ++i) if (m_songs[i].genre.compare(arg, Qt::CaseInsensitive) == 0) out << i;
    } else if (kind == QLatin1String("ids")) {
        for (const QString &id : arg.split(',', Qt::SkipEmptyParts)) { auto it = m_byId.constFind(id); if (it != m_byId.constEnd()) out << *it; }
    }
    return out;
}

QStringList Library::idsOf(const QString &source) const
{
    QStringList out;
    for (int i : indexesFor(source)) out << m_songs[i].id;
    return out;
}

QStringList Library::genres() const
{
    QHash<QString, int> n;
    for (const Song &s : m_songs) if (!s.genre.isEmpty()) n[s.genre]++;
    QStringList out = n.keys();
    std::sort(out.begin(), out.end(), [&](const QString &a, const QString &b) { return n[a] > n[b]; });
    return out;
}

// ---------------------------------------------------------------- folders and scanning

void Library::addFolder(const QString &pathOrUrl)
{
    const QString p = QDir::cleanPath(toPath(pathOrUrl));
    if (p.isEmpty() || m_folders.contains(p)) return;
    m_folders << p;
    emit foldersChanged();
    saveSoon();
    scan({p}, {});
}

void Library::removeFolder(const QString &path)
{
    if (!m_folders.removeAll(path)) return;
    const QString prefix = path.endsWith('/') ? path : path + '/';
    QVector<Song> keep;
    for (const Song &s : m_songs) if (!s.path.startsWith(prefix) || !s.yt.isEmpty()) keep << s;
    m_songs = keep;
    emit foldersChanged();
    rebuild();
    saveSoon();
}

void Library::addFiles(const QStringList &pathsOrUrls)
{
    QStringList files, dirs;
    for (const QString &x : pathsOrUrls) {
        const QString p = toPath(x);
        QFileInfo fi(p);
        if (fi.isDir()) dirs << p;
        else if (fi.isFile()) {
            if (p.endsWith(QLatin1String(".m3u"), Qt::CaseInsensitive) || p.endsWith(QLatin1String(".m3u8"), Qt::CaseInsensitive)) importM3u(p);
            else if (p.endsWith(QLatin1String(".zip"), Qt::CaseInsensitive)) {
                // an Android music pack: unpack into the downloads folder and add it
                const QString dest = downloadDir() + QStringLiteral("/Packs/") + fi.completeBaseName();
                QDir().mkpath(dest);
                QProcess::execute(QStringLiteral("bsdtar"), {QStringLiteral("-xf"), p, QStringLiteral("-C"), dest});
                dirs << dest;
                if (!m_folders.contains(downloadDir())) { m_folders << downloadDir(); emit foldersChanged(); }
            } else files << p;
        }
    }
    for (const QString &d : dirs) if (!m_folders.contains(d)) { addFolder(d); }
    if (!files.isEmpty()) scan({}, files);
}

void Library::rescan() { scan(m_folders, {}); }

QString Library::storeCover(const QByteArray &data, const QString &key)
{
    if (data.isEmpty()) return {};
    const QString name = hashId(key, 20) + QStringLiteral(".jpg");
    const QString path = coverDir() + '/' + name;
    if (QFile::exists(path)) return name;
    QImage img;
    if (!img.loadFromData(data)) return {};
    if (img.width() > 1000 || img.height() > 1000) img = img.scaled(1000, 1000, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    if (!img.save(path, "JPG", 90)) return {};
    return name;
}

QString Library::findFolderCover(const QString &dir, const QString &key)
{
    static const QStringList names = {"cover.jpg", "cover.png", "folder.jpg", "folder.png", "front.jpg", "front.png", "album.jpg", "Cover.jpg", "Folder.jpg", "AlbumArt.jpg"};
    for (const QString &n : names) {
        QFile f(dir + '/' + n);
        if (f.exists() && f.open(QIODevice::ReadOnly)) return storeCover(f.readAll(), key);
    }
    return {};
}

void Library::scan(const QStringList &roots, const QStringList &files)
{
    if (m_scanning) { m_rescanQueued = true; return; }
    m_scanning = true;
    m_scanStatus = QStringLiteral("Looking for music…");
    emit scanningChanged();

    // what we already know, so unchanged files aren't read again
    QHash<QString, QPair<qint64, double>> known;
    for (const Song &s : m_songs) known.insert(s.path, {s.size, s.mtime});
    const QString covers = coverDir();

    struct Found { Song song; QByteArray cover; };
    struct Result { QVector<Found> found; QStringList seen; };
    auto *watcher = new QFutureWatcher<Result>(this);
    QPointer<Library> self(this);
    connect(watcher, &QFutureWatcher<Result>::finished, this, [this, watcher, roots, files] {
        const Result r = watcher->result();
        watcher->deleteLater();
        const double t = now();
        int added = 0, updated = 0;
        for (const Found &f : r.found) {
            Song s = f.song;
            QString cover = storeCover(f.cover, s.albumKey());
            if (cover.isEmpty()) cover = findFolderCover(QFileInfo(s.path).absolutePath(), s.albumKey());
            auto it = m_byPath.constFind(s.path);
            if (it != m_byPath.constEnd()) {
                Song &old = m_songs[*it];
                // keep what the person did with it: plays, likes, edits that were saved
                s.id = old.id; s.added = old.added; s.plays = old.plays; s.skips = old.skips; s.lastPlayed = old.lastPlayed;
                s.liked = old.liked; s.yt = old.yt;
                if (cover.isEmpty()) cover = old.cover;
                s.cover = cover;
                s.buildKey();
                old = s;
                ++updated;
            } else {
                s.id = hashId(s.path);
                s.added = t;
                s.cover = cover;
                s.buildKey();
                m_byPath.insert(s.path, m_songs.size());
                m_songs.push_back(s);
                ++added;
            }
        }
        // songs whose files are gone from a scanned folder
        int removed = 0;
        if (!roots.isEmpty()) {
            const QSet<QString> seen(r.seen.begin(), r.seen.end());
            QVector<Song> keep;
            for (const Song &s : m_songs) {
                bool underRoot = false;
                for (const QString &root : roots) if (s.path.startsWith(root.endsWith('/') ? root : root + '/')) { underRoot = true; break; }
                if (underRoot && !seen.contains(s.path) && !QFile::exists(s.path)) { ++removed; continue; }
                keep << s;
            }
            m_songs = keep;
        }
        m_scanning = false;
        m_scanStatus.clear();
        emit scanningChanged();
        if (added || updated || removed) { rebuild(); saveSoon(); }
        if (added && !files.isEmpty()) emit message(added == 1 ? QStringLiteral("Added 1 song") : QStringLiteral("Added %1 songs").arg(added));
        if (m_rescanQueued) { m_rescanQueued = false; QTimer::singleShot(200, this, &Library::rescan); }
    });

    watcher->setFuture(QtConcurrent::run([roots, files, known, self]() -> Result {
        Result r;
        QStringList todo = files;
        for (const QString &root : roots) {
            QDirIterator it(root, QDir::Files | QDir::Readable, QDirIterator::Subdirectories | QDirIterator::FollowSymlinks);
            while (it.hasNext()) {
                const QString p = it.next();
                if (!kAudioExt.contains(QFileInfo(p).suffix().toLower())) continue;
                r.seen << p;
                todo << p;
            }
        }
        int n = 0;
        for (const QString &p : todo) {
            const QFileInfo fi(p);
            const qint64 size = fi.size();
            const double mtime = fi.lastModified().toMSecsSinceEpoch() / 1000.0;
            auto k = known.constFind(p);
            if (k != known.constEnd() && k->first == size && std::abs(k->second - mtime) < 1) continue;
            const Decoder::Info info = Decoder::probe(p, true);
            if (!info.ok || info.duration < 1) continue;
            Song s;
            s.path = p;
            s.title = info.title.isEmpty() ? fi.completeBaseName() : info.title;
            s.artist = info.artist; s.album = info.album; s.albumArtist = info.albumArtist;
            s.genre = info.genre; s.year = info.year; s.track = info.track; s.disc = info.disc;
            s.duration = info.duration; s.size = size; s.mtime = mtime;
            // "Artist - Title.mp3" with no tags
            if (info.title.isEmpty() && info.artist.isEmpty() && s.title.contains(QLatin1String(" - "))) {
                s.artist = s.title.section(QStringLiteral(" - "), 0, 0).trimmed();
                s.title = s.title.section(QStringLiteral(" - "), 1).trimmed();
            }
            r.found.push_back({s, info.cover});
            if (++n % 50 == 0 && self) QMetaObject::invokeMethod(self, [self, n] {
                if (self) { self->m_scanStatus = QStringLiteral("Reading %1 songs…").arg(n); emit self->scanningChanged(); }
            }, Qt::QueuedConnection);
        }
        return r;
    }));
}

QString Library::addDownloaded(const QString &path, const QVariantMap &meta, const QByteArray &cover)
{
    const Decoder::Info info = Decoder::probe(path, false);
    Song s;
    s.path = path;
    s.id = hashId(path);
    s.title = meta.value("title").toString();
    s.artist = meta.value("artist").toString();
    s.album = meta.value("album").toString();
    s.albumArtist = meta.value("albumArtist").toString();
    s.year = meta.value("year").toString();
    s.genre = meta.value("genre").toString();
    s.track = meta.value("track").toInt();
    s.yt = meta.value("yt").toString();
    s.duration = info.ok ? info.duration : meta.value("duration").toDouble();
    s.added = now();
    QFileInfo fi(path);
    s.size = fi.size(); s.mtime = fi.lastModified().toMSecsSinceEpoch() / 1000.0;
    s.cover = storeCover(cover, s.albumKey());
    s.buildKey();
    auto it = m_byPath.constFind(path);
    if (it != m_byPath.constEnd()) { s.id = m_songs[*it].id; s.plays = m_songs[*it].plays; s.liked = m_songs[*it].liked; m_songs[*it] = s; }
    else m_songs.push_back(s);
    if (!m_folders.contains(downloadDir())) { m_folders << downloadDir(); emit foldersChanged(); }
    rebuild();
    saveSoon();
    return s.id;
}

// ---------------------------------------------------------------- likes, playlists

bool Library::isLiked(const QString &id) const { const Song *s = song(id); return s && s->liked > 0; }

void Library::setLiked(const QStringList &ids, bool on)
{
    const double t = now();
    for (const QString &id : ids) if (Song *s = songMut(id)) s->liked = on ? (s->liked > 0 ? s->liked : t) : 0;
    ++m_revision;
    emit likesChanged();
    emit changed();
    saveSoon();
}

void Library::toggleLike(const QString &id) { setLiked({id}, !isLiked(id)); }

QString Library::newId() const { return hashId(QString::number(QRandomGenerator::global()->generate64()) + QString::number(now()), 12); }

QString Library::createPlaylist(const QString &name, const QStringList &ids)
{
    Playlist p;
    p.id = newId();
    p.name = name.trimmed().isEmpty() ? QStringLiteral("New Playlist") : name.trimmed();
    p.songIds = ids;
    p.created = now();
    m_playlists << p;
    emit playlistsChanged();
    saveSoon();
    return p.id;
}

void Library::renamePlaylist(const QString &id, const QString &name)
{
    for (Playlist &p : m_playlists) if (p.id == id && !name.trimmed().isEmpty()) p.name = name.trimmed();
    for (SmartPlaylist &p : m_smart) if (p.id == id && !name.trimmed().isEmpty()) p.name = name.trimmed();
    emit playlistsChanged();
    saveSoon();
}

void Library::setPlaylistDescription(const QString &id, const QString &text)
{
    for (Playlist &p : m_playlists) if (p.id == id) p.description = text;
    emit playlistsChanged();
    saveSoon();
}

void Library::deletePlaylist(const QString &id)
{
    m_playlists.erase(std::remove_if(m_playlists.begin(), m_playlists.end(), [&](const Playlist &p) { return p.id == id; }), m_playlists.end());
    emit playlistsChanged();
    saveSoon();
}

QString Library::duplicatePlaylist(const QString &id)
{
    for (const Playlist &p : m_playlists) if (p.id == id) return createPlaylist(p.name + QStringLiteral(" copy"), p.songIds);
    return {};
}

int Library::addToPlaylist(const QString &id, const QStringList &ids)
{
    int n = 0;
    for (Playlist &p : m_playlists) {
        if (p.id != id) continue;
        for (const QString &s : ids) if (!p.songIds.contains(s)) { p.songIds << s; ++n; }
    }
    emit playlistsChanged();
    ++m_revision;
    emit changed();
    saveSoon();
    return n;
}

void Library::removeFromPlaylist(const QString &id, const QList<int> &positions)
{
    for (Playlist &p : m_playlists) {
        if (p.id != id) continue;
        QList<int> pos = positions;
        std::sort(pos.begin(), pos.end(), std::greater<int>());
        for (int i : pos) if (i >= 0 && i < p.songIds.size()) p.songIds.removeAt(i);
    }
    emit playlistsChanged();
    ++m_revision;
    emit changed();
    saveSoon();
}

void Library::movePlaylistItem(const QString &id, int from, int to)
{
    for (Playlist &p : m_playlists)
        if (p.id == id && from >= 0 && from < p.songIds.size() && to >= 0 && to < p.songIds.size()) p.songIds.move(from, to);
    emit playlistsChanged();
    ++m_revision;
    emit changed();
    saveSoon();
}

QString Library::exportM3u(const QString &id)
{
    const QVariantMap info = playlistInfo(id);
    if (info.isEmpty()) return {};
    QString dir = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    if (dir.isEmpty()) dir = QDir::homePath();
    QString name = info.value("name").toString();
    name.replace(QRegularExpression(QStringLiteral("[/\\\\:*?\"<>|]")), QStringLiteral("_"));
    const QString path = dir + '/' + name + QStringLiteral(".m3u8");
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) return {};
    QTextStream out(&f);
    out << "#EXTM3U\n";
    for (const QString &sid : info.value("ids").toStringList()) {
        const Song *s = song(sid);
        if (!s) continue;
        out << "#EXTINF:" << int(s->duration) << ',' << s->shownArtist() << " - " << s->title << '\n' << s->path << '\n';
    }
    return path;
}

QString Library::importM3u(const QString &pathOrUrl)
{
    const QString path = toPath(pathOrUrl);
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return {};
    const QString base = QFileInfo(path).absolutePath();
    QStringList ids, missing;
    for (QString line : QString::fromUtf8(f.readAll()).split('\n')) {
        line = line.trimmed();
        if (line.isEmpty() || line.startsWith('#')) continue;
        QString p = line.startsWith(QLatin1String("file:")) ? QUrl(line).toLocalFile() : line;
        if (QFileInfo(p).isRelative()) p = QDir(base).absoluteFilePath(p);
        p = QDir::cleanPath(p);
        auto it = m_byPath.constFind(p);
        if (it != m_byPath.constEnd()) ids << m_songs[*it].id;
        else if (QFile::exists(p)) missing << p;
    }
    if (!missing.isEmpty()) {
        for (const QString &p : missing) {
            const Decoder::Info info = Decoder::probe(p, true);
            if (!info.ok) continue;
            QVariantMap m{{"title", info.title.isEmpty() ? QFileInfo(p).completeBaseName() : info.title}, {"artist", info.artist},
                          {"album", info.album}, {"albumArtist", info.albumArtist}, {"year", info.year}, {"genre", info.genre}, {"track", info.track}};
            ids << addDownloaded(p, m, info.cover);
        }
    }
    return createPlaylist(QFileInfo(path).completeBaseName(), ids);
}

QString Library::saveSmartPlaylist(const QVariantMap &def)
{
    SmartPlaylist p;
    p.id = def.value("id").toString();
    if (p.id.isEmpty()) p.id = newId();
    p.name = def.value("name").toString().trimmed();
    if (p.name.isEmpty()) p.name = QStringLiteral("Smart Playlist");
    p.rules = def.value("rules").toList();
    p.matchAll = def.value("matchAll", true).toBool();
    p.sort = def.value("sort", QStringLiteral("added")).toString();
    p.desc = def.value("desc", true).toBool();
    p.limit = def.value("limit").toInt();
    bool found = false;
    for (SmartPlaylist &x : m_smart) if (x.id == p.id) { x = p; found = true; }
    if (!found) m_smart << p;
    emit playlistsChanged();
    ++m_revision;
    emit changed();
    saveSoon();
    return p.id;
}

void Library::deleteSmartPlaylist(const QString &id)
{
    m_smart.erase(std::remove_if(m_smart.begin(), m_smart.end(), [&](const SmartPlaylist &p) { return p.id == id; }), m_smart.end());
    emit playlistsChanged();
    saveSoon();
}

void Library::removeSongs(const QStringList &ids, bool deleteFiles)
{
    const QSet<QString> gone(ids.begin(), ids.end());
    QVector<Song> keep;
    for (const Song &s : m_songs) {
        if (!gone.contains(s.id)) { keep << s; continue; }
        if (deleteFiles) {
            // into the trash, not gone for good
            if (!QFile::moveToTrash(s.path)) QFile::remove(s.path);
        }
    }
    m_songs = keep;
    for (Playlist &p : m_playlists) p.songIds.erase(std::remove_if(p.songIds.begin(), p.songIds.end(), [&](const QString &x) { return gone.contains(x); }), p.songIds.end());
    rebuild();
    emit playlistsChanged();
    saveSoon();
}

void Library::editInfo(const QStringList &ids, const QVariantMap &fields)
{
    for (const QString &id : ids) {
        Song *s = songMut(id);
        if (!s) continue;
        const QString oldKey = s->albumKey();
        if (fields.contains("title")) s->title = fields["title"].toString();
        if (fields.contains("artist")) s->artist = fields["artist"].toString();
        if (fields.contains("album")) s->album = fields["album"].toString();
        if (fields.contains("albumArtist")) s->albumArtist = fields["albumArtist"].toString();
        if (fields.contains("genre")) s->genre = fields["genre"].toString();
        if (fields.contains("year")) s->year = fields["year"].toString();
        if (fields.contains("track")) s->track = fields["track"].toInt();
        if (fields.contains("disc")) s->disc = fields["disc"].toInt();
        s->buildKey();
        Q_UNUSED(oldKey);
        // write the tags into the file too, with ffmpeg (copies the sound as it is, so nothing is re-encoded)
        const QString tmp = s->path + QStringLiteral(".strata-tags.") + QFileInfo(s->path).suffix();
        QStringList args = {"-hide_banner", "-loglevel", "error", "-y", "-i", s->path, "-map", "0", "-c", "copy",
                            "-metadata", "title=" + s->title, "-metadata", "artist=" + s->artist, "-metadata", "album=" + s->album,
                            "-metadata", "album_artist=" + s->albumArtist, "-metadata", "genre=" + s->genre, "-metadata", "date=" + s->year};
        if (s->track) args << "-metadata" << "track=" + QString::number(s->track);
        args << tmp;
        auto *p = new QProcess(this);
        const QString path = s->path, sid = s->id;
        connect(p, &QProcess::finished, this, [this, p, tmp, path, sid](int code) {
            p->deleteLater();
            if (code == 0 && QFileInfo(tmp).size() > 0) {
                QFile::remove(path);
                QFile::rename(tmp, path);
                if (Song *x = songMut(sid)) { QFileInfo fi(path); x->size = fi.size(); x->mtime = fi.lastModified().toMSecsSinceEpoch() / 1000.0; saveSoon(); }
            } else QFile::remove(tmp);
        });
        p->start(QStringLiteral("ffmpeg"), args);
    }
    rebuild();
    for (const QString &id : ids) emit songUpdated(id);
    saveSoon();
}

void Library::setCover(const QStringList &ids, const QString &imagePathOrUrl)
{
    QFile f(toPath(imagePathOrUrl));
    if (f.open(QIODevice::ReadOnly)) setCoverData(ids, f.readAll());
}

void Library::setCoverData(const QStringList &ids, const QByteArray &data)
{
    if (ids.isEmpty() || data.isEmpty()) return;
    const Song *first = song(ids.first());
    if (!first) return;
    // a new name each time so every view reloads the picture
    const QString key = first->albumKey() + QString::number(now());
    const QString name = storeCover(data, key);
    if (name.isEmpty()) return;
    const QString album = first->albumKey();
    for (Song &s : m_songs)
        if (ids.contains(s.id) || (ids.size() == 1 && s.albumKey() == album && s.cover.isEmpty())) s.cover = name;
    rebuild();
    for (const QString &id : ids) emit songUpdated(id);
    saveSoon();
}

QStringList Library::missingCoverIds() const
{
    QStringList out;
    QSet<QString> albums;
    for (const Song &s : m_songs)
        if (s.cover.isEmpty() && !albums.contains(s.albumKey())) { albums.insert(s.albumKey()); out << s.id; }
    return out;
}

QVariantList Library::duplicates() const
{
    QHash<QString, QStringList> groups;
    for (const Song &s : m_songs) {
        QString k = (primaryArtist(s.artist) + '|' + s.title).toLower();
        k.remove(QRegularExpression(QStringLiteral("\\s*[\\(\\[](official|audio|video|lyrics?|hd|hq|remaster(ed)?[^\\)\\]]*)[\\)\\]]"), QRegularExpression::CaseInsensitiveOption));
        groups[k.simplified()] << s.id;
    }
    QVariantList out;
    for (auto it = groups.begin(); it != groups.end(); ++it)
        if (it->size() > 1) out << QVariantMap{{"ids", *it}, {"title", song(it->first())->title}, {"artist", song(it->first())->shownArtist()}};
    return out;
}

// ---------------------------------------------------------------- listening history

void Library::recordPlay(const QString &id, double seconds)
{
    Song *s = songMut(id);
    if (!s) return;
    s->plays++;
    s->lastPlayed = now();
    m_history << QVariantMap{{"id", id}, {"t", s->lastPlayed}, {"s", int(seconds)}};
    emit songUpdated(id);
    saveSoon();
}

void Library::recordSkip(const QString &id)
{
    if (Song *s = songMut(id)) { s->skips++; saveSoon(); }
}

QVariantList Library::history(int limit) const
{
    QVariantList out;
    for (int i = m_history.size() - 1; i >= 0 && out.size() < limit; --i) {
        const QVariantMap h = m_history[i].toMap();
        const Song *s = song(h.value("id").toString());
        if (!s) continue;
        QVariantMap m = songMap(*s, coverPath(*s));
        m["playedAt"] = h.value("t");
        out << m;
    }
    return out;
}

QVariantMap Library::replay(int year, int month) const
{
    QHash<QString, int> songPlays;
    QHash<QString, double> songSecs;
    double secs = 0;
    for (const QVariant &v : m_history) {
        const QVariantMap h = v.toMap();
        const QDateTime t = QDateTime::fromSecsSinceEpoch(qint64(h.value("t").toDouble()));
        if (t.date().year() != year || (month > 0 && t.date().month() != month)) continue;
        const QString id = h.value("id").toString();
        songPlays[id]++;
        songSecs[id] += h.value("s").toDouble();
        secs += h.value("s").toDouble();
    }
    QStringList ids = songPlays.keys();
    std::sort(ids.begin(), ids.end(), [&](const QString &a, const QString &b) { return songPlays[a] > songPlays[b]; });
    QVariantList topSongs;
    QHash<QString, int> artistPlays;
    QHash<QString, QString> artistCover;
    for (const QString &id : ids) {
        const Song *s = song(id);
        if (!s) continue;
        artistPlays[s->artistKey()] += songPlays[id];
        if (!artistCover.contains(s->artistKey())) artistCover[s->artistKey()] = coverPath(*s);
        if (topSongs.size() < 25) { QVariantMap m = songMap(*s, coverPath(*s)); m["count"] = songPlays[id]; topSongs << m; }
    }
    QStringList artists = artistPlays.keys();
    std::sort(artists.begin(), artists.end(), [&](const QString &a, const QString &b) { return artistPlays[a] > artistPlays[b]; });
    QVariantList topArtists;
    for (const QString &a : artists.mid(0, 10)) topArtists << QVariantMap{{"name", a}, {"count", artistPlays[a]}, {"cover", artistCover[a]}};
    return {{"minutes", int(secs / 60)}, {"songs", ids.size()}, {"plays", std::accumulate(songPlays.begin(), songPlays.end(), 0)},
            {"topSongs", topSongs}, {"topArtists", topArtists}};
}

QVariantMap Library::stats() const
{
    double dur = 0; qint64 size = 0;
    for (const Song &s : m_songs) { dur += s.duration; size += s.size; }
    return {{"songs", m_songs.size()}, {"albums", m_albums.size()}, {"artists", m_artists.size()}, {"hours", dur / 3600.0}, {"bytes", double(size)}};
}
