// The sound engine: two songs at a time (the one playing and the next one, ready for gapless playback and crossfades),
// a 10-band equalizer, speed with or without pitch (SoundTouch), smooth volume, and the samples the visualizer reads.
// It writes 48 kHz stereo float to Qt Multimedia's output from its own thread, so the interface never makes it stutter.
#pragma once
#include <QObject>
#include <QMutex>
#include <QThread>
#include <QString>
#include <QStringList>
#include <QPointer>
#include <atomic>
#include <memory>
#include <array>
#include <vector>

#include "Decoder.h"

namespace soundtouch { class SoundTouch; }
class QAudioSink;
class QIODevice;

class OutputWorker;

class AudioEngine : public QObject {
    Q_OBJECT
public:
    explicit AudioEngine(QObject *parent = nullptr);
    ~AudioEngine() override;

    static constexpr int Bands = 10;
    static const std::array<double, Bands> BandHz;

    // all of these are safe to call from the interface thread
    bool load(const QString &id, const QString &path, double startAt, QString *error = nullptr);
    void setNext(const QString &id, const QString &path);   // "" clears it
    void clear();
    void setPlaying(bool on);
    bool playing() const { return m_playing.load(); }
    void seek(double seconds);
    void setVolume(double v);          // 0..1
    void setSpeed(double speed, bool pitchFollows);
    void setCrossfade(double seconds);
    void setEq(bool on, const std::array<double, Bands> &gainsDb, double preampDb);
    void setOutputDevice(const QByteArray &id);   // "" = the system default
    QStringList outputDeviceNames() const;
    QList<QByteArray> outputDeviceIds() const;

    double position() const;
    double duration() const;
    QString currentId() const;
    QString nextId() const;
    /// `n` bar heights 0..1 from the sound being played right now
    void spectrum(float *out, int n);

    /// called by the output thread: fill `frames` stereo frames
    void render(float *out, int frames);

signals:
    void advanced(const QString &newId);         // the next song took over (gapless or after a crossfade)
    void finished(const QString &id);            // the song ended and there was nothing after it
    void failed(const QString &id, const QString &message);
    void outputChanged();

private:
    struct Track {
        std::unique_ptr<Decoder> dec;
        QString id;
        qint64 framesOut = 0;   // frames handed out so far (start offset included)
        qint64 total = 0;       // length in frames (0 = unknown)
        bool ended = false;
    };
    int pull(Track &t, float *out, int frames);
    void mixBlock(float *out, int frames);
    void applyEq(float *buf, int frames);
    void designEq();
    void promoteNext();

    mutable QMutex m_lock;
    std::unique_ptr<Track> m_cur, m_next;
    std::atomic<bool> m_playing{false};
    double m_volume = 1.0, m_volumeNow = 1.0;
    double m_speed = 1.0;
    bool m_pitchFollows = true;
    double m_crossfade = 0;
    bool m_fading = false;
    qint64 m_fadeLen = 0, m_fadePos = 0;
    float m_pauseGain = 0.f;

    // equalizer: one peaking filter per band and channel
    bool m_eqOn = false;
    std::array<double, Bands> m_gains{};
    double m_preamp = 0;
    struct Biquad { double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0; double z1[2] = {0, 0}, z2[2] = {0, 0}; };
    std::array<Biquad, Bands> m_eq;
    bool m_eqDirty = true;

    std::unique_ptr<soundtouch::SoundTouch> m_st;
    bool m_stActive = false;
    std::vector<float> m_mix, m_mixB;

    // the last few thousand samples played, for the visualizer
    static constexpr int Ring = 4096;
    std::array<float, Ring> m_ring{};
    std::atomic<int> m_ringPos{0};
    std::atomic<qint64> m_latencyFrames{0};
    std::vector<float> m_smooth;

    QThread m_thread;
    OutputWorker *m_worker = nullptr;
    friend class OutputWorker;
};

/// lives on the engine's thread: owns the audio sink and keeps it fed
class OutputWorker : public QObject {
    Q_OBJECT
public:
    explicit OutputWorker(AudioEngine *engine) : m_engine(engine) {}
    ~OutputWorker() override;
    qint64 bufferedFrames() const;
public slots:
    void start(const QByteArray &deviceId);
    void stop();
    void setActive(bool on);
private:
    AudioEngine *m_engine;
    QAudioSink *m_sink = nullptr;
    QIODevice *m_dev = nullptr;
    QByteArray m_device;
};
