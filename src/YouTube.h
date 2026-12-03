// YouTube Music: search, albums, playlists, artists, radio and downloads. Like the Mac and Android apps, the YouTube part
// runs in a tiny hidden browser page (QtWebEngine, loaded as youtube.com so its proof-of-origin check passes) that only
// exists while a search or download needs it and closes itself 20 s after the last one. Everything else is native:
// the page's network requests, the download itself, tagging and adding to the library.
#pragma once
#include <QObject>
#include <QJSValue>
#include <QNetworkAccessManager>
#include <QTimer>
#include <QHash>
#include <QVariantList>
#include <QPointer>
#include <functional>

class QWebEnginePage;
class QWebEngineProfile;
class QWebChannel;

class EngineBridge : public QObject {
    Q_OBJECT
public:
    explicit EngineBridge(QObject *parent) : QObject(parent) {}
public slots:
    void post(const QString &json) { emit message(json); }
signals:
    void message(const QString &json);
};

class YouTube : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool open READ isOpen NOTIFY openChanged)
    Q_PROPERTY(QVariantList downloads READ downloads NOTIFY downloadsChanged)
    Q_PROPERTY(int activeDownloads READ activeDownloads NOTIFY downloadsChanged)
    Q_PROPERTY(QStringList log READ log NOTIFY logChanged)
    Q_PROPERTY(bool available READ available CONSTANT)
public:
    explicit YouTube(QObject *parent = nullptr);
    ~YouTube() override;
    static YouTube *instance();

    bool isOpen() const { return m_page != nullptr; }
    bool available() const;
    QVariantList downloads() const;
    int activeDownloads() const;
    QStringList log() const { return m_log; }

    // results come back through the callback: (result, error)
    Q_INVOKABLE void search(const QString &query, const QString &type, const QJSValue &callback);
    Q_INVOKABLE void tracks(const QString &kind, const QString &id, const QString &artist, const QJSValue &callback);
    Q_INVOKABLE void link(const QString &url, const QJSValue &callback);
    Q_INVOKABLE void artist(const QString &id, const QJSValue &callback);
    Q_INVOKABLE void radio(const QString &videoIdOrQuery, const QJSValue &callback);
    Q_INVOKABLE void download(const QVariantList &tracks);         // [{id,title,artist,album,albumartist,year,track,thumb}]
    Q_INVOKABLE void downloadArtist(const QString &id);            // every album and single
    Q_INVOKABLE void retry(const QString &id);
    Q_INVOKABLE void cancel(const QString &id);
    Q_INVOKABLE void clearFinished();
    Q_INVOKABLE QString libraryIdFor(const QString &ytId) const;  // the song in the library made from this video, if any
    Q_INVOKABLE void playNow(const QVariantMap &track);           // download if needed, then play
    Q_INVOKABLE void ping(const QString &url, const QJSValue &callback);   // a plain request through the page bridge (diagnostics)
    Q_INVOKABLE void test(const QJSValue &callback);              // Settings › "Test YouTube"
    Q_INVOKABLE void reset();

signals:
    void openChanged();
    void downloadsChanged();
    void logChanged();
    void message(const QString &text);
    void downloaded(const QString &ytId, const QString &songId);

private:
    using Done = std::function<void(const QVariant &result, const QString &error)>;
    void run(const QString &fn, const QVariant &arg, int timeoutMs, Done done);
    void ensureOpen(std::function<void(QString)> ready);
    void tearDown(const QString &why);
    void onMessage(const QString &json);
    void pageFetch(int id, const QString &url, const QString &method, const QJsonObject &headers, const QString &body);
    void addLog(const QString &line);
    void pump();
    void startJob(const QString &id);
    void fetchAudio(const QString &id, const QVariantMap &info, int attempt);
    void finishJob(const QString &id, const QString &tmp, const QVariantMap &info);
    void failJob(const QString &id, const QString &why);
    void hold();
    void release();

    QWebEngineProfile *m_profile = nullptr;
    QWebEnginePage *m_page = nullptr;
    QWebChannel *m_channel = nullptr;
    EngineBridge *m_bridge = nullptr;
    bool m_ready = false;
    QList<std::function<void(QString)>> m_readyWaiters;
    QHash<int, Done> m_calls;
    int m_seq = 1;
    int m_users = 0;
    int m_failStreak = 0;
    QTimer m_closer, m_startTimeout;
    QNetworkAccessManager m_net;
    QStringList m_log;

    struct Job {
        QString id, title, artist, album, albumArtist, year, genre, thumb, state = QStringLiteral("waiting"), error, songId, dlpError;
        int track = 0;
        double progress = 0;
        bool playWhenDone = false;
        QPointer<QObject> reply;
    };
    QList<Job> m_jobs;
    Job *job(const QString &id);
    void startJobDlp(const QString &id, int browser = -1, int plan = 0);
    void searchCore(const QString &query, const QString &type, std::function<void(const QVariant &, const QString &)> give);
    void dlpJson(const QStringList &extra, std::function<void(const QVariant &, const QString &)> done);
    void startJobEngine(const QString &id);
};
