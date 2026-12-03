// Strata Sphere: your phone and your computer as one. The Android app pairs by scanning a QR code, then it can
// play music on the computer like Spotify Connect (play, pause, skip, seek, volume, pick songs), hand a song over in
// either direction, download songs from the computer and send its own songs here.
//
// The computer runs a tiny HTTP server on the local network (port 8737). Every request but pairing carries the key
// the phone got when it paired; phones can be forgotten in Settings. It also says "I'm here" on UDP 8738 every few
// seconds, so a phone finds the computer again when its address changes.
#pragma once
#include <QSet>
#include <QHash>
#include <QObject>
#include <QTcpServer>
#include <QUdpSocket>
#include <QTimer>
#include <QPointer>
#include <QVariantList>
#include <QQuickPaintedItem>

class QTcpSocket;
class QFile;
class Player;
class Library;

class Sphere : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY changed)
    Q_PROPERTY(bool listening READ listening NOTIFY changed)
    Q_PROPERTY(QString pairLink READ pairLink NOTIFY pairChanged)       // what the QR code holds
    Q_PROPERTY(QString pairCode READ pairCode NOTIFY pairChanged)       // the same, short, to type by hand
    Q_PROPERTY(QString address READ address NOTIFY changed)
    Q_PROPERTY(QString computerName READ computerName CONSTANT)
    Q_PROPERTY(QVariantList phones READ phones NOTIFY phonesChanged)    // [{key, name, added, seen, online}]
    Q_PROPERTY(QString activePhone READ activePhone NOTIFY phonesChanged)
public:
    Sphere(Player *player, Library *library, QObject *parent = nullptr);
    static Sphere *instance();

    bool enabled() const;
    void setEnabled(bool on);
    bool listening() const { return m_server.isListening(); }
    QString pairLink() const;
    QString pairCode() const { return m_code; }
    QString address() const;
    QString computerName() const;
    QVariantList phones() const;
    QString activePhone() const;

    Q_INVOKABLE void newCode();
    Q_INVOKABLE void openFirewall();
    Q_INVOKABLE void openFirewallWithPassword(const QString &password);
    Q_INVOKABLE void forget(const QString &key);

    // ---- what a paired phone told this computer (it reports while Strata is open on it), and things to ask it to do
    /** {title, artist, album, playing, pos, dur, at, cover (file url or "")}: what's playing on that phone */
    Q_INVOKABLE QVariantMap phoneNow(const QString &key) const;
    /** that phone's songs: [{id, title, artist, album, dur, here (this computer has it too)}] */
    Q_INVOKABLE QVariantList phoneSongs(const QString &key) const;
    Q_INVOKABLE int phoneMissingHere(const QString &key) const;     // phone songs this computer doesn't have
    Q_INVOKABLE int phoneMissingThere(const QString &key) const;    // computer songs that phone doesn't have
    Q_INVOKABLE void phoneControl(const QString &key, const QString &what);       // play, pause, toggle, next, previous
    Q_INVOKABLE void playPhoneHere(const QString &key);
    Q_INVOKABLE void playOnPhone(const QString &key, const QStringList &ids, bool shuffle = false);   // these play on that phone                           // the phone's song carries on here
    Q_INVOKABLE void getFromPhone(const QString &key, const QStringList &phoneIds = {});  // empty: everything this computer lacks
    Q_INVOKABLE void sendToPhone(const QString &key, const QStringList &ids = {});        // empty: everything that phone lacks

signals:
    void phoneReport(const QString &key);
    void passwordNeeded(const QString &error);
    void changed();
    void pairChanged();
    void phonesChanged();
    void paired(const QString &phone);
    void message(const QString &text);

private:
    void runFirewall(const QString &password);
    struct Conn;
    void start();
    void stop();
    void onConnection();
    void onData(QTcpSocket *s);
    void handle(QTcpSocket *s, Conn *c);
    void reply(QTcpSocket *s, int code, const QByteArray &body, const QByteArray &type = "application/json", const QList<QPair<QByteArray, QByteArray>> &headers = {});
    void replyJson(QTcpSocket *s, const QVariant &v, int code = 200);
    void sendFile(QTcpSocket *s, const QString &path, const QByteArray &range, const QByteArray &type);
    QString authorise(Conn *c);
    QVariantMap state() const;
    QVariantMap library() const;
    void command(const QVariantMap &m);
    void bump();
    void flushWaiters();
    void finishUpload(QTcpSocket *s, Conn *c);
    void announce();
    QStringList addresses() const;
    void savePhones();

    Player *m_player;
    Library *m_library;
    QTcpServer m_server;
    QUdpSocket m_udp;
    QTimer m_announce, m_bumpTimer, m_codeTimer;
    QString m_code;
    QString m_id;
    int m_rev = 1;
    struct Waiter { QPointer<QTcpSocket> sock; int rev; qint64 deadline; QString key; };
    QList<Waiter> m_waiters;
    QTimer m_waitTimer;
    QVariantList m_phones;
    QHash<QString, qint64> m_seen;
    QHash<QString, QVariantMap> m_now;        // per phone: what it's playing
    QHash<QString, QVariantList> m_songs;     // per phone: its songs
    QHash<QString, QVariantList> m_jobs;      // per phone: what it's been asked to do and hasn't done yet
    void queueJob(const QString &key, QVariantMap job);
    QVariantMap stateFor(const QString &key) const;
    QSet<QString> songKeysHere() const;
    QHash<QTcpSocket *, Conn *> m_conns;
    int m_badTries = 0;
    qint64 m_lockedUntil = 0;
};

/// a QR code drawn the Material You way: round dots, finder eyes as soft squircles and a cookie with a note in the middle
class QrItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(QString text READ text WRITE setText NOTIFY changed)
    Q_PROPERTY(QColor color READ color WRITE setColor NOTIFY changed)          // the dots
    Q_PROPERTY(QColor eyeColor READ eyeColor WRITE setEyeColor NOTIFY changed) // the three corner eyes
    Q_PROPERTY(QColor badgeColor READ badgeColor WRITE setBadgeColor NOTIFY changed)
    Q_PROPERTY(QColor badgeInk READ badgeInk WRITE setBadgeInk NOTIFY changed)
    Q_PROPERTY(qreal reveal READ reveal WRITE setReveal NOTIFY changed)        // 0..1: the dots pop in from the centre
public:
    explicit QrItem(QQuickItem *parent = nullptr);
    void paint(QPainter *p) override;
    QString text() const { return m_text; }
    void setText(const QString &t);
    QColor color() const { return m_color; }
    void setColor(const QColor &c) { m_color = c; emit changed(); update(); }
    QColor eyeColor() const { return m_eye; }
    void setEyeColor(const QColor &c) { m_eye = c; emit changed(); update(); }
    QColor badgeColor() const { return m_badge; }
    void setBadgeColor(const QColor &c) { m_badge = c; emit changed(); update(); }
    QColor badgeInk() const { return m_badgeInk; }
    void setBadgeInk(const QColor &c) { m_badgeInk = c; emit changed(); update(); }
    qreal reveal() const { return m_reveal; }
    void setReveal(qreal r) { m_reveal = r; emit changed(); update(); }
signals:
    void changed();
private:
    QString m_text;
    QVector<QVector<bool>> m_grid;
    QColor m_color = Qt::black, m_eye = Qt::black, m_badge = Qt::white, m_badgeInk = Qt::black;
    qreal m_reveal = 1;
};
