// Strata talking to the rest of the desktop: Discord's Rich Presence (the Discord app's local socket, no sign-in),
// MPRIS (media keys, Plasma's media controls and the lock screen), and song-change notifications.
#pragma once
#include <QObject>
#include <QLocalSocket>
#include <QTimer>
#include <QDBusAbstractAdaptor>
#include <QDBusObjectPath>
#include <QVariantMap>
#include <QStringList>

class Player;

class Discord : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool connected READ connected NOTIFY connectedChanged)
public:
    explicit Discord(Player *player, QObject *parent = nullptr);
    bool connected() const { return m_ready; }
signals:
    void connectedChanged();
private:
    void tryConnect();
    void send(int op, const QJsonObject &o);
    void onData();
    void update();
    Player *m_player;
    QLocalSocket m_sock;
    QByteArray m_buf;
    bool m_ready = false;
    QTimer m_retry, m_debounce;
    QString m_coverUrl, m_coverFor;
    QString m_lastSent;
};

// ---------------------------------------------------------------- MPRIS

class MprisRoot : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2")
    Q_PROPERTY(bool CanQuit READ canQuit)
    Q_PROPERTY(bool CanRaise READ canRaise)
    Q_PROPERTY(bool HasTrackList READ hasTrackList)
    Q_PROPERTY(QString Identity READ identity)
    Q_PROPERTY(QString DesktopEntry READ desktopEntry)
    Q_PROPERTY(QStringList SupportedUriSchemes READ schemes)
    Q_PROPERTY(QStringList SupportedMimeTypes READ mimes)
public:
    explicit MprisRoot(QObject *parent) : QDBusAbstractAdaptor(parent) {}
    bool canQuit() const { return true; }
    bool canRaise() const { return true; }
    bool hasTrackList() const { return false; }
    QString identity() const { return QStringLiteral("Strata Music"); }
    QString desktopEntry() const { return QStringLiteral("strata-music"); }
    QStringList schemes() const { return {QStringLiteral("file")}; }
    QStringList mimes() const { return {"audio/mpeg", "audio/flac", "audio/ogg", "audio/opus", "audio/mp4", "audio/x-wav", "audio/webm", "audio/aac"}; }
public slots:
    void Raise();
    void Quit();
signals:
    void raiseRequested();
};

class MprisPlayer : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2.Player")
    Q_PROPERTY(QString PlaybackStatus READ status)
    Q_PROPERTY(QString LoopStatus READ loop WRITE setLoop)
    Q_PROPERTY(double Rate READ rate WRITE setRate)
    Q_PROPERTY(bool Shuffle READ shuffle WRITE setShuffle)
    Q_PROPERTY(QVariantMap Metadata READ metadata)
    Q_PROPERTY(double Volume READ volume WRITE setVolume)
    Q_PROPERTY(qlonglong Position READ position)
    Q_PROPERTY(double MinimumRate READ minRate)
    Q_PROPERTY(double MaximumRate READ maxRate)
    Q_PROPERTY(bool CanGoNext READ yes)
    Q_PROPERTY(bool CanGoPrevious READ yes)
    Q_PROPERTY(bool CanPlay READ yes)
    Q_PROPERTY(bool CanPause READ yes)
    Q_PROPERTY(bool CanSeek READ yes)
    Q_PROPERTY(bool CanControl READ yes)
public:
    MprisPlayer(QObject *parent, Player *player);
    QString status() const;
    QString loop() const;
    void setLoop(const QString &v);
    double rate() const;
    void setRate(double r);
    bool shuffle() const;
    void setShuffle(bool on);
    QVariantMap metadata() const;
    double volume() const;
    void setVolume(double v);
    qlonglong position() const;
    double minRate() const { return 0.5; }
    double maxRate() const { return 2.0; }
    bool yes() const { return true; }
public slots:
    void Next();
    void Previous();
    void Pause();
    void PlayPause();
    void Stop();
    void Play();
    void Seek(qlonglong offset);
    void SetPosition(const QDBusObjectPath &track, qlonglong position);
    void OpenUri(const QString &uri);
signals:
    void Seeked(qlonglong position);
private:
    void changed(const QStringList &props);
    Player *m_player;
};

class Mpris : public QObject {
    Q_OBJECT
public:
    explicit Mpris(Player *player, QObject *parent = nullptr);
signals:
    void raiseRequested();
private:
    MprisRoot *m_root;
};

/// "Now playing" desktop notifications (only while the window isn't in front)
class Notifier : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool windowActive MEMBER m_active)
public:
    explicit Notifier(Player *player, QObject *parent = nullptr);
    Q_INVOKABLE void notify(const QString &title, const QString &body, const QString &icon = QString());
private:
    Player *m_player;
    bool m_active = true;
    uint m_lastId = 0;
};
