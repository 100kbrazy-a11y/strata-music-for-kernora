#include "YtDlp.h"
#include "Common.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QDateTime>
#include <QNetworkReply>
#include <QProcess>
#include <QStandardPaths>
#include <QSysInfo>

YtDlp *YtDlp::instance() { static YtDlp *s = new YtDlp; return s; }
YtDlp::YtDlp(QObject *parent) : QObject(parent) {}

QString YtDlp::dir() const { return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/strata-music/bin"); }

static bool arm() { const QString a = QSysInfo::currentCpuArchitecture(); return a == QLatin1String("arm64") || a == QLatin1String("aarch64"); }

QString YtDlp::binary() const
{
    const QString mine = dir() + QStringLiteral("/yt-dlp");
    if (QFileInfo(mine).isExecutable()) return mine;
    return QString();
}

QString YtDlp::deno() const
{
    const QString mine = dir() + QStringLiteral("/deno");
    if (QFileInfo(mine).isExecutable()) return mine;
    const QString sys = QStandardPaths::findExecutable(QStringLiteral("deno"));
    return sys;
}

QStringList YtDlp::baseArgs() const
{
    QStringList a{QStringLiteral("--no-config"), QStringLiteral("--no-playlist"), QStringLiteral("--no-warnings")};
    const QString d = deno();
    if (!d.isEmpty()) a << QStringLiteral("--js-runtimes") << QStringLiteral("deno:") + d;
    else if (!QStandardPaths::findExecutable(QStringLiteral("node")).isEmpty()) a << QStringLiteral("--js-runtimes") << QStringLiteral("node");
    return a;
}

void YtDlp::fetch(const QString &url, const QString &to, std::function<void(QString)> done)
{
    QNetworkRequest rq = Strata::request(QUrl(url), 300000);
    QNetworkReply *r = m_net.get(rq);
    connect(r, &QNetworkReply::finished, this, [r, to, done] {
        r->deleteLater();
        if (r->error() != QNetworkReply::NoError) { done(r->errorString()); return; }
        QFile f(to + QStringLiteral(".part"));
        if (!f.open(QIODevice::WriteOnly)) { done(QStringLiteral("Couldn't save ") + to); return; }
        f.write(r->readAll()); f.close();
        QFile::remove(to);
        if (!QFile::rename(to + QStringLiteral(".part"), to)) { done(QStringLiteral("Couldn't save ") + to); return; }
        done(QString());
    });
}

void YtDlp::ensure(std::function<void(QString)> done)
{
    const bool haveDlp = !binary().isEmpty(), haveDeno = !deno().isEmpty();
    if (haveDlp && haveDeno) { maybeUpdate(); done(QString()); return; }
    m_waiting << done;
    if (m_busy) return;
    m_busy = true;
    QDir().mkpath(dir());
    auto finish = [this](const QString &err) {
        m_busy = false;
        const auto w = m_waiting; m_waiting.clear();
        for (const auto &f : w) f(err);
    };
    auto getDeno = [this, finish, haveDeno]() {
        if (haveDeno) { finish(QString()); return; }
        emit status(QStringLiteral("Getting Deno (YouTube needs it to decode its player)…"));
        const QString zip = dir() + QStringLiteral("/deno.zip");
        const QString url = QStringLiteral("https://github.com/denoland/deno/releases/latest/download/deno-%1-unknown-linux-gnu.zip").arg(arm() ? "aarch64" : "x86_64");
        fetch(url, zip, [this, zip, finish](const QString &e) {
            if (!e.isEmpty()) { finish(QStringLiteral("Couldn't download Deno: ") + e); return; }
            auto *p = new QProcess(this);
            connect(p, &QProcess::finished, this, [this, p, zip, finish](int code) {
                p->deleteLater(); QFile::remove(zip);
                const QString d = dir() + QStringLiteral("/deno");
                QFile::setPermissions(d, QFile::permissions(d) | QFileDevice::ExeOwner | QFileDevice::ExeUser);
                finish(code == 0 && QFileInfo(d).isExecutable() ? QString() : QStringLiteral("Couldn't unpack Deno"));
            });
            p->start(QStringLiteral("bsdtar"), {QStringLiteral("-xf"), zip, QStringLiteral("-C"), dir()});
        });
    };
    if (haveDlp) { getDeno(); return; }
    emit status(QStringLiteral("Getting yt-dlp…"));
    const QString to = dir() + QStringLiteral("/yt-dlp");
    fetch(QStringLiteral("https://github.com/yt-dlp/yt-dlp/releases/latest/download/") + (arm() ? "yt-dlp_linux_aarch64" : "yt-dlp_linux"), to, [to, getDeno, finish](const QString &e) {
        if (!e.isEmpty()) { finish(QStringLiteral("Couldn't download yt-dlp: ") + e); return; }
        QFile::setPermissions(to, QFile::permissions(to) | QFileDevice::ExeOwner | QFileDevice::ExeUser);
        getDeno();
    });
}

void YtDlp::maybeUpdate()
{
    // yt-dlp ships fixes for YouTube often: check for a new one every 3 days, in the background
    const QString stamp = dir() + QStringLiteral("/.updated");
    const QFileInfo fi(stamp);
    if (fi.exists() && fi.lastModified().secsTo(QDateTime::currentDateTime()) < 3 * 86400) return;
    QFile f(stamp); if (f.open(QIODevice::WriteOnly)) f.write("1");
    auto *p = new QProcess(this);
    connect(p, &QProcess::finished, p, &QObject::deleteLater);
    p->start(binary(), {QStringLiteral("-U")});
}
