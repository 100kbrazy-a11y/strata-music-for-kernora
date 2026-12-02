#include "Tools.h"
#include "Common.h"
#include "Library.h"
#include "Decoder.h"

#include <QCoreApplication>
#include <QClipboard>
#include <QDesktopServices>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QSysInfo>
#include <QTemporaryDir>
#include <QUrl>
#include <QDBusInterface>
#include <QDBusMessage>
#include <memory>

static QString safeName(QString s, const QString &fallback)
{
    s.replace(QRegularExpression(QStringLiteral("[/\\\\:*?\"<>|\\x00-\\x1f]")), QStringLiteral("_"));
    s = s.trimmed().left(90);
    return s.isEmpty() ? fallback : s;
}

static QString downloadsDir()
{
    QString d = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    if (d.isEmpty()) d = QDir::homePath();
    return d;
}

Tools::Tools(QObject *parent) : QObject(parent) {}

QString Tools::formatBytes(double b) const
{
    if (b < 1024) return QString::number(qint64(b)) + QStringLiteral(" B");
    if (b < 1024 * 1024) return QString::number(b / 1024, 'f', 0) + QStringLiteral(" KB");
    if (b < 1024.0 * 1024 * 1024) return QString::number(b / 1024 / 1024, 'f', 1) + QStringLiteral(" MB");
    return QString::number(b / 1024 / 1024 / 1024, 'f', 2) + QStringLiteral(" GB");
}

QString Tools::formatTime(double s) const
{
    if (!(s >= 0)) s = 0;
    const int t = int(s);
    if (t >= 3600) return QStringLiteral("%1:%2:%3").arg(t / 3600).arg((t / 60) % 60, 2, 10, QLatin1Char('0')).arg(t % 60, 2, 10, QLatin1Char('0'));
    return QStringLiteral("%1:%2").arg(t / 60).arg(t % 60, 2, 10, QLatin1Char('0'));
}

QString Tools::formatLong(double s) const
{
    const int m = int(s / 60 + 0.5);
    if (m < 60) return QStringLiteral("%1 min").arg(m);
    return QStringLiteral("%1 hr %2 min").arg(m / 60).arg(m % 60);
}

void Tools::copyText(const QString &text) { QGuiApplication::clipboard()->setText(text); }
void Tools::openFolder(const QString &path) { QDesktopServices::openUrl(QUrl::fromLocalFile(path)); }

void Tools::showInFiles(const QString &path)
{
    // the file manager's "show this file" (Kernora Files, Dolphin, Nautilus all answer this)
    QDBusInterface fm(QStringLiteral("org.freedesktop.FileManager1"), QStringLiteral("/org/freedesktop/FileManager1"), QStringLiteral("org.freedesktop.FileManager1"));
    if (fm.isValid()) {
        const QDBusMessage r = fm.call(QStringLiteral("ShowItems"), QStringList{QUrl::fromLocalFile(path).toString()}, QString());
        if (r.type() != QDBusMessage::ErrorMessage) return;
    }
    QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(path).absolutePath()));
}

void Tools::exportSongs(const QStringList &ids, const QString &format, const QString &folder)
{
    const QString dir = folder.isEmpty() ? downloadsDir() : (folder.startsWith(QLatin1String("file:")) ? QUrl(folder).toLocalFile() : folder);
    QDir().mkpath(dir);
    auto left = std::make_shared<int>(int(ids.size()));
    auto okCount = std::make_shared<int>(0);
    auto last = std::make_shared<QString>();
    setBusy(QStringLiteral("Exporting %1…").arg(ids.size() == 1 ? QStringLiteral("1 song") : QStringLiteral("%1 songs").arg(ids.size())));
    for (const QString &id : ids) {
        const Song *s = Library::instance()->song(id);
        if (!s) { --*left; continue; }
        const QString ext = format == QLatin1String("m4a") ? QStringLiteral("m4a") : format;
        const QString out = dir + '/' + safeName(s->shownArtist() + QStringLiteral(" - ") + s->title, QStringLiteral("Song")) + '.' + ext;
        QStringList args = {"-hide_banner", "-loglevel", "error", "-y", "-i", s->path};
        const QString cover = Library::instance()->coverPath(*s);
        const bool withCover = !cover.isEmpty() && (format == QLatin1String("mp3") || format == QLatin1String("m4a") || format == QLatin1String("flac"));
        if (withCover) args << "-i" << cover;
        args << "-map" << "0:a:0";
        if (withCover) args << "-map" << "1:v:0" << "-c:v" << (format == QLatin1String("m4a") ? "mjpeg" : "copy") << "-disposition:v:0" << "attached_pic";
        if (format == QLatin1String("opus")) args << "-c:a" << "libopus" << "-b:a" << "160k";
        else if (format == QLatin1String("m4a")) args << "-c:a" << "aac" << "-b:a" << "256k";
        else if (format == QLatin1String("flac")) args << "-c:a" << "flac";
        else if (format == QLatin1String("wav")) args << "-c:a" << "pcm_s16le";
        else if (format == QLatin1String("mp3")) args << "-c:a" << "libmp3lame" << "-q:a" << "0" << "-id3v2_version" << "3";
        args << "-metadata" << "title=" + s->title << "-metadata" << "artist=" + s->artist << "-metadata" << "album=" + s->album
             << "-metadata" << "album_artist=" + s->albumArtist << "-metadata" << "date=" + s->year << "-metadata" << "genre=" + s->genre;
        if (s->track) args << "-metadata" << "track=" + QString::number(s->track);
        args << out;
        auto *p = new QProcess(this);
        connect(p, &QProcess::finished, this, [this, p, left, okCount, last, out](int code) {
            p->deleteLater();
            if (code == 0) { ++*okCount; *last = out; }
            if (--*left > 0) return;
            setBusy({});
            if (*okCount == 0) emit message(QStringLiteral("Couldn't export (is ffmpeg installed?)"));
            else emit message(*okCount == 1 ? QStringLiteral("Saved to %1").arg(QFileInfo(*last).fileName()) : QStringLiteral("Exported %1 songs to Downloads").arg(*okCount));
        });
        connect(p, &QProcess::errorOccurred, this, [this, p](QProcess::ProcessError e) {
            if (e == QProcess::FailedToStart) { setBusy({}); emit message(QStringLiteral("Exporting needs ffmpeg: sudo apt install ffmpeg")); p->deleteLater(); }
        });
        p->start(QStringLiteral("ffmpeg"), args);
    }
}

void Tools::exportPack(const QStringList &ids, const QString &title, bool asPlaylist)
{
    // the same .zip as Android: musicpack.json, Music/Artist/Album/NN Title.ext and cover.jpg in each album folder
    auto tmp = std::make_shared<QTemporaryDir>();
    if (!tmp->isValid()) return;
    setBusy(QStringLiteral("Making the music pack…"));
    QJsonArray songs;
    QSet<QString> names, coverDone;
    for (const QString &id : ids) {
        const Song *s = Library::instance()->song(id);
        if (!s || !QFile::exists(s->path)) continue;
        const QString artist = safeName(s->albumArtist.isEmpty() ? primaryArtist(s->artist) : s->albumArtist, QStringLiteral("Unknown Artist"));
        const QString album = safeName(s->album, QStringLiteral("Unknown Album"));
        QString ext = QFileInfo(s->path).suffix().toLower();
        QString base = (s->track ? QStringLiteral("%1 ").arg(s->track, 2, 10, QLatin1Char('0')) : QString()) + safeName(s->title, QStringLiteral("Song"));
        QString rel = artist + '/' + album + '/' + base + '.' + ext;
        for (int n = 2; names.contains(rel.toLower()); ++n) rel = artist + '/' + album + '/' + base + QStringLiteral(" (%1).").arg(n) + ext;
        names.insert(rel.toLower());
        const QString dest = tmp->path() + QStringLiteral("/Music/") + rel;
        QDir().mkpath(QFileInfo(dest).absolutePath());
        QFile::link(s->path, dest);
        const QString folder = QFileInfo(dest).absolutePath();
        const QString cover = Library::instance()->coverPath(*s);
        if (!cover.isEmpty() && !coverDone.contains(folder)) { coverDone.insert(folder); QFile::link(cover, folder + QStringLiteral("/cover.jpg")); }
        QJsonObject o{{"title", s->title}, {"file", rel}, {"duration", std::round(s->duration * 100) / 100}};
        if (!s->artist.isEmpty()) o["artist"] = s->artist;
        if (!s->album.isEmpty()) o["album"] = s->album;
        if (!s->albumArtist.isEmpty()) o["albumartist"] = s->albumArtist;
        if (s->track) o["track"] = s->track;
        if (s->disc) o["disc"] = s->disc;
        if (!s->year.isEmpty()) o["year"] = s->year;
        if (!s->genre.isEmpty()) o["genre"] = s->genre;
        songs.append(o);
    }
    if (songs.isEmpty()) { setBusy({}); emit message(QStringLiteral("There's nothing to share")); return; }
    QJsonObject man{{"format", "auraos-musicpack"}, {"version", 1}, {"title", title}, {"created", QDateTime::currentDateTime().toString(Qt::ISODate)},
                    {"made_with", "Strata Music for Kernora"}, {"playlist", asPlaylist ? QJsonValue(title) : QJsonValue()}, {"songs", songs}};
    QFile mf(tmp->path() + QStringLiteral("/musicpack.json"));
    if (mf.open(QIODevice::WriteOnly)) { mf.write(QJsonDocument(man).toJson()); mf.close(); }
    QFile rd(tmp->path() + QStringLiteral("/README.txt"));
    if (rd.open(QIODevice::WriteOnly)) { rd.write((title + QStringLiteral(" — a music pack made with Strata Music.\n\nTo add it: open Strata Music and drop it on the window, or Add Music → Music Pack.\nOr just unzip it: the songs are in the Music folder, sorted by artist and album.\n")).toUtf8()); rd.close(); }
    const QString out = downloadsDir() + '/' + safeName(title, QStringLiteral("Music")) + QStringLiteral("-musicpack.zip");
    QFile::remove(out);
    auto *p = new QProcess(this);
    p->setWorkingDirectory(tmp->path());
    connect(p, &QProcess::finished, this, [this, p, tmp, out](int code) {
        p->deleteLater();
        setBusy({});
        if (code == 0) { emit message(QStringLiteral("Saved %1 to Downloads").arg(QFileInfo(out).fileName())); showInFiles(out); }
        else emit message(QStringLiteral("Couldn't make the pack (bsdtar is in the libarchive-tools package)"));
    });
    p->start(QStringLiteral("bsdtar"), {"-L", "--format", "zip", "-cf", out, "musicpack.json", "README.txt", "Music"});
}

void Tools::importPack(const QString &pathOrUrl)
{
    const QString path = pathOrUrl.startsWith(QLatin1String("file:")) ? QUrl(pathOrUrl).toLocalFile() : pathOrUrl;
    Library *lib = Library::instance();
    const QString dest = lib->downloadDir() + QStringLiteral("/Packs/") + safeName(QFileInfo(path).completeBaseName().remove(QStringLiteral("-musicpack")), QStringLiteral("Pack"));
    QDir().mkpath(dest);
    setBusy(QStringLiteral("Adding the music pack…"));
    auto *p = new QProcess(this);
    connect(p, &QProcess::finished, this, [this, p, dest, lib](int code) {
        p->deleteLater();
        setBusy({});
        if (code != 0) { emit message(QStringLiteral("Couldn't open that music pack")); return; }
        // the pack's playlist, made from the songs as they'll be added (song ids come from their paths)
        QFile mf(dest + QStringLiteral("/musicpack.json"));
        if (mf.open(QIODevice::ReadOnly)) {
            const QJsonObject man = QJsonDocument::fromJson(mf.readAll()).object();
            const QString pl = man.value("playlist").toString();
            if (!pl.isEmpty()) {
                QStringList ids;
                for (const QJsonValue &v : man.value("songs").toArray()) {
                    const QString file = QDir::cleanPath(dest + QStringLiteral("/Music/") + v.toObject().value("file").toString());
                    ids << QString::fromLatin1(QCryptographicHash::hash(file.toUtf8(), QCryptographicHash::Sha1).toHex().left(16));
                }
                lib->createPlaylist(pl, ids);
            }
        }
        lib->addFolder(lib->downloadDir());
        lib->rescan();
        emit message(QStringLiteral("Music pack added"));
    });
    p->start(QStringLiteral("bsdtar"), {"-xf", path, "-C", dest});
}

// ---------------------------------------------------------------- updates

static const char *kRepo = "100kbrazy-a11y/strata-music-for-kernora";

Updater::Updater(QObject *parent) : QObject(parent)
{
    QFile f(QStringLiteral(":/release.json"));
    if (f.open(QIODevice::ReadOnly)) m_releases = QJsonDocument::fromJson(f.readAll()).object().value("releases").toArray().toVariantList();
}

QString Updater::version() const { return QStringLiteral(STRATA_VERSION); }
QString Updater::versionName() const { return m_releases.isEmpty() ? QString() : m_releases.first().toMap().value("name").toString(); }

bool Updater::newer(const QString &a, const QString &b)
{
    const QStringList x = a.split('.'), y = b.split('.');
    for (int i = 0; i < std::max(x.size(), y.size()); ++i) {
        const int p = i < x.size() ? x[i].toInt() : 0, q = i < y.size() ? y[i].toInt() : 0;
        if (p != q) return p > q;
    }
    return false;
}

static bool onArch() { return QFile::exists(QStringLiteral("/usr/bin/pacman")) && !QFile::exists(QStringLiteral("/usr/bin/apt-get")); }
static QString debArch()
{
    const QString a = QSysInfo::currentCpuArchitecture();
    if (a == QLatin1String("x86_64")) return QStringLiteral("amd64");
    if (a == QLatin1String("arm64") || a == QLatin1String("aarch64")) return QStringLiteral("arm64");
    return a;
}

void Updater::check(bool silent)
{
    if (m_state == QLatin1String("checking") || m_state == QLatin1String("downloading") || m_state == QLatin1String("installing")) return;
    set(QStringLiteral("checking"));
    QNetworkRequest req = Strata::request(QUrl(QStringLiteral("https://api.github.com/repos/%1/releases?per_page=40").arg(QLatin1String(kRepo))));
    req.setRawHeader("Accept", "application/vnd.github+json");
    QNetworkReply *r = m_net.get(req);
    connect(r, &QNetworkReply::finished, this, [this, r, silent] {
        r->deleteLater();
        if (r->error() != QNetworkReply::NoError) { m_error = QStringLiteral("Couldn't reach GitHub: ") + r->errorString(); set(silent ? QStringLiteral("idle") : QStringLiteral("failed")); return; }
        QString best, bestName, bestNotes, bestAsset;
        for (const QJsonValue &v : QJsonDocument::fromJson(r->readAll()).array()) {
            const QJsonObject o = v.toObject();
            const QString tag = o.value("tag_name").toString();
            if (!tag.startsWith(QLatin1String("linux-v")) || o.value("draft").toBool()) continue;
            const QString ver = tag.mid(7);
            if (!best.isEmpty() && !newer(ver, best)) continue;
            QString asset;
            for (const QJsonValue &a : o.value("assets").toArray()) {
                const QString n = a.toObject().value("name").toString();
                if (onArch() ? n.endsWith(QStringLiteral("-x86_64.pkg.tar.zst")) : n.endsWith('_' + debArch() + QStringLiteral(".deb"))) asset = a.toObject().value("browser_download_url").toString();
            }
            if (asset.isEmpty()) continue;
            best = ver; bestAsset = asset;
            bestName = o.value("name").toString().section(QStringLiteral(" — "), 1);
            bestNotes = o.value("body").toString();
        }
        if (!best.isEmpty() && newer(best, version())) {
            m_latest = best; m_latestName = bestName; m_notes = bestNotes; m_asset = bestAsset;
            set(QStringLiteral("available"));
        } else set(silent ? QStringLiteral("idle") : QStringLiteral("latest"));
    });
}

void Updater::install() { download(); }

void Updater::download()
{
    if (m_asset.isEmpty()) return;
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + QStringLiteral("/strata-music");
    QDir().mkpath(dir);
    m_file = dir + '/' + QUrl(m_asset).fileName();
    m_progress = 0;
    set(QStringLiteral("downloading"));
    QNetworkReply *r = m_net.get(Strata::request(QUrl(m_asset), 600000));
    connect(r, &QNetworkReply::downloadProgress, this, [this](qint64 a, qint64 b) { if (b > 0) { m_progress = double(a) / b; emit changed(); } });
    connect(r, &QNetworkReply::finished, this, [this, r] {
        r->deleteLater();
        if (r->error() != QNetworkReply::NoError) { m_error = QStringLiteral("The download stopped: ") + r->errorString(); set(QStringLiteral("failed")); return; }
        QFile f(m_file);
        if (!f.open(QIODevice::WriteOnly)) { m_error = QStringLiteral("Couldn't save the update"); set(QStringLiteral("failed")); return; }
        f.write(r->readAll());
        f.close();
        runInstall(QString());
    });
}

/** the system asks for your password (polkit); if there's no prompt to show, the app asks itself ("password" state) and uses sudo */
void Updater::runInstall(const QString &password)
{
    set(QStringLiteral("installing"));
    const bool arch = onArch();
    const QString prog = arch ? QStringLiteral("pacman") : QStringLiteral("apt-get");
    const QStringList args = arch ? QStringList{QStringLiteral("-U"), QStringLiteral("--noconfirm"), m_file}
                                  : QStringList{QStringLiteral("install"), QStringLiteral("-y"), QStringLiteral("--allow-downgrades"), m_file};
    QProcess *p = Strata::startAsRoot(this, prog, args, password);
    auto started = std::make_shared<QProcess::ProcessError>(QProcess::UnknownError);
    connect(p, &QProcess::errorOccurred, this, [started](QProcess::ProcessError e) { if (e == QProcess::FailedToStart) *started = e; });
    connect(p, &QProcess::finished, this, [this, p, started, password](int code) {
        const QString err = QString::fromUtf8(p->readAllStandardError()).trimmed();
        p->deleteLater();
        if (code == 0) { set(QStringLiteral("installed")); return; }
        if (password.isEmpty() && Strata::needsOwnPrompt(code, err, *started)) { m_error = QString(); set(QStringLiteral("password")); return; }
        if (!password.isEmpty() && Strata::wrongPassword(err)) { m_error = QStringLiteral("That password didn't work"); set(QStringLiteral("password")); return; }
        m_error = code == 126 ? QStringLiteral("Installing was cancelled") : (err.isEmpty() ? QStringLiteral("Installing didn't finish") : err.section('\n', -1));
        set(QStringLiteral("failed"));
    });
}

void Updater::installWithPassword(const QString &password) { runInstall(password); }
void Updater::cancelPassword() { m_error = QStringLiteral("Installing was cancelled"); set(QStringLiteral("failed")); }

void Updater::restart()
{
    QProcess::startDetached(QStringLiteral("/usr/bin/strata-music"), {QStringLiteral("--restarted")});
    QCoreApplication::quit();
}
