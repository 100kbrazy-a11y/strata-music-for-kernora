// Strata Sphere: your phone and your computer as one. The Android app pairs by scanning a QR code, then it can
// play music on the computer like Spotify Connect (play, pause, skip, seek, volume, pick songs), hand a song over in
// either direction, download songs from the computer and send its own songs here.
//
// The computer runs a tiny HTTP server on the local network (port 8737). Every request but pairing carries the key
// the phone got when it paired; phones can be forgotten in Settings. It also says "I'm here" on UDP 8738 every few
// seconds, so a phone finds the computer again when its address changes.
#pragma once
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

signals:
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
    struct Waiter { QPointer<QTcpSocket> sock; int rev; qint64 deadline; };
    QList<Waiter> m_waiters;
    QTimer m_waitTimer;
    QVariantList m_phones;
    QHash<QString, qint64> m_seen;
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
