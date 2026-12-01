// What's playing: the queue (with shuffle and repeat), play/pause/seek, the next song kept ready for gapless and
// crossfades, speed, the equalizer, the sleep timer, play counts, picking up where you left off, and the
// numbers the visualizer draws.
#pragma once
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QVariantMap>
#include <QElapsedTimer>

class AudioEngine;
class Library;

class Player : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantMap current READ current NOTIFY currentChanged)
    Q_PROPERTY(QString currentId READ currentId NOTIFY currentChanged)
    Q_PROPERTY(bool playing READ playing NOTIFY playingChanged)
    Q_PROPERTY(bool hasSong READ hasSong NOTIFY currentChanged)
    Q_PROPERTY(double position READ position NOTIFY positionChanged)
    Q_PROPERTY(double duration READ duration NOTIFY currentChanged)
    Q_PROPERTY(double volume READ volume WRITE setVolume NOTIFY volumeChanged)
    Q_PROPERTY(bool shuffle READ shuffle WRITE setShuffle NOTIFY modeChanged)
    Q_PROPERTY(int repeat READ repeat WRITE setRepeat NOTIFY modeChanged)          // 0 off, 1 all, 2 one
    Q_PROPERTY(double speed READ speed WRITE setSpeed NOTIFY speedChanged)
    Q_PROPERTY(QVariantList upNext READ upNext NOTIFY queueChanged)
    Q_PROPERTY(QVariantList history READ historyList NOTIFY queueChanged)
    Q_PROPERTY(int queueLength READ queueLength NOTIFY queueChanged)
    Q_PROPERTY(int queueIndex READ queueIndex NOTIFY queueChanged)
    Q_PROPERTY(QString context READ context NOTIFY queueChanged)               // "Playing from" text
    Q_PROPERTY(QList<qreal> spectrum READ spectrum NOTIFY spectrumChanged)
    Q_PROPERTY(bool spectrumActive READ spectrumActive WRITE setSpectrumActive NOTIFY spectrumActiveChanged)
    Q_PROPERTY(int sleepMinutesLeft READ sleepMinutesLeft NOTIFY sleepChanged)
    Q_PROPERTY(bool sleepAtEnd READ sleepAtEnd NOTIFY sleepChanged)
    Q_PROPERTY(QStringList outputDevices READ outputDevices NOTIFY outputsChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
public:
    explicit Player(Library *lib, QObject *parent = nullptr);
    ~Player() override;
    static Player *instance();

    QVariantMap current() const { return m_current; }
    QString currentId() const { return m_currentId; }
    bool playing() const { return m_playing; }
    bool hasSong() const { return !m_currentId.isEmpty(); }
    double position() const { return m_position; }
    double duration() const;
    double volume() const;
    void setVolume(double v);
    bool shuffle() const { return m_shuffle; }
    void setShuffle(bool on);
    int repeat() const { return m_repeat; }
    void setRepeat(int r);
    double speed() const;
    void setSpeed(double s);
    QVariantList upNext() const;
    QVariantList historyList() const;
    int queueLength() const { return m_queue.size(); }
    int queueIndex() const { return m_index; }
    QString context() const { return m_context; }
    QList<qreal> spectrum() const { return m_spectrum; }
    bool spectrumActive() const { return m_spectrumActive; }
    void setSpectrumActive(bool on);
    int sleepMinutesLeft() const;
    bool sleepAtEnd() const { return m_sleepAtEnd; }
    QStringList outputDevices() const;
    QString error() const { return m_error; }
    QStringList queue() const { return m_queue; }

    Q_INVOKABLE void playSongs(const QStringList &ids, int start = 0, const QString &context = QString(), bool shuffled = false);
    Q_INVOKABLE void playSong(const QString &id);
    Q_INVOKABLE void playNext(const QStringList &ids);
    Q_INVOKABLE void addToQueue(const QStringList &ids);
    Q_INVOKABLE void removeFromQueue(int upNextRow);
    Q_INVOKABLE void moveInQueue(int fromRow, int toRow);
    Q_INVOKABLE void jumpTo(int upNextRow);
    Q_INVOKABLE void clearUpNext();
    Q_INVOKABLE void toggle();
    Q_INVOKABLE void play();
    Q_INVOKABLE void pause();
    Q_INVOKABLE void stop();
    Q_INVOKABLE void next();
    Q_INVOKABLE void previous();
    Q_INVOKABLE void seek(double seconds);
    Q_INVOKABLE void seekBy(double seconds);
    Q_INVOKABLE void cycleRepeat();
    Q_INVOKABLE void sleepIn(int minutes);      // 0 cancels
    Q_INVOKABLE void sleepAfterSong();
    Q_INVOKABLE void setOutput(int index);      // -1 = system default
    Q_INVOKABLE void applyEq();
    Q_INVOKABLE QVariantList eqPresets() const;

signals:
    void currentChanged();
    void playingChanged();
    void positionChanged();
    void volumeChanged();
    void modeChanged();
    void speedChanged();
    void queueChanged();
    void spectrumChanged();
    void spectrumActiveChanged();
    void sleepChanged();
    void outputsChanged();
    void errorChanged();
    void seeked(double position);
    void songStarted(const QString &id);
    void toast(const QString &text);

private:
    void start(int index, double at = 0, bool autoplay = true);
    void setCurrent(const QString &id);
    void prepareNext();
    int nextIndex() const;
    void countListen();
    void tick();
    void saveState();
    void restoreState();
    void onAdvanced(const QString &id);
    void onFinished(const QString &id);

    Library *m_lib;
    AudioEngine *m_engine;
    QStringList m_queue, m_unshuffled;
    int m_index = -1;
    QString m_currentId, m_context;
    QVariantMap m_current;
    bool m_playing = false;
    double m_position = 0;
    bool m_shuffle = false;
    int m_repeat = 0;
    double m_listened = 0;
    bool m_counted = false;
    double m_lastTickPos = 0;
    QTimer m_tick, m_spectrumTimer, m_sleep, m_saveTimer;
    QElapsedTimer m_sleepClock;
    int m_sleepMinutes = 0;
    bool m_sleepAtEnd = false;
    bool m_spectrumActive = false;
    QList<qreal> m_spectrum;
    QString m_error;
    QStringList m_history;
};
