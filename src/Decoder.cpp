#include "Decoder.h"

extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/opt.h>
#include <libavutil/channel_layout.h>
#include <libswresample/swresample.h>
}

#include <QFile>
#include <algorithm>
#include <cmath>
#include <cstring>

Decoder::~Decoder() { close(); }

void Decoder::close()
{
    if (m_frame) av_frame_free(&m_frame);
    if (m_pkt) av_packet_free(&m_pkt);
    if (m_swr) swr_free(&m_swr);
    if (m_dec) avcodec_free_context(&m_dec);
    if (m_fmt) avformat_close_input(&m_fmt);
    m_stream = -1;
    m_pending.clear();
    m_pendingPos = 0;
}

static QString averr(int e)
{
    char buf[256] = {0};
    av_strerror(e, buf, sizeof buf);
    return QString::fromUtf8(buf);
}

bool Decoder::open(const QString &path, QString *error)
{
    close();
    m_finished = m_flushed = false;
    m_skipUntil = -1;
    const QByteArray p = QFile::encodeName(path);
    int r = avformat_open_input(&m_fmt, p.constData(), nullptr, nullptr);
    if (r < 0) { if (error) *error = averr(r); return false; }
    if ((r = avformat_find_stream_info(m_fmt, nullptr)) < 0) { if (error) *error = averr(r); close(); return false; }
    const AVCodec *codec = nullptr;
    m_stream = av_find_best_stream(m_fmt, AVMEDIA_TYPE_AUDIO, -1, -1, &codec, 0);
    if (m_stream < 0 || !codec) { if (error) *error = QStringLiteral("No sound in this file"); close(); return false; }
    AVStream *st = m_fmt->streams[m_stream];
    m_dec = avcodec_alloc_context3(codec);
    avcodec_parameters_to_context(m_dec, st->codecpar);
    m_dec->pkt_timebase = st->time_base;
    if ((r = avcodec_open2(m_dec, codec, nullptr)) < 0) { if (error) *error = averr(r); close(); return false; }
    m_timeBase = av_q2d(st->time_base);
    if (st->duration != AV_NOPTS_VALUE && st->duration > 0) m_duration = st->duration * m_timeBase;
    else if (m_fmt->duration > 0) m_duration = m_fmt->duration / double(AV_TIME_BASE);
    else m_duration = 0;

    AVChannelLayout outLayout = AV_CHANNEL_LAYOUT_STEREO;
    AVChannelLayout inLayout;
    if (m_dec->ch_layout.nb_channels > 0) av_channel_layout_copy(&inLayout, &m_dec->ch_layout);
    else av_channel_layout_default(&inLayout, 2);
    if (inLayout.order == AV_CHANNEL_ORDER_UNSPEC) { int n = inLayout.nb_channels; av_channel_layout_uninit(&inLayout); av_channel_layout_default(&inLayout, n); }
    r = swr_alloc_set_opts2(&m_swr, &outLayout, AV_SAMPLE_FMT_FLT, Rate, &inLayout, m_dec->sample_fmt, m_dec->sample_rate, 0, nullptr);
    av_channel_layout_uninit(&inLayout);
    if (r < 0 || swr_init(m_swr) < 0) { if (error) *error = QStringLiteral("Can't convert this file's sound"); close(); return false; }
    m_pkt = av_packet_alloc();
    m_frame = av_frame_alloc();
    return true;
}

bool Decoder::decodeMore()
{
    if (!m_fmt) return false;
    for (;;) {
        int r = avcodec_receive_frame(m_dec, m_frame);
        if (r == 0) {
            const int inSamples = m_frame->nb_samples;
            const int outMax = swr_get_out_samples(m_swr, inSamples) + 32;
            const size_t base = m_pending.size();
            m_pending.resize(base + size_t(outMax) * Channels);
            uint8_t *outPtr = reinterpret_cast<uint8_t *>(m_pending.data() + base);
            int got = swr_convert(m_swr, &outPtr, outMax, const_cast<const uint8_t **>(m_frame->extended_data), inSamples);
            if (got < 0) got = 0;
            m_pending.resize(base + size_t(got) * Channels);
            // after a seek: drop everything that comes before the spot we asked for
            if (m_skipUntil >= 0) {
                const int64_t ts = m_frame->best_effort_timestamp;
                if (ts != AV_NOPTS_VALUE) {
                    const double start = ts * m_timeBase;
                    const double end = start + double(inSamples) / std::max(1, m_dec->sample_rate);
                    if (end <= m_skipUntil) { m_pending.resize(base); av_frame_unref(m_frame); continue; }
                    if (start < m_skipUntil) {
                        size_t drop = size_t((m_skipUntil - start) * Rate) * Channels;
                        drop = std::min(drop, m_pending.size() - base);
                        m_pending.erase(m_pending.begin() + long(base), m_pending.begin() + long(base + drop));
                    }
                }
                m_skipUntil = -1;
            }
            av_frame_unref(m_frame);
            if (m_pending.size() > base) return true;
            continue;
        }
        if (r == AVERROR_EOF) {
            // swr may still hold a few samples
            const size_t base = m_pending.size();
            m_pending.resize(base + 4096 * Channels);
            uint8_t *outPtr = reinterpret_cast<uint8_t *>(m_pending.data() + base);
            int got = swr_convert(m_swr, &outPtr, 4096, nullptr, 0);
            m_pending.resize(base + size_t(std::max(0, got)) * Channels);
            m_finished = true;
            return got > 0;
        }
        if (r != AVERROR(EAGAIN)) { m_finished = true; return false; }
        // the decoder wants another packet
        if (m_flushed) { m_finished = true; return false; }
        r = av_read_frame(m_fmt, m_pkt);
        if (r < 0) {
            avcodec_send_packet(m_dec, nullptr);   // drain
            m_flushed = true;
            continue;
        }
        if (m_pkt->stream_index == m_stream) avcodec_send_packet(m_dec, m_pkt);
        av_packet_unref(m_pkt);
    }
}

int Decoder::read(float *out, int frames)
{
    int done = 0;
    while (done < frames) {
        if (m_pendingPos >= m_pending.size()) {
            m_pending.clear();
            m_pendingPos = 0;
            if (m_finished || !decodeMore()) {
                if (m_pendingPos >= m_pending.size()) break;
            }
        }
        const size_t avail = (m_pending.size() - m_pendingPos) / Channels;
        const size_t take = std::min<size_t>(avail, size_t(frames - done));
        std::memcpy(out + size_t(done) * Channels, m_pending.data() + m_pendingPos, take * Channels * sizeof(float));
        m_pendingPos += take * Channels;
        done += int(take);
    }
    return done;
}

bool Decoder::seek(double seconds)
{
    if (!m_fmt) return false;
    seconds = std::max(0.0, seconds);
    const int64_t ts = int64_t(seconds / m_timeBase);
    if (av_seek_frame(m_fmt, m_stream, ts, AVSEEK_FLAG_BACKWARD) < 0) {
        if (av_seek_frame(m_fmt, -1, int64_t(seconds * AV_TIME_BASE), AVSEEK_FLAG_BACKWARD | AVSEEK_FLAG_ANY) < 0) return false;
    }
    avcodec_flush_buffers(m_dec);
    // empty swr's internal queue
    {
        std::vector<float> junk(4096 * Channels);
        uint8_t *p = reinterpret_cast<uint8_t *>(junk.data());
        while (swr_convert(m_swr, &p, 4096, nullptr, 0) > 0) {}
        swr_init(m_swr);
    }
    m_pending.clear();
    m_pendingPos = 0;
    m_finished = m_flushed = false;
    m_skipUntil = seconds;
    return true;
}

static QString tag(AVDictionary *d, const char *key)
{
    if (!d) return {};
    AVDictionaryEntry *e = av_dict_get(d, key, nullptr, 0);
    return e ? QString::fromUtf8(e->value).trimmed() : QString();
}

Decoder::Info Decoder::probe(const QString &path, bool withCover)
{
    Info info;
    AVFormatContext *fmt = nullptr;
    const QByteArray p = QFile::encodeName(path);
    if (avformat_open_input(&fmt, p.constData(), nullptr, nullptr) < 0) return info;
    fmt->probesize = 1 << 20;
    if (avformat_find_stream_info(fmt, nullptr) < 0) { avformat_close_input(&fmt); return info; }
    const int a = av_find_best_stream(fmt, AVMEDIA_TYPE_AUDIO, -1, -1, nullptr, 0);
    if (a < 0) { avformat_close_input(&fmt); return info; }
    AVStream *st = fmt->streams[a];
    // tags can live on the file or on the stream (Ogg/Opus keep them on the stream)
    auto get = [&](const char *k) { QString v = tag(fmt->metadata, k); if (v.isEmpty()) v = tag(st->metadata, k); return v; };
    info.title = get("title");
    info.artist = get("artist");
    info.album = get("album");
    info.albumArtist = get("album_artist");
    if (info.albumArtist.isEmpty()) info.albumArtist = get("albumartist");
    info.genre = get("genre");
    info.comment = get("comment");
    QString y = get("date");
    if (y.isEmpty()) y = get("year");
    info.year = y.left(4);
    info.track = get("track").section('/', 0, 0).toInt();
    info.disc = get("disc").section('/', 0, 0).toInt();
    if (st->duration != AV_NOPTS_VALUE && st->duration > 0) info.duration = st->duration * av_q2d(st->time_base);
    else if (fmt->duration > 0) info.duration = fmt->duration / double(AV_TIME_BASE);
    info.bitrate = int(fmt->bit_rate / 1000);
    info.sampleRate = st->codecpar->sample_rate;
    info.channels = st->codecpar->ch_layout.nb_channels;
    if (const AVCodecDescriptor *d = avcodec_descriptor_get(st->codecpar->codec_id)) info.codec = QString::fromUtf8(d->name);
    if (withCover) {
        for (unsigned i = 0; i < fmt->nb_streams; ++i) {
            AVStream *s = fmt->streams[i];
            if (s->disposition & AV_DISPOSITION_ATTACHED_PIC && s->attached_pic.size > 0) {
                info.cover = QByteArray(reinterpret_cast<const char *>(s->attached_pic.data), s->attached_pic.size);
                break;
            }
        }
    }
    info.ok = true;
    avformat_close_input(&fmt);
    return info;
}
