// Looking things up online: album covers (iTunes, Deezer, MusicBrainz/Cover Art Archive), song info (iTunes, MusicBrainz),
// a picture for an artist (Deezer), and a cover address Discord can show.
#pragma once
#include <QObject>
#include <QJSValue>
#include <QNetworkAccessManager>
#include <QHash>
#include <functional>
#include <QTimer>

class Online : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString busyText READ busyText NOTIFY busyChanged)
public:
    /** where an artist's picture is kept (it may not exist yet) */
    static QString artistPictureFile(const QString &name);
    explicit Online(QObject *parent = nullptr);
    static Online *instance();

    Q_INVOKABLE void coverSearch(const QString &artist, const QString &album, const QJSValue &callback);   // [{url, thumb, title, artist, source}]
    Q_INVOKABLE void useCover(const QStringList &songIds, const QString &url, const QJSValue &done = QJSValue());
    Q_INVOKABLE void infoSearch(const QString &title, const QString &artist, const QJSValue &callback);    // [{title, artist, album, albumArtist, year, genre, track, cover}]
    Q_INVOKABLE void findMissingCovers();
    void findCoversFor(const QStringList &songIds);      // the same, quietly: for songs that just arrived (from a phone, a download)
    Q_INVOKABLE void findGenres();
    Q_INVOKABLE void artistPicture(const QString &name, const QJSValue &callback);                         // "https://…" or ""
    void coverUrl(const QString &artist, const QString &album, const QString &title, std::function<void(QString)> done);

    bool busy() const { return !m_busyText.isEmpty(); }
    QString busyText() const { return m_busyText; }

signals:
    void busyChanged();
    void message(const QString &text);

private:
    void getJson(const QUrl &url, std::function<void(const QByteArray &, bool ok)> done);
    void setBusy(const QString &t) { m_busyText = t; emit busyChanged(); }
    QNetworkAccessManager m_net;
    void fetchArtistPicture(const QString &name, const QJSValue &first);
    QHash<QString, QString> m_coverUrls, m_artistPics;
    QTimer *m_picTimer = nullptr;
    QList<QPair<QString, QJSValue>> m_picQueue;
    QHash<QString, QList<QJSValue>> m_picWaiters;
    QString m_busyText;
};
