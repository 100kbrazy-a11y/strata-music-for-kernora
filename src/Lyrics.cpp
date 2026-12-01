#include "Lyrics.h"
#include "Library.h"
#include "Common.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QUrl>
#include <QUrlQuery>
#include <QSaveFile>
#include <algorithm>
#include <cmath>

static Lyrics *s_lyrics = nullptr;

Lyrics::Lyrics(QObject *parent) : QObject(parent)
{
    s_lyrics = this;
    QDir().mkpath(dir());
}

Lyrics *Lyrics::instance() { return s_lyrics; }

QString Lyrics::dir() const { return Library::instance()->dataDir() + QStringLiteral("/lyrics"); }

// ---------------------------------------------------------------- reading .lrc

static double stamp(const QString &s)
{
    // mm:ss.xx (also hh:mm:ss.xx)
    const QStringList p = s.split(':');
    if (p.size() == 2) return p[0].toDouble() * 60 + p[1].toDouble();
    if (p.size() == 3) return p[0].toDouble() * 3600 + p[1].toDouble() * 60 + p[2].toDouble();
    return -1;
}

static int syllables(const QString &word)
{
    QString w = word.toLower();
    w.remove(QRegularExpression(QStringLiteral("[^a-zà-ÿ']")));
    if (w.isEmpty()) return 1;
    int n = 0;
    bool prevVowel = false;
    for (QChar c : w) {
        const bool v = QStringLiteral("aeiouyàáâãäåèéêëìíîïòóôõöùúûüý").contains(c);
        if (v && !prevVowel) ++n;
        prevVowel = v;
    }
    if (w.endsWith('e') && !w.endsWith(QLatin1String("le")) && n > 1 && !w.endsWith(QStringLiteral("é"))) --n;
    return std::max(1, n);
}

QVector<LyricWord> Lyrics::spread(const QString &text, double from, double to)
{
    // no word timing in the file: each word gets a share of the line by its syllables, the last one held a little longer
    QVector<LyricWord> out;
    const QStringList words = text.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
    if (words.isEmpty() || to <= from) return out;
    double total = 0;
    QVector<double> w;
    for (const QString &x : words) { const double s = syllables(x) + 0.35; w << s; total += s; }
    w.last() += 0.6; total += 0.6;
    const double span = std::min(to - from, 0.42 * total + 0.4);   // nobody sings slower than this: the rest is a pause
    double t = from;
    for (int i = 0; i < words.size(); ++i) {
        const double d = span * w[i] / total;
        out << LyricWord{t, t + d, words[i]};
        t += d;
    }
    return out;
}

QVector<LyricLine> Lyrics::parse(const QString &lrc)
{
    static const QRegularExpression lineTag(QStringLiteral("^\\[(\\d+:\\d+(?:[.:]\\d+)?)\\]"));
    static const QRegularExpression wordTag(QStringLiteral("<(\\d+:\\d+(?:[.:]\\d+)?)>"));
    struct Raw { double t; QString body; };
    QVector<Raw> raws;
    double globalOffset = 0;
    for (QString line : lrc.split(QRegularExpression(QStringLiteral("\\r?\\n")))) {
        line = line.trimmed();
        if (line.startsWith(QLatin1String("[offset:"), Qt::CaseInsensitive)) { globalOffset = line.mid(8).chopped(1).toDouble() / 1000.0; continue; }
        QVector<double> stamps;
        QRegularExpressionMatch m;
        while ((m = lineTag.match(line)).hasMatch()) {
            QString s = m.captured(1);
            if (s.count(':') == 2 && s.length() <= 8) s.replace(s.lastIndexOf(':'), 1, '.');   // mm:ss:xx
            stamps << stamp(s);
            line = line.mid(m.capturedLength());
        }
        for (double t : stamps) if (t >= 0) raws << Raw{t - globalOffset, line};
    }
    std::stable_sort(raws.begin(), raws.end(), [](const Raw &a, const Raw &b) { return a.t < b.t; });
    QVector<LyricLine> out;
    for (int i = 0; i < raws.size(); ++i) {
        LyricLine l;
        l.t = raws[i].t;
        l.e = i + 1 < raws.size() ? raws[i + 1].t : raws[i].t + 6;
        const QString body = raws[i].body;
        if (wordTag.match(body).hasMatch()) {
            // enhanced LRC: <mm:ss.xx>word <mm:ss.xx>word
            l.timedWords = true;
            QRegularExpressionMatchIterator it = wordTag.globalMatch(body);
            QVector<QPair<double, int>> marks;
            while (it.hasNext()) { const auto mm = it.next(); marks << qMakePair(stamp(mm.captured(1)) - globalOffset, int(mm.capturedEnd())); }
            QStringList texts;
            for (int k = 0; k < marks.size(); ++k) {
                const int start = marks[k].second;
                const int stop = k + 1 < marks.size() ? int(body.lastIndexOf('<', marks[k + 1].second - 1)) : int(body.size());
                const QString w = body.mid(start, stop - start).trimmed();
                if (w.isEmpty()) continue;
                const double e = k + 1 < marks.size() ? marks[k + 1].first : l.e;
                l.words << LyricWord{marks[k].first, e, w};
                texts << w;
            }
            l.text = texts.join(' ');
        } else {
            l.text = body.trimmed();
        }
        out << l;
    }
    // empty lines are pauses: they end the line before
    QVector<LyricLine> kept;
    for (const LyricLine &l : out) {
        if (l.text.isEmpty()) { if (!kept.isEmpty()) kept.last().e = std::min(kept.last().e, l.t); continue; }
        kept << l;
    }
    for (LyricLine &l : kept) if (!l.timedWords) l.words = spread(l.text, l.t, l.e);
    return kept;
}

// ---------------------------------------------------------------- finding them

void Lyrics::apply(const QString &synced, const QString &plain, const QString &source, bool instrumental)
{
    m_source = source;
    m_plain = plain;
    m_lines.clear();
    m_linesVar.clear();
    if (instrumental) { m_status = QStringLiteral("instrumental"); emit changed(); return; }
    if (!synced.trimmed().isEmpty()) m_lines = parse(synced);
    if (!m_lines.isEmpty()) {
        m_status = QStringLiteral("synced");
        for (const LyricLine &l : m_lines) {
            QVariantList words;
            for (const LyricWord &w : l.words) words << QVariantMap{{"t", w.t}, {"e", w.e}, {"w", w.w}};
            m_linesVar << QVariantMap{{"t", l.t}, {"e", l.e}, {"text", l.text}, {"words", words}, {"timed", l.timedWords}};
        }
    } else if (!plain.trimmed().isEmpty()) {
        m_status = QStringLiteral("plain");
        if (m_plain.isEmpty()) m_plain = synced;
    } else m_status = QStringLiteral("none");
    emit changed();
}

void Lyrics::load(const QString &id, bool force)
{
    if (id == m_songId && !force && m_status != QLatin1String("idle")) return;
    m_songId = id;
    ++m_seq;
    // the saved nudge for this song
    {
        QFile f(dir() + QStringLiteral("/offsets.json"));
        double o = 0;
        if (f.open(QIODevice::ReadOnly)) o = QJsonDocument::fromJson(f.readAll()).object().value(id).toDouble();
        if (!qFuzzyCompare(o + 1, m_offset + 1)) { m_offset = o; emit offsetChanged(); }
    }
    m_status = QStringLiteral("loading");
    m_lines.clear(); m_linesVar.clear(); m_plain.clear();
    emit changed();
    const Song *s = Library::instance()->song(id);
    if (!s) { m_status = QStringLiteral("none"); emit changed(); return; }
    // 1) a choice saved for this song (imported, picked, fetched before or "no lyrics")
    QFile saved(dir() + '/' + id + QStringLiteral(".json"));
    if (saved.open(QIODevice::ReadOnly)) {
        const QJsonObject o = QJsonDocument::fromJson(saved.readAll()).object();
        if (o.value("none").toBool()) { apply({}, {}, QStringLiteral("none")); return; }
        apply(o.value("synced").toString(), o.value("plain").toString(), o.value("source").toString(), o.value("instrumental").toBool());
        if (m_status != QLatin1String("none")) return;
    }
    // 2) a .lrc next to the song
    const QFileInfo fi(s->path);
    for (const QString &ext : {QStringLiteral(".lrc"), QStringLiteral(".LRC")}) {
        QFile f(fi.absolutePath() + '/' + fi.completeBaseName() + ext);
        if (f.open(QIODevice::ReadOnly)) {
            const QString text = QString::fromUtf8(f.readAll());
            apply(text, text, QStringLiteral("file"));
            if (m_status != QLatin1String("none")) return;
        }
    }
    // 3) LRCLIB
    fetchOnline(id);
}

void Lyrics::fetchOnline(const QString &id)
{
    const Song *s = Library::instance()->song(id);
    if (!s) return;
    const int seq = m_seq;
    const QString title = s->title, artist = primaryArtist(s->artist), album = s->album;
    const double duration = s->duration;
    auto get = [this](const QUrl &url) { return m_net.get(Strata::request(url, 12000)); };
    QUrl u(QStringLiteral("https://lrclib.net/api/get"));
    QUrlQuery q;
    q.addQueryItem("track_name", title);
    q.addQueryItem("artist_name", artist);
    if (!album.isEmpty()) q.addQueryItem("album_name", album);
    q.addQueryItem("duration", QString::number(qRound(duration)));
    u.setQuery(q);
    QNetworkReply *r = get(u);
    connect(r, &QNetworkReply::finished, this, [=, this] {
        r->deleteLater();
        if (seq != m_seq) return;
        const int code = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QJsonObject o = QJsonDocument::fromJson(r->readAll()).object();
        auto done = [this, id](const QJsonObject &o, bool online) {
            if (!online) { m_status = QStringLiteral("offline"); emit changed(); return; }
            const bool inst = o.value("instrumental").toBool();
            const QString synced = o.value("syncedLyrics").toString(), plain = o.value("plainLyrics").toString();
            apply(synced, plain, QStringLiteral("LRCLIB"), inst);
            if (!synced.isEmpty() || !plain.isEmpty() || inst) saveChoice(id, synced, plain, QStringLiteral("LRCLIB"));
        };
        if (code == 200 && (!o.value("syncedLyrics").toString().isEmpty() || !o.value("plainLyrics").toString().isEmpty() || o.value("instrumental").toBool())) { done(o, true); return; }
        if (r->error() != QNetworkReply::NoError && code == 0) { done({}, false); return; }
        // not an exact match: search, and take the best synced one whose length is close
        QUrl su(QStringLiteral("https://lrclib.net/api/search"));
        QUrlQuery sq;
        sq.addQueryItem("q", title + ' ' + artist);
        su.setQuery(sq);
        QNetworkReply *r2 = get(su);
        connect(r2, &QNetworkReply::finished, this, [=, this] {
            r2->deleteLater();
            if (seq != m_seq) return;
            if (r2->error() != QNetworkReply::NoError) { done({}, r2->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() != 0); return; }
            const QJsonArray arr = QJsonDocument::fromJson(r2->readAll()).array();
            QJsonObject best;
            double bestScore = 1e9;
            for (const QJsonValue &v : arr) {
                const QJsonObject c = v.toObject();
                double score = std::abs(c.value("duration").toDouble() - duration);
                if (c.value("syncedLyrics").toString().isEmpty()) score += 20;
                if (score < bestScore) { bestScore = score; best = c; }
            }
            if (bestScore > 25) best = {};
            done(best, true);
        });
    });
}

void Lyrics::saveChoice(const QString &id, const QString &synced, const QString &plain, const QString &source)
{
    QSaveFile f(dir() + '/' + id + QStringLiteral(".json"));
    if (!f.open(QIODevice::WriteOnly)) return;
    f.write(QJsonDocument(QJsonObject{{"synced", synced}, {"plain", plain}, {"source", source}}).toJson(QJsonDocument::Compact));
    f.commit();
}

int Lyrics::indexAt(double position) const
{
    const double p = position + m_offset;
    int lo = 0, hi = int(m_lines.size()) - 1, ans = -1;
    while (lo <= hi) {
        const int mid = (lo + hi) / 2;
        if (m_lines[mid].t <= p) { ans = mid; lo = mid + 1; } else hi = mid - 1;
    }
    return ans;
}

QString Lyrics::currentText() const { return QString(); }

void Lyrics::setOffset(double v)
{
    v = std::round(v * 100) / 100;
    if (qFuzzyCompare(v + 1, m_offset + 1)) return;
    m_offset = v;
    emit offsetChanged();
    QFile f(dir() + QStringLiteral("/offsets.json"));
    QJsonObject o;
    if (f.open(QIODevice::ReadOnly)) { o = QJsonDocument::fromJson(f.readAll()).object(); f.close(); }
    if (std::abs(v) < 0.005) o.remove(m_songId); else o[m_songId] = v;
    QSaveFile out(f.fileName());
    if (out.open(QIODevice::WriteOnly)) { out.write(QJsonDocument(o).toJson(QJsonDocument::Compact)); out.commit(); }
}

void Lyrics::search(const QString &query, const QJSValue &callback)
{
    QUrl su(QStringLiteral("https://lrclib.net/api/search"));
    QUrlQuery sq;
    sq.addQueryItem("q", query);
    su.setQuery(sq);
    QNetworkReply *r = m_net.get(Strata::request(su));
    QJSValue cb = callback;
    connect(r, &QNetworkReply::finished, this, [r, cb]() mutable {
        r->deleteLater();
        QVariantList out;
        for (const QJsonValue &v : QJsonDocument::fromJson(r->readAll()).array()) {
            const QJsonObject c = v.toObject();
            const QString synced = c.value("syncedLyrics").toString(), plain = c.value("plainLyrics").toString();
            if (synced.isEmpty() && plain.isEmpty()) continue;
            QString preview = plain.isEmpty() ? synced : plain;
            preview = preview.section('\n', 0, 2).replace('\n', QStringLiteral(" / "));
            out << QVariantMap{{"title", c.value("trackName").toString()}, {"artist", c.value("artistName").toString()},
                               {"album", c.value("albumName").toString()}, {"duration", c.value("duration").toDouble()},
                               {"synced", synced}, {"plain", plain}, {"preview", preview}};
        }
        Strata::call(cb, out);
    });
}

void Lyrics::choose(const QVariantMap &c)
{
    const QString synced = c.value("synced").toString(), plain = c.value("plain").toString();
    saveChoice(m_songId, synced, plain, QStringLiteral("LRCLIB"));
    apply(synced, plain, QStringLiteral("LRCLIB"));
}

bool Lyrics::importFile(const QString &pathOrUrl)
{
    const QString path = pathOrUrl.startsWith(QLatin1String("file:")) ? QUrl(pathOrUrl).toLocalFile() : pathOrUrl;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return false;
    const QString text = QString::fromUtf8(f.readAll());
    saveChoice(m_songId, text, text, QStringLiteral("your file"));
    apply(text, text, QStringLiteral("your file"));
    return true;
}

void Lyrics::markNone()
{
    QSaveFile f(dir() + '/' + m_songId + QStringLiteral(".json"));
    if (f.open(QIODevice::WriteOnly)) { f.write(R"({"none":true})"); f.commit(); }
    apply({}, {}, QStringLiteral("none"));
}

void Lyrics::forget()
{
    QFile::remove(dir() + '/' + m_songId + QStringLiteral(".json"));
    load(m_songId, true);
}
