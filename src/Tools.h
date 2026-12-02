// Exporting songs (Opus, M4A/AAC, FLAC, WAV, MP3) and music packs (the Android/WebView .zip format), and updates
// from this repository's GitHub releases (a .deb for this computer, installed with the system's permission prompt).
#pragma once
#include <QObject>
#include <QNetworkAccessManager>
#include <QVariantList>
#include <QJSValue>

class Tools : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString busyText READ busyText NOTIFY busyChanged)
public:
    explicit Tools(QObject *parent = nullptr);
    QString busyText() const { return m_busy; }
    Q_INVOKABLE void exportSongs(const QStringList &ids, const QString &format, const QString &folder = QString());
    Q_INVOKABLE void exportPack(const QStringList &ids, const QString &title, bool asPlaylist);
    Q_INVOKABLE void importPack(const QString &pathOrUrl);
    Q_INVOKABLE void openFolder(const QString &path);
    Q_INVOKABLE void showInFiles(const QString &path);
    Q_INVOKABLE QString formatBytes(double bytes) const;
    Q_INVOKABLE QString formatTime(double seconds) const;
    Q_INVOKABLE QString formatLong(double seconds) const;   // "2 hr 13 min"
    Q_INVOKABLE void copyText(const QString &text);
signals:
    void busyChanged();
    void message(const QString &text);
private:
    void setBusy(const QString &t) { m_busy = t; emit busyChanged(); }
    QString m_busy;
};

class Updater : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString version READ version CONSTANT)
    Q_PROPERTY(QString versionName READ versionName CONSTANT)
    Q_PROPERTY(QVariantList releases READ releases CONSTANT)     // what each version added (bundled release.json)
    Q_PROPERTY(QString state READ state NOTIFY changed)          // idle, checking, latest, available, downloading, installing, password (the app needs to ask for it), installed, failed
    Q_PROPERTY(QString latest READ latest NOTIFY changed)
    Q_PROPERTY(QString latestName READ latestName NOTIFY changed)
    Q_PROPERTY(QString latestNotes READ latestNotes NOTIFY changed)
    Q_PROPERTY(double progress READ progress NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
public:
    explicit Updater(QObject *parent = nullptr);
    QString version() const;
    QString versionName() const;
    QVariantList releases() const { return m_releases; }
    QString state() const { return m_state; }
    QString latest() const { return m_latest; }
    QString latestName() const { return m_latestName; }
    QString latestNotes() const { return m_notes; }
    double progress() const { return m_progress; }
    QString error() const { return m_error; }
    Q_INVOKABLE void check(bool silent = false);
    Q_INVOKABLE void install();
    Q_INVOKABLE void installWithPassword(const QString &password);
    Q_INVOKABLE void cancelPassword();
    Q_INVOKABLE void restart();
    static bool newer(const QString &a, const QString &b);
signals:
    void changed();
private:
    void set(const QString &s) { m_state = s; emit changed(); }
    void download();
    void runInstall(const QString &password);
    QString m_file;
    QNetworkAccessManager m_net;
    QVariantList m_releases;
    QString m_state = QStringLiteral("idle"), m_latest, m_latestName, m_notes, m_asset, m_error;
    double m_progress = 0;
};
