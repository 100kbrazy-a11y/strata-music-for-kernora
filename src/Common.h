// Small helpers shared by the C++ parts.
#pragma once
#include <QJSEngine>
#include <QJSValue>
#include <QVariant>
#include <QNetworkRequest>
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
    r.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    return r;
}
}
