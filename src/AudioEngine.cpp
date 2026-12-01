#include "AudioEngine.h"

#include <QAudioSink>
#include <QAudioFormat>
#include <QAudioDevice>
#include <QMediaDevices>
#include <QIODevice>
#include <QMetaObject>
#include <QTimer>
#include <QDebug>

#include <soundtouch/SoundTouch.h>

#include <cmath>
#include <complex>
#include <cstring>
#include <algorithm>

const std::array<double, AudioEngine::Bands> AudioEngine::BandHz = {32, 64, 125, 250, 500, 1000, 2000, 4000, 8000, 16000};

namespace {

/// what the sink pulls from: every read asks the engine for fresh samples
class MixDevice : public QIODevice {
public:
    MixDevice(AudioEngine *e, std::function<void()> beforeRead) : m_engine(e), m_before(std::move(beforeRead)) {}
    bool isSequential() const override { return true; }
    qint64 bytesAvailable() const override { return 1 << 16; }
protected:
    qint64 readData(char *data, qint64 maxlen) override
    {
        const int frames = int(maxlen / (sizeof(float) * Decoder::Channels));
        if (frames <= 0) return 0;
        if (m_before) m_before();
        m_engine->render(reinterpret_cast<float *>(data), frames);
        return qint64(frames) * sizeof(float) * Decoder::Channels;
    }
    qint64 writeData(const char *, qint64) override { return -1; }
private:
    AudioEngine *m_engine;
    std::function<void()> m_before;
};

inline float softClip(float x)
{
    // transparent below 0.9, rounds off the peaks above so a boosted EQ never crackles
    const float a = std::fabs(x);
    if (a <= 0.9f) return x;
    const float over = a - 0.9f;
    const float y = 0.9f + 0.1f * std::tanh(over / 0.1f);
    return x < 0 ? -y : y;
}

}

// ---------------------------------------------------------------- output thread

OutputWorker::~OutputWorker() { stop(); }

void OutputWorker::start(const QByteArray &deviceId)
{
    stop();
    m_device = deviceId;
    QAudioDevice dev = QMediaDevices::defaultAudioOutput();
    if (!deviceId.isEmpty()) {
        for (const QAudioDevice &d : QMediaDevices::audioOutputs())
            if (d.id() == deviceId) { dev = d; break; }
    }
    QAudioFormat fmt;
    fmt.setSampleRate(Decoder::Rate);
    fmt.setChannelCount(Decoder::Channels);
    fmt.setSampleFormat(QAudioFormat::Float);
    m_sink = new QAudioSink(dev, fmt, this);
    m_sink->setBufferSize(qsizetype(Decoder::Rate * 0.12) * sizeof(float) * Decoder::Channels);
    QAudioSink *sink = m_sink;
    AudioEngine *eng = m_engine;
    m_dev = new MixDevice(m_engine, [sink, eng]() {
        const qint64 buffered = std::max<qint64>(0, sink->bufferSize() - sink->bytesFree()) / qint64(sizeof(float) * Decoder::Channels);
        eng->m_latencyFrames.store(buffered);
    });
    m_dev->setParent(this);
    m_dev->open(QIODevice::ReadOnly);
    m_sink->start(m_dev);
    if (m_sink->error() != QAudio::NoError) qWarning() << "audio output error" << m_sink->error();
}

void OutputWorker::stop()
{
    if (m_sink) { m_sink->stop(); delete m_sink; m_sink = nullptr; }
    if (m_dev) { m_dev->close(); delete m_dev; m_dev = nullptr; }
}

void OutputWorker::setActive(bool on)
{
    if (!m_sink) { if (on) start(m_device); return; }
    if (on && m_sink->state() == QAudio::SuspendedState) m_sink->resume();
    else if (!on && m_sink->state() != QAudio::SuspendedState) m_sink->suspend();
}

qint64 OutputWorker::bufferedFrames() const { return m_engine->m_latencyFrames.load(); }

// ---------------------------------------------------------------- engine

AudioEngine::AudioEngine(QObject *parent) : QObject(parent)
{
    m_st = std::make_unique<soundtouch::SoundTouch>();
    m_st->setSampleRate(Decoder::Rate);
    m_st->setChannels(Decoder::Channels);
    m_st->setSetting(SETTING_USE_QUICKSEEK, 0);
    m_st->setSetting(SETTING_USE_AA_FILTER, 1);

    m_worker = new OutputWorker(this);
    m_worker->moveToThread(&m_thread);
    connect(&m_thread, &QThread::finished, m_worker, &QObject::deleteLater);
    m_thread.setObjectName(QStringLiteral("strata-audio"));
    m_thread.start(QThread::TimeCriticalPriority);
    QMetaObject::invokeMethod(m_worker, "start", Qt::QueuedConnection, Q_ARG(QByteArray, QByteArray()));

    // a pause longer than a few seconds lets the sound card rest; a new default output (headphones…) is picked up
    auto *rest = new QTimer(this);
    rest->setInterval(4000);
    rest->setSingleShot(true);
    connect(rest, &QTimer::timeout, this, [this] { if (!m_playing) QMetaObject::invokeMethod(m_worker, "setActive", Qt::QueuedConnection, Q_ARG(bool, false)); });
    setProperty("_rest", QVariant::fromValue<QObject *>(rest));
    auto *devices = new QMediaDevices(this);
    connect(devices, &QMediaDevices::audioOutputsChanged, this, [this] {
        QMetaObject::invokeMethod(m_worker, "start", Qt::QueuedConnection, Q_ARG(QByteArray, property("_device").toByteArray()));
        emit outputChanged();
    });
}

AudioEngine::~AudioEngine()
{
    QMetaObject::invokeMethod(m_worker, "stop", Qt::BlockingQueuedConnection);
    m_thread.quit();
    m_thread.wait();
}

bool AudioEngine::load(const QString &id, const QString &path, double startAt, QString *error)
{
    auto t = std::make_unique<Track>();
    t->dec = std::make_unique<Decoder>();
    QString err;
    if (!t->dec->open(path, &err)) { if (error) *error = err; return false; }
    t->id = id;
    t->total = qint64(t->dec->duration() * Decoder::Rate);
    if (startAt > 0.5) { t->dec->seek(startAt); t->framesOut = qint64(startAt * Decoder::Rate); }
    QMutexLocker l(&m_lock);
    m_cur = std::move(t);
    m_fading = false;
    m_st->clear();
    return true;
}

void AudioEngine::setNext(const QString &id, const QString &path)
{
    if (id.isEmpty() || path.isEmpty()) { QMutexLocker l(&m_lock); if (!m_fading) m_next.reset(); return; }
    {
        QMutexLocker l(&m_lock);
        if (m_next && m_next->id == id) return;
        if (m_fading) return;   // already blending into the next one
    }
    auto t = std::make_unique<Track>();
    t->dec = std::make_unique<Decoder>();
    if (!t->dec->open(path)) return;
    t->id = id;
    t->total = qint64(t->dec->duration() * Decoder::Rate);
    QMutexLocker l(&m_lock);
    if (!m_fading) m_next = std::move(t);
}

void AudioEngine::clear()
{
    QMutexLocker l(&m_lock);
    m_cur.reset();
    m_next.reset();
    m_fading = false;
    m_st->clear();
}

void AudioEngine::setPlaying(bool on)
{
    m_playing = on;
    if (auto *rest = qobject_cast<QTimer *>(property("_rest").value<QObject *>())) {
        if (on) rest->stop(); else rest->start();
    }
    if (on) QMetaObject::invokeMethod(m_worker, "setActive", Qt::QueuedConnection, Q_ARG(bool, true));
}

void AudioEngine::seek(double seconds)
{
    QMutexLocker l(&m_lock);
    if (!m_cur) return;
    if (m_fading) { m_fading = false; m_next.reset(); }   // seeking during a crossfade cancels it (the next song is reopened later)
    seconds = std::clamp(seconds, 0.0, std::max(0.0, m_cur->dec->duration() - 0.05));
    m_cur->dec->seek(seconds);
    m_cur->framesOut = qint64(seconds * Decoder::Rate);
    m_cur->ended = false;
    m_st->clear();
}

void AudioEngine::setVolume(double v) { QMutexLocker l(&m_lock); m_volume = std::clamp(v, 0.0, 1.0); }

void AudioEngine::setSpeed(double speed, bool pitchFollows)
{
    QMutexLocker l(&m_lock);
    m_speed = std::clamp(speed, 0.25, 3.0);
    m_pitchFollows = pitchFollows;
    if (pitchFollows) { m_st->setTempo(1.0); m_st->setRate(m_speed); }
    else { m_st->setRate(1.0); m_st->setTempo(m_speed); }
}

void AudioEngine::setCrossfade(double seconds) { QMutexLocker l(&m_lock); m_crossfade = std::clamp(seconds, 0.0, 12.0); }

void AudioEngine::setEq(bool on, const std::array<double, Bands> &gainsDb, double preampDb)
{
    QMutexLocker l(&m_lock);
    m_eqOn = on;
    m_gains = gainsDb;
    m_preamp = preampDb;
    m_eqDirty = true;
}

void AudioEngine::setOutputDevice(const QByteArray &id)
{
    setProperty("_device", id);
    QMetaObject::invokeMethod(m_worker, "start", Qt::QueuedConnection, Q_ARG(QByteArray, id));
}

QStringList AudioEngine::outputDeviceNames() const
{
    QStringList out;
    for (const QAudioDevice &d : QMediaDevices::audioOutputs()) out << d.description();
    return out;
}

QList<QByteArray> AudioEngine::outputDeviceIds() const
{
    QList<QByteArray> out;
    for (const QAudioDevice &d : QMediaDevices::audioOutputs()) out << d.id();
    return out;
}

double AudioEngine::position() const
{
    QMutexLocker l(&m_lock);
    if (!m_cur) return 0;
    const double speed = m_stActive ? m_speed : 1.0;
    const qint64 lag = qint64((m_latencyFrames.load() + (m_stActive ? qint64(m_st->numSamples()) : 0)) * speed);
    return std::max<qint64>(0, m_cur->framesOut - lag) / double(Decoder::Rate);
}

double AudioEngine::duration() const { QMutexLocker l(&m_lock); return m_cur ? m_cur->dec->duration() : 0; }
QString AudioEngine::currentId() const { QMutexLocker l(&m_lock); return m_cur ? m_cur->id : QString(); }
QString AudioEngine::nextId() const { QMutexLocker l(&m_lock); return m_next ? m_next->id : QString(); }

int AudioEngine::pull(Track &t, float *out, int frames)
{
    if (t.ended) return 0;
    const int got = t.dec->read(out, frames);
    t.framesOut += got;
    if (got < frames) t.ended = true;
    return got;
}

void AudioEngine::promoteNext()
{
    const QString id = m_next ? m_next->id : QString();
    m_cur = std::move(m_next);
    m_fading = false;
    if (!id.isEmpty()) QMetaObject::invokeMethod(this, [this, id] { emit advanced(id); }, Qt::QueuedConnection);
}

/// one block of source-speed sound: the current song, blended into the next near its end
void AudioEngine::mixBlock(float *out, int frames)
{
    std::fill(out, out + size_t(frames) * 2, 0.f);
    if (!m_cur) return;
    const qint64 xf = qint64(m_crossfade * Decoder::Rate);
    int done = 0;
    while (done < frames && m_cur) {
        float *dst = out + size_t(done) * 2;
        const int want = frames - done;
        // time to start a crossfade?
        if (!m_fading && xf > 0 && m_next && m_cur->total > 0 && m_cur->framesOut >= m_cur->total - xf) {
            m_fading = true;
            m_fadePos = 0;
            const qint64 left = std::max<qint64>(Decoder::Rate / 2, m_cur->total - m_cur->framesOut);
            m_fadeLen = std::min({xf, left, m_next->total > 0 ? m_next->total / 2 : xf});
        }
        if (m_fading && m_next) {
            if (m_mixB.size() < size_t(want) * 2) m_mixB.resize(size_t(want) * 2);
            std::fill(m_mixB.begin(), m_mixB.begin() + want * 2, 0.f);
            const int a = pull(*m_cur, dst, want);
            pull(*m_next, m_mixB.data(), want);
            for (int i = 0; i < want; ++i) {
                const double t = std::min(1.0, double(m_fadePos + i) / std::max<qint64>(1, m_fadeLen));
                const float gOut = float(std::cos(t * M_PI / 2)), gIn = float(std::sin(t * M_PI / 2));
                const float l = (i < a ? dst[i * 2] : 0.f) * gOut + m_mixB[i * 2] * gIn;
                const float r = (i < a ? dst[i * 2 + 1] : 0.f) * gOut + m_mixB[i * 2 + 1] * gIn;
                dst[i * 2] = l; dst[i * 2 + 1] = r;
            }
            m_fadePos += want;
            if (m_fadePos >= m_fadeLen || m_cur->ended) promoteNext();
            done += want;
            continue;
        }
        const int got = pull(*m_cur, dst, want);
        done += got;
        if (m_cur->ended) {
            if (m_next) { promoteNext(); continue; }   // gapless: the next song starts on the very next sample
            const QString id = m_cur->id;
            m_cur.reset();
            m_playing = false;
            QMetaObject::invokeMethod(this, [this, id] { emit finished(id); }, Qt::QueuedConnection);
            break;
        }
    }
}

void AudioEngine::designEq()
{
    const double Q = 1.1;
    for (int b = 0; b < Bands; ++b) {
        const double f0 = std::min(BandHz[b], Decoder::Rate * 0.45);
        const double A = std::pow(10.0, m_gains[b] / 40.0);
        const double w0 = 2 * M_PI * f0 / Decoder::Rate;
        const double alpha = std::sin(w0) / (2 * Q);
        const double a0 = 1 + alpha / A;
        Biquad &q = m_eq[b];
        q.b0 = (1 + alpha * A) / a0;
        q.b1 = (-2 * std::cos(w0)) / a0;
        q.b2 = (1 - alpha * A) / a0;
        q.a1 = (-2 * std::cos(w0)) / a0;
        q.a2 = (1 - alpha / A) / a0;
    }
    m_eqDirty = false;
}

void AudioEngine::applyEq(float *buf, int frames)
{
    if (m_eqDirty) designEq();
    const float pre = float(std::pow(10.0, m_preamp / 20.0));
    for (int b = 0; b < Bands; ++b) {
        if (std::fabs(m_gains[b]) < 0.05) continue;
        Biquad &q = m_eq[b];
        for (int c = 0; c < 2; ++c) {
            double z1 = q.z1[c], z2 = q.z2[c];
            for (int i = 0; i < frames; ++i) {
                const double x = buf[i * 2 + c];
                const double y = q.b0 * x + z1;
                z1 = q.b1 * x - q.a1 * y + z2;
                z2 = q.b2 * x - q.a2 * y;
                buf[i * 2 + c] = float(y);
            }
            q.z1[c] = z1; q.z2[c] = z2;
        }
    }
    if (pre != 1.f) for (int i = 0; i < frames * 2; ++i) buf[i] *= pre;
}

void AudioEngine::render(float *out, int frames)
{
    QMutexLocker l(&m_lock);
    const bool want = m_playing.load() && m_cur;
    if (!want && m_pauseGain <= 0.f) {
        std::fill(out, out + size_t(frames) * 2, 0.f);
        return;
    }
    const bool stretch = std::fabs(m_speed - 1.0) > 0.001;
    if (stretch != m_stActive) { m_st->clear(); m_stActive = stretch; }
    if (!m_stActive) {
        mixBlock(out, frames);
    } else {
        int got = 0;
        int guard = 0;
        while (got < frames && guard++ < 64) {
            got += int(m_st->receiveSamples(out + size_t(got) * 2, uint(frames - got)));
            if (got >= frames) break;
            const int block = 1024;
            if (m_mix.size() < block * 2) m_mix.resize(block * 2);
            if (!m_cur) { m_st->flush(); got += int(m_st->receiveSamples(out + size_t(got) * 2, uint(frames - got))); break; }
            mixBlock(m_mix.data(), block);
            m_st->putSamples(m_mix.data(), block);
        }
        if (got < frames) std::fill(out + size_t(got) * 2, out + size_t(frames) * 2, 0.f);
    }
    // the visualizer listens before the volume, so it moves the same at any volume
    {
        int p = m_ringPos.load();
        for (int i = 0; i < frames; ++i) { m_ring[p] = 0.5f * (out[i * 2] + out[i * 2 + 1]); p = (p + 1) % Ring; }
        m_ringPos.store(p);
    }
    if (m_eqOn) applyEq(out, frames);
    // volume and the short fade on play/pause, smoothed per sample so nothing clicks
    const float target = float(m_volume * m_volume);
    const float pauseTarget = want ? 1.f : 0.f;
    const float step = 1.f / (Decoder::Rate * 0.03f);
    for (int i = 0; i < frames; ++i) {
        m_volumeNow += (target - m_volumeNow) * 0.002;
        if (m_pauseGain < pauseTarget) m_pauseGain = std::min(pauseTarget, m_pauseGain + step);
        else if (m_pauseGain > pauseTarget) m_pauseGain = std::max(pauseTarget, m_pauseGain - step);
        const float g = float(m_volumeNow) * m_pauseGain;
        out[i * 2] = softClip(out[i * 2] * g);
        out[i * 2 + 1] = softClip(out[i * 2 + 1] * g);
    }
}

void AudioEngine::spectrum(float *out, int n)
{
    constexpr int N = 2048;
    static thread_local std::vector<std::complex<float>> buf(N);
    const int end = m_ringPos.load();
    for (int i = 0; i < N; ++i) {
        const float w = 0.5f - 0.5f * std::cos(2.f * float(M_PI) * i / (N - 1));
        buf[i] = {m_ring[(end - N + i + Ring * 2) % Ring] * w, 0.f};
    }
    // in-place radix-2 FFT
    for (int i = 1, j = 0; i < N; ++i) {
        int bit = N >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(buf[i], buf[j]);
    }
    for (int len = 2; len <= N; len <<= 1) {
        const float ang = -2.f * float(M_PI) / len;
        const std::complex<float> wl(std::cos(ang), std::sin(ang));
        for (int i = 0; i < N; i += len) {
            std::complex<float> w(1.f, 0.f);
            for (int k = 0; k < len / 2; ++k) {
                const auto u = buf[i + k], v = buf[i + k + len / 2] * w;
                buf[i + k] = u + v; buf[i + k + len / 2] = u - v;
                w *= wl;
            }
        }
    }
    if (int(m_smooth.size()) != n) m_smooth.assign(size_t(n), 0.f);
    const double lo = 40, hi = 16000;
    for (int b = 0; b < n; ++b) {
        const double f0 = lo * std::pow(hi / lo, double(b) / n), f1 = lo * std::pow(hi / lo, double(b + 1) / n);
        int k0 = std::max(1, int(f0 * N / Decoder::Rate)), k1 = std::max(k0 + 1, int(f1 * N / Decoder::Rate));
        float m = 0;
        for (int k = k0; k < k1 && k < N / 2; ++k) m = std::max(m, std::abs(buf[k]));
        const float db = 20.f * std::log10(m / (N / 4.f) + 1e-9f);
        float v = std::clamp((db + 62.f) / 54.f, 0.f, 1.f);
        v *= 0.75f + 0.5f * float(b) / n;   // highs are quieter: lift them a little
        v = std::min(v, 1.f);
        float &s = m_smooth[size_t(b)];
        s = v > s ? s + (v - s) * 0.6f : s + (v - s) * 0.18f;
        out[b] = m_playing ? s : s * 0.9f;
    }
}
