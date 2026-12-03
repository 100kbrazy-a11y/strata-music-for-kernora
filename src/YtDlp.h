// yt-dlp, the downloader the open-source world keeps working against YouTube's changes, plus Deno (the JavaScript runtime
// yt-dlp now needs to solve YouTube's player challenges). Strata keeps its own up-to-date copies in
// ~/.local/share/strata-music/bin, fetched from their GitHub releases the first time a song is downloaded and refreshed
// every few days, so downloads keep working without waiting for a distribution package.
#pragma once
#include <QObject>
#include <QNetworkAccessManager>
#include <functional>
#include <memory>

class YtDlp : public QObject {
    Q_OBJECT
public:
    static YtDlp *instance();
    QString binary() const;      // path to yt-dlp ("" if none yet)
    QString deno() const;        // path to deno ("" if none)
    /** makes sure both are there (downloading them if needed); done("") on success, done(error) otherwise */
    void ensure(std::function<void(QString)> done);
    QStringList baseArgs() const;
signals:
    void status(const QString &line);
private:
    explicit YtDlp(QObject *parent = nullptr);
    QString dir() const;
    void fetch(const QString &url, const QString &to, std::function<void(QString)> done);
    void maybeUpdate();
    QNetworkAccessManager m_net;
    QList<std::function<void(QString)>> m_waiting;
    bool m_busy = false;
};
