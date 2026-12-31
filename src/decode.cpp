// SPDX-License-Identifier: GPL-3.0-or-later
// The way through FFmpeg follows YT Music for PS5 (fynnnnnnn/homebrew, GPL-3.0), after miami-ytradio.
#include "decode.h"

#include <algorithm>
#include <vector>
extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/error.h>
#include <libswresample/swresample.h>
}

namespace music {
namespace {
constexpr int kRate = 48000, kRoom = 32 << 10, kBroken = 50;      // kBroken: this many bad packets in a row, about a second
int readFrom(void *of, uint8_t *to, int n) { const int k = static_cast<vey::Stream *>(of)->read(to, n); return k > 0 ? k : k == 0 ? AVERROR_EOF : AVERROR(EIO); }
int64_t seekIn(void *of, int64_t to, int how) {
    auto &s = *static_cast<vey::Stream *>(of); if (how & AVSEEK_SIZE) return s.size() >= 0 ? s.size() : AVERROR(ENOSYS);
    how &= ~AVSEEK_FORCE; if (how == SEEK_CUR) to += s.position(); else if (how == SEEK_END) { if (s.size() < 0) return AVERROR(ENOSYS); to += s.size(); }
    return s.seek(to) ? to : AVERROR(EIO);
}
struct All {
    AVIOContext *io = nullptr; AVFormatContext *file = nullptr; AVCodecContext *codec = nullptr; SwrContext *swr = nullptr; AVFrame *frame = av_frame_alloc(); AVPacket *packet = av_packet_alloc();
    ~All() { swr_free(&swr); avcodec_free_context(&codec); av_packet_free(&packet); av_frame_free(&frame); avformat_close_input(&file); if (io) { av_freep(&io->buffer); avio_context_free(&io); } }
};
}  // namespace

End decode(vey::Stream &s, double at, const Sink &sink, double &where, double &length, std::string &error) {
    av_log_set_level(AV_LOG_QUIET); where = at; All a; int rc = 0;
    const auto bad = [&](const char *what) { char t[AV_ERROR_MAX_STRING_SIZE] = ""; av_strerror(rc, t, sizeof(t)); if (error.empty()) error = std::string(what) + ": " + t; return End::Failed; };
    if (!s.begin(std::max(0., at), error)) { if (error.empty()) error = "it does not come"; return End::Failed; }
    auto *room = static_cast<uint8_t *>(av_malloc(kRoom)); a.io = avio_alloc_context(room, kRoom, 0, &s, readFrom, nullptr, s.canSeek() ? seekIn : nullptr); a.file = avformat_alloc_context(); if (!a.io || !a.file || !a.frame || !a.packet) return bad("no memory");
    a.io->seekable = s.canSeek() ? AVIO_SEEKABLE_NORMAL : 0; a.file->pb = a.io; a.file->flags |= AVFMT_FLAG_CUSTOM_IO; a.file->probesize = 1 << 20;
    if ((rc = avformat_open_input(&a.file, nullptr, nullptr, nullptr)) < 0 || (rc = avformat_find_stream_info(a.file, nullptr)) < 0) return bad("the file");
    const AVCodec *kind = nullptr; const int which = av_find_best_stream(a.file, AVMEDIA_TYPE_AUDIO, -1, -1, &kind, 0); if ((rc = which) < 0) return bad("no sound in it");
    AVStream *st = a.file->streams[which]; a.codec = avcodec_alloc_context3(kind); if (!a.codec || (rc = avcodec_parameters_to_context(a.codec, st->codecpar)) < 0 || (rc = avcodec_open2(a.codec, kind, nullptr)) < 0) return bad("the decoder");
    if (length <= 0 && a.file->duration > 0 && !s.timed()) length = double(a.file->duration) / AV_TIME_BASE;
    const double tick = av_q2d(st->time_base), begins = st->start_time != AV_NOPTS_VALUE && !s.timed() ? st->start_time * tick : 0;
    bool counted = false; double time = at;            // a list's parts have times of their own: there it is counted from where it was begun
    if (s.timed() && s.lies() >= 0) { counted = true; time = s.lies(); }
    if (at > .5 && !s.timed() && av_seek_frame(a.file, which, int64_t((at + begins) / tick), AVSEEK_FLAG_BACKWARD) >= 0) avcodec_flush_buffers(a.codec); else if (!s.timed()) time = 0;
    AVChannelLayout stereo = AV_CHANNEL_LAYOUT_STEREO, had{}; int hadRate = 0, hadFormat = -1; std::vector<int16_t> pcm; bool stopped = false;
    const auto out = [&](int n) {                       // n frames in pcm, which lie at `time`
        const double from = time; time += double(n) / kRate; size_t skip = from < at - .02 ? size_t(std::min(double(n), (at - from) * kRate)) : 0; if (skip >= size_t(n)) return true;
        where = from + double(skip) / kRate; if (!sink(pcm.data() + skip * 2, size_t(n) - skip, where)) { stopped = true; return false; }
        where = time; return true;
    };
    const auto through = [&](const AVPacket *p) {
        int r = avcodec_send_packet(a.codec, p); if (r < 0) return r;
        while ((r = avcodec_receive_frame(a.codec, a.frame)) >= 0) {
            AVFrame *f = a.frame; if (!a.swr || f->sample_rate != hadRate || f->format != hadFormat || av_channel_layout_compare(&f->ch_layout, &had) != 0) {
                swr_free(&a.swr); if ((r = swr_alloc_set_opts2(&a.swr, &stereo, AV_SAMPLE_FMT_S16, kRate, &f->ch_layout, AVSampleFormat(f->format), f->sample_rate, 0, nullptr)) < 0 || (r = swr_init(a.swr)) < 0) return r;
                av_channel_layout_uninit(&had); av_channel_layout_copy(&had, &f->ch_layout); hadRate = f->sample_rate; hadFormat = f->format;
            }
            if (!counted && f->best_effort_timestamp != AV_NOPTS_VALUE) { const double t = f->best_effort_timestamp * tick - begins; if (!s.timed() || std::abs(t - at) < 60) time = t; counted = true; }
            const int most = swr_get_out_samples(a.swr, f->nb_samples); if (most < 0) return most;
            pcm.resize(size_t(most) * 2 + 2); auto *to = reinterpret_cast<uint8_t *>(pcm.data()); const int n = swr_convert(a.swr, &to, most, const_cast<const uint8_t **>(f->extended_data), f->nb_samples); av_frame_unref(f);
            if (n < 0) return n;
            if (n && !out(n)) return AVERROR_EXIT;
        }
        return r == AVERROR(EAGAIN) || r == AVERROR_EOF ? 0 : r;
    };
    for (int broken = 0; (rc = av_read_frame(a.file, a.packet)) >= 0;) {
        const bool ours = a.packet->stream_index == which; const int r = ours ? through(a.packet) : 0; av_packet_unref(a.packet);
        if (stopped) { av_channel_layout_uninit(&had); return End::Stopped; }
        if (r < 0 && ++broken >= kBroken) { rc = r; av_channel_layout_uninit(&had); return bad("broken"); }      // (a moment is missing, and the song goes on)
        if (r >= 0 && ours) broken = 0;
    }
    if (rc == AVERROR_EOF && !s.refused()) { through(nullptr); while (!stopped && a.swr && swr_get_delay(a.swr, kRate) > 0) { pcm.resize(4096); auto *to = reinterpret_cast<uint8_t *>(pcm.data()); const int n = swr_convert(a.swr, &to, 2048, nullptr, 0); if (n <= 0 || !out(n)) break; } }
    av_channel_layout_uninit(&had); if (stopped) return End::Stopped;
    if (rc != AVERROR_EOF || s.refused()) return bad("it stopped coming");
    return End::Whole;
}
}  // namespace music
