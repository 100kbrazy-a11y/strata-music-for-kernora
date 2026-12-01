// Lyrics for the playing song: your own .lrc (one you imported, or one next to the song file), then LRCLIB, cached.
// Lines with word timing (<mm:ss.xx> tags), or words spread over each line when the file only times lines.
#pragma once
#include <QObject>
#include <QVariantList>
#include <QNetworkAccessManager>
#include <QJSValue>
#include <QHash>

struct LyricWord { double t = 0, e = 0; QString w; };
struct LyricLine { double t = 0, e = 0; QString text; QVector<LyricWord> words; bool timedWords = false; };

class Lyrics : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString songId READ songId NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)        // idle, loading, synced, plain, none, instrumental, offline
    Q_PROPERTY(QVariantList lines READ lines NOTIFY changed)      // [{t, e, text, words:[{t,e,w}]}]
    Q_PROPERTY(QString plain READ plain NOTIFY changed)
    Q_PROPERTY(QString source READ source NOTIFY changed)
    Q_PROPERTY(double offset READ offset WRITE setOffset NOTIFY offsetChanged)
public:
    explicit Lyrics(QObject *parent = nullptr);
    static Lyrics *instance();

    QString songId() const { return m_songId; }
    QString status() const { return m_status; }
    QVariantList lines() const { return m_linesVar; }
    QString plain() const { return m_plain; }
    QString source() const { return m_source; }
    double offset() const { return m_offset; }
    void setOffset(double v);

    Q_INVOKABLE void load(const QString &songId, bool force = false);
    Q_INVOKABLE int indexAt(double position) const;   // which line is being sung (offset included); -1 before the first
    Q_INVOKABLE void nudge(double seconds) { setOffset(m_offset + seconds); }
    Q_INVOKABLE void search(const QString &query, const QJSValue &callback);   // for "Wrong lyrics?"
    Q_INVOKABLE void choose(const QVariantMap &candidate);
    Q_INVOKABLE bool importFile(const QString &pathOrUrl);
    Q_INVOKABLE void markNone();
    Q_INVOKABLE void forget();                         // drop the saved choice and look again
    Q_INVOKABLE QString currentText() const;

    static QVector<LyricLine> parse(const QString &lrc);
    static QVector<LyricWord> spread(const QString &text, double from, double to);

signals:
    void changed();
    void offsetChanged();

private:
    void apply(const QString &synced, const QString &plain, const QString &source, bool instrumental = false);
    void fetchOnline(const QString &id);
    QString dir() const;
    void saveChoice(const QString &id, const QString &synced, const QString &plain, const QString &source);

    QNetworkAccessManager m_net;
    QString m_songId, m_status = QStringLiteral("idle"), m_plain, m_source;
    QVector<LyricLine> m_lines;
    QVariantList m_linesVar;
    double m_offset = 0;
    int m_seq = 0;
};
