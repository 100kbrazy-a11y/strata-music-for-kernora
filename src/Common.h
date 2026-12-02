// Small helpers shared by the C++ parts.
#pragma once
#include <QJSEngine>
#include <QJSValue>
#include <QVariant>
#include <QNetworkRequest>
#include <QProcess>
#include <QUrl>

namespace Strata {
inline QJSEngine *&engine() { static QJSEngine *e = nullptr; return e; }

/// call a QML function given to C++ with one value (lists and maps become JS arrays and objects)
inline void call(const QJSValue &cb, const QVariant &v)
{
    QJSValue f = cb;
    if (!f.isCallable() || !engine()) return;
    f.call({engine()->toScriptValue(v)});
}

inline QNetworkRequest request(const QUrl &url, int timeoutMs = 15000)
{
    QNetworkRequest r(url);
    r.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Strata Music for Kernora/" STRATA_VERSION " (+https://github.com/100kbrazy-a11y/strata-music-for-kernora)"));
    r.setTransferTimeout(timeoutMs);
    r.setAttribute(QNetworkRequest::Http2AllowedAttribute, false);   // some networks stall HTTP/2: plain HTTP/1.1 connects everywhere
    r.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    return r;
}

/** Runs a command as root. No password: through pkexec (the system's own prompt). With one: through sudo, which reads it from stdin. */
inline QProcess *startAsRoot(QObject *parent, const QString &prog, const QStringList &args, const QString &password)
{
    auto *p = new QProcess(parent);
    if (password.isEmpty()) { p->start(QStringLiteral("pkexec"), QStringList{prog} + args); }
    else {
        p->start(QStringLiteral("sudo"), QStringList{QStringLiteral("-S"), QStringLiteral("-k"), QStringLiteral("-p"), QString(), prog} + args);
        p->write(password.toUtf8() + '\n');
        p->closeWriteChannel();
    }
    return p;
}
/** true when pkexec couldn't even show a password prompt (no polkit agent running, or no pkexec), so the app should ask itself */
inline bool needsOwnPrompt(int code, const QString &err, QProcess::ProcessError started)
{
    return started == QProcess::FailedToStart || code == 127 || err.contains(QLatin1String("authentication agent"), Qt::CaseInsensitive) || err.contains(QLatin1String("polkit"), Qt::CaseInsensitive);
}
inline bool wrongPassword(const QString &err) { return err.contains(QLatin1String("try again"), Qt::CaseInsensitive) || err.contains(QLatin1String("incorrect password"), Qt::CaseInsensitive) || err.contains(QLatin1String("Authentication failure"), Qt::CaseInsensitive); }
}
