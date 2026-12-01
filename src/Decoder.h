// Strata Music for Kernora — one song file turned into plain stereo float samples at 48 kHz (FFmpeg reads every format:
// MP3, M4A/AAC/ALAC, FLAC, Opus/Ogg/WebM from Android music packs, WAV, AIFF…).
#pragma once
#include <QString>
#include <QVariantMap>
#include <QByteArray>
#include <vector>

struct AVFormatContext;
struct AVCodecContext;
struct SwrContext;
struct AVPacket;
struct AVFrame;

class Decoder {
public:
    static constexpr int Rate = 48000;
    static constexpr int Channels = 2;

    Decoder() = default;
    ~Decoder();
    Decoder(const Decoder &) = delete;
    Decoder &operator=(const Decoder &) = delete;

    bool open(const QString &path, QString *error = nullptr);
    /// fills `out` with up to `frames` stereo frames; returns how many it wrote (0 = the song is over)
    int read(float *out, int frames);
    /// jumps to `seconds` exactly (decodes from the keyframe before and drops what comes before the spot)
    bool seek(double seconds);
    double duration() const { return m_duration; }
    bool atEnd() const { return m_finished && m_pendingPos >= m_pending.size(); }

    /// reads the tags, duration and embedded cover of a file without decoding it
    struct Info {
        bool ok = false;
        QString title, artist, album, albumArtist, genre, year, comment;
        int track = 0, disc = 0;
        double duration = 0;
        int bitrate = 0, sampleRate = 0, channels = 0;
        QString codec;
        QByteArray cover;   // encoded picture (JPEG/PNG) if the file carries one
    };
    static Info probe(const QString &path, bool withCover = true);

private:
    bool decodeMore();
    void close();

    AVFormatContext *m_fmt = nullptr;
    AVCodecContext *m_dec = nullptr;
    SwrContext *m_swr = nullptr;
    AVPacket *m_pkt = nullptr;
    AVFrame *m_frame = nullptr;
    int m_stream = -1;
    double m_duration = 0;
    double m_timeBase = 0;
    bool m_finished = false;
    bool m_flushed = false;
    double m_skipUntil = -1;   // after a seek: drop samples before this time
    std::vector<float> m_pending;
    size_t m_pendingPos = 0;
};
