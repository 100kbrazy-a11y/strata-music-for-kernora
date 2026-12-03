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
    return QStandardPaths::findExecutable(QStringLiteral("yt-dlp"));   // the system's (pacman -S yt-dlp, apt install yt-dlp)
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
    QNetworkRequest rq = Strata::request(QUrl(url), 30 * 60 * 1000);   // big files on slow connections get time
    rq.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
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
    const bool haveDlp = QFileInfo(dir() + QStringLiteral("/yt-dlp")).isExecutable(), haveDeno = !deno().isEmpty();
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
            // without Deno yt-dlp still works for many songs (or with Node), so a failed download isn't the end
            if (!e.isEmpty()) { emit status(QStringLiteral("Couldn't download Deno (") + e + QStringLiteral("), carrying on without it")); finish(QString()); return; }
            // unzip with whichever tool this system has
            QStringList tries;
            if (!QStandardPaths::findExecutable(QStringLiteral("bsdtar")).isEmpty()) tries << QStringLiteral("bsdtar\t-xf\t") + zip + QStringLiteral("\t-C\t") + dir();
            if (!QStandardPaths::findExecutable(QStringLiteral("unzip")).isEmpty()) tries << QStringLiteral("unzip\t-o\t") + zip + QStringLiteral("\t-d\t") + dir();
            if (!QStandardPaths::findExecutable(QStringLiteral("python3")).isEmpty()) tries << QStringLiteral("python3\t-m\tzipfile\t-e\t") + zip + QStringLiteral("\t") + dir();
            auto next = std::make_shared<std::function<void()>>();
            *next = [this, zip, finish, tries, next]() mutable {
                const QString d = dir() + QStringLiteral("/deno");
                if (QFileInfo::exists(d) || tries.isEmpty()) {
                    QFile::remove(zip);
                    QFile::setPermissions(d, QFile::permissions(d) | QFileDevice::ExeOwner | QFileDevice::ExeUser);
                    if (!QFileInfo(d).isExecutable()) emit status(QStringLiteral("Couldn't unpack Deno, carrying on without it"));
                    finish(QString());
                    *next = nullptr;
                    return;
                }
                const QStringList a = tries.takeFirst().split('\t');
                auto *p = new QProcess(this);
                connect(p, &QProcess::finished, this, [p, next] { p->deleteLater(); if (*next) (*next)(); });
                connect(p, &QProcess::errorOccurred, this, [p, next](QProcess::ProcessError e) { if (e == QProcess::FailedToStart) { p->deleteLater(); if (*next) (*next)(); } });
                p->start(a.first(), a.mid(1));
            };
            (*next)();
        });
    };
    if (haveDlp) { getDeno(); return; }
    emit status(QStringLiteral("Getting yt-dlp…"));
    const QString to = dir() + QStringLiteral("/yt-dlp");
    fetch(QStringLiteral("https://github.com/yt-dlp/yt-dlp/releases/latest/download/") + (arm() ? "yt-dlp_linux_aarch64" : "yt-dlp_linux"), to, [this, to, getDeno, finish](const QString &e) {
        if (!e.isEmpty()) {
            // the system's own yt-dlp will do if this computer has one
            if (!QStandardPaths::findExecutable(QStringLiteral("yt-dlp")).isEmpty()) { emit status(QStringLiteral("Using the system's yt-dlp")); getDeno(); return; }
            finish(QStringLiteral("Couldn't download yt-dlp: ") + e + QStringLiteral(". Installing it from your package manager (yt-dlp) also works"));
            return;
        }
        QFile::setPermissions(to, QFile::permissions(to) | QFileDevice::ExeOwner | QFileDevice::ExeUser);
        getDeno();
    });
}

void YtDlp::maybeUpdate()
{
    if (!QFileInfo(dir() + QStringLiteral("/yt-dlp")).isExecutable()) return;   // (the system's copy is updated by its package manager)
    // yt-dlp ships fixes for YouTube often: check for a new one every 3 days, in the background
    const QString stamp = dir() + QStringLiteral("/.updated");
    const QFileInfo fi(stamp);
    if (fi.exists() && fi.lastModified().secsTo(QDateTime::currentDateTime()) < 3 * 86400) return;
    QFile f(stamp); if (f.open(QIODevice::WriteOnly)) f.write("1");
    auto *p = new QProcess(this);
    connect(p, &QProcess::finished, p, &QObject::deleteLater);
    p->start(binary(), {QStringLiteral("-U")});
}
