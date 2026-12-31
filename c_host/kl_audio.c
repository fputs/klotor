#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <AL/al.h>
#include <AL/alc.h>

#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/avutil.h>
#include <libavutil/channel_layout.h>
#include <libavutil/opt.h>
#include <libswresample/swresample.h>

#define KL_MAX_AUDIO_BUFS 512
#define KL_MAX_AUDIO_SRCS 128

static struct {
    bool initialized;
    bool headless;
    bool al_active;
    ALCdevice *dev;
    ALCcontext *ctx;

    ALuint buffers[KL_MAX_AUDIO_BUFS];
    uint32_t buf_count;

    ALuint sources[KL_MAX_AUDIO_SRCS];
    uint32_t src_count;
} g_aud = {0};

/* Shared internal helper used by kl_video.c to check if OpenAL playback is live. */
int kl_audio_is_active(void) {
    return (g_aud.initialized && g_aud.al_active) ? 1 : 0;
}

uint32_t kl_audio_init(uint32_t headless) {
    memset(&g_aud, 0, sizeof(g_aud));
    g_aud.headless = (headless != 0);
    g_aud.initialized = true;
    av_log_set_level(AV_LOG_ERROR);

    if (g_aud.headless) {
        return 1;
    }

    g_aud.dev = alcOpenDevice(NULL);
    if (!g_aud.dev) {
        fprintf(stderr, "klotor: OpenAL device unavailable; running without audio output\n");
        return 1;
    }
    g_aud.ctx = alcCreateContext(g_aud.dev, NULL);
    if (!g_aud.ctx || !alcMakeContextCurrent(g_aud.ctx)) {
        if (g_aud.ctx) alcDestroyContext(g_aud.ctx);
        alcCloseDevice(g_aud.dev);
        g_aud.dev = NULL;
        g_aud.ctx = NULL;
        return 1;
    }

    alDistanceModel(AL_INVERSE_DISTANCE_CLAMPED);
    alListenerf(AL_GAIN, 1.0f);
    g_aud.al_active = true;
    return 1;
}

void kl_audio_shutdown(void) {
    if (!g_aud.initialized) return;
    if (g_aud.al_active) {
        for (uint32_t i = 0; i < g_aud.src_count; i++) {
            if (g_aud.sources[i] != 0) {
                alSourceStop(g_aud.sources[i]);
                alDeleteSources(1, &g_aud.sources[i]);
            }
        }
        for (uint32_t i = 0; i < g_aud.buf_count; i++) {
            if (g_aud.buffers[i] != 0) {
                alDeleteBuffers(1, &g_aud.buffers[i]);
            }
        }
        alcMakeContextCurrent(NULL);
        if (g_aud.ctx) alcDestroyContext(g_aud.ctx);
        if (g_aud.dev) alcCloseDevice(g_aud.dev);
    }
    memset(&g_aud, 0, sizeof(g_aud));
}

void kl_audio_set_listener(
    float px, float py, float pz,
    float fx, float fy, float fz,
    float ux, float uy, float uz
) {
    if (!g_aud.al_active) return;
    alListener3f(AL_POSITION, px, py, pz);
    float orient[6] = { fx, fy, fz, ux, uy, uz };
    alListenerfv(AL_ORIENTATION, orient);
}

typedef struct {
    const uint8_t *data;
    size_t size;
    size_t pos;
} KlMemReader;

static int kl_mem_read(void *opaque, uint8_t *buf, int buf_size) {
    KlMemReader *r = (KlMemReader *)opaque;
    if (!r || buf_size <= 0 || r->pos >= r->size) {
        return AVERROR_EOF;
    }
    size_t avail = r->size - r->pos;
    size_t to_copy = ((size_t)buf_size < avail) ? (size_t)buf_size : avail;
    memcpy(buf, r->data + r->pos, to_copy);
    r->pos += to_copy;
    return (int)to_copy;
}

static int64_t kl_mem_seek(void *opaque, int64_t offset, int whence) {
    KlMemReader *r = (KlMemReader *)opaque;
    if (!r) return -1;
    if (whence == AVSEEK_SIZE) {
        return (int64_t)r->size;
    }
    int64_t base = 0;
    if (whence == SEEK_SET) base = 0;
    else if (whence == SEEK_CUR) base = (int64_t)r->pos;
    else if (whence == SEEK_END) base = (int64_t)r->size;
    else return -1;

    int64_t target = base + offset;
    if (target < 0 || (uint64_t)target > (uint64_t)r->size) {
        return -1;
    }
    r->pos = (size_t)target;
    return target;
}

typedef struct {
    int16_t *pcm;
    size_t sample_count; /* total int16 samples (frames * channels) */
    int sample_rate;
    int channels;
} KlDecodedPcm;

static bool kl_decode_memory_pcm(const uint8_t *data, size_t len, bool force_mono, KlDecodedPcm *out) {
    memset(out, 0, sizeof(*out));
    if (!data || len < 4) return false;

    const int avio_buf_size = 32768;
    uint8_t *avio_buf = (uint8_t *)av_malloc((size_t)avio_buf_size);
    if (!avio_buf) return false;

    KlMemReader reader = { data, len, 0 };
    AVIOContext *avio = avio_alloc_context(avio_buf, avio_buf_size, 0, &reader, kl_mem_read, NULL, kl_mem_seek);
    if (!avio) {
        av_free(avio_buf);
        return false;
    }

    AVFormatContext *fmt = avformat_alloc_context();
    if (!fmt) {
        av_freep(&avio->buffer);
        avio_context_free(&avio);
        return false;
    }
    fmt->pb = avio;
    fmt->flags |= AVFMT_FLAG_CUSTOM_IO;

    bool ok = false;
    AVCodecContext *dec = NULL;
    SwrContext *swr = NULL;
    AVPacket *pkt = NULL;
    AVFrame *frame = NULL;
    int16_t *pcm = NULL;
    size_t pcm_len = 0;
    size_t pcm_cap = 0;

    if (avformat_open_input(&fmt, NULL, NULL, NULL) < 0) {
        goto cleanup;
    }
    if (avformat_find_stream_info(fmt, NULL) < 0) {
        goto cleanup;
    }

    int stream_idx = av_find_best_stream(fmt, AVMEDIA_TYPE_AUDIO, -1, -1, NULL, 0);
    if (stream_idx < 0) {
        goto cleanup;
    }

    AVCodecParameters *par = fmt->streams[stream_idx]->codecpar;
    const AVCodec *codec = avcodec_find_decoder(par->codec_id);
    if (!codec) {
        goto cleanup;
    }

    dec = avcodec_alloc_context3(codec);
    if (!dec || avcodec_parameters_to_context(dec, par) < 0 || avcodec_open2(dec, codec, NULL) < 0) {
        goto cleanup;
    }

    int out_rate = (dec->sample_rate > 0) ? dec->sample_rate : 44100;
    int in_channels = 1;
#if LIBAVUTIL_VERSION_INT >= AV_VERSION_INT(57, 28, 100)
    in_channels = dec->ch_layout.nb_channels > 0 ? dec->ch_layout.nb_channels : 1;
    int out_channels = force_mono ? 1 : (in_channels >= 2 ? 2 : 1);
    AVChannelLayout out_layout = {0};
    av_channel_layout_default(&out_layout, out_channels);
    AVChannelLayout in_layout = {0};
    if (dec->ch_layout.nb_channels > 0) {
        av_channel_layout_copy(&in_layout, &dec->ch_layout);
    } else {
        av_channel_layout_default(&in_layout, in_channels);
    }
    if (swr_alloc_set_opts2(&swr, &out_layout, AV_SAMPLE_FMT_S16, out_rate,
                            &in_layout, dec->sample_fmt, out_rate, 0, NULL) < 0 || swr_init(swr) < 0) {
        av_channel_layout_uninit(&out_layout);
        av_channel_layout_uninit(&in_layout);
        goto cleanup;
    }
    av_channel_layout_uninit(&out_layout);
    av_channel_layout_uninit(&in_layout);
#else
    in_channels = dec->channels > 0 ? dec->channels : 1;
    int out_channels = force_mono ? 1 : (in_channels >= 2 ? 2 : 1);
    int64_t in_ch = dec->channel_layout ? (int64_t)dec->channel_layout : av_get_default_channel_layout(in_channels);
    int64_t out_ch = (out_channels == 2) ? AV_CH_LAYOUT_STEREO : AV_CH_LAYOUT_MONO;
    swr = swr_alloc_set_opts(NULL, out_ch, AV_SAMPLE_FMT_S16, out_rate,
                             in_ch, dec->sample_fmt, out_rate, 0, NULL);
    if (!swr || swr_init(swr) < 0) {
        goto cleanup;
    }
#endif

    pkt = av_packet_alloc();
    frame = av_frame_alloc();
    if (!pkt || !frame) goto cleanup;

    while (av_read_frame(fmt, pkt) >= 0) {
        if (pkt->stream_index == stream_idx) {
            if (avcodec_send_packet(dec, pkt) >= 0) {
                while (avcodec_receive_frame(dec, frame) >= 0) {
                    int max_out = swr_get_out_samples(swr, frame->nb_samples);
                    if (max_out <= 0) continue;
                    size_t need = pcm_len + (size_t)max_out * (size_t)out_channels;
                    if (need > pcm_cap) {
                        size_t new_cap = pcm_cap == 0 ? 16384 : pcm_cap * 2;
                        while (new_cap < need) new_cap *= 2;
                        int16_t *grown = (int16_t *)realloc(pcm, new_cap * sizeof(int16_t));
                        if (!grown) {
                            av_packet_unref(pkt);
                            goto cleanup;
                        }
                        pcm = grown;
                        pcm_cap = new_cap;
                    }
                    uint8_t *dst_ptr[1] = { (uint8_t *)(pcm + pcm_len) };
                    int got = swr_convert(swr, dst_ptr, max_out, (const uint8_t **)frame->extended_data, frame->nb_samples);
                    if (got > 0) {
                        pcm_len += (size_t)got * (size_t)out_channels;
                    }
                }
            }
        }
        av_packet_unref(pkt);
    }

    /* Flush decoder & resampler */
    avcodec_send_packet(dec, NULL);
    while (avcodec_receive_frame(dec, frame) >= 0) {
        int max_out = swr_get_out_samples(swr, frame->nb_samples);
        if (max_out > 0) {
            size_t need = pcm_len + (size_t)max_out * (size_t)out_channels;
            if (need > pcm_cap) {
                int16_t *grown = (int16_t *)realloc(pcm, need * sizeof(int16_t));
                if (grown) {
                    pcm = grown;
                    pcm_cap = need;
                }
            }
            if (pcm && pcm_cap >= need) {
                uint8_t *dst_ptr[1] = { (uint8_t *)(pcm + pcm_len) };
                int got = swr_convert(swr, dst_ptr, max_out, (const uint8_t **)frame->extended_data, frame->nb_samples);
                if (got > 0) pcm_len += (size_t)got * (size_t)out_channels;
            }
        }
    }

    if (pcm && pcm_len > 0) {
        out->pcm = pcm;
        out->sample_count = pcm_len;
        out->sample_rate = out_rate;
        out->channels = out_channels;
        pcm = NULL;
        ok = true;
    }

cleanup:
    free(pcm);
    if (frame) av_frame_free(&frame);
    if (pkt) av_packet_free(&pkt);
    if (swr) swr_free(&swr);
    if (dec) avcodec_free_context(&dec);
    if (fmt) avformat_close_input(&fmt);
    if (avio) {
        av_freep(&avio->buffer);
        avio_context_free(&avio);
    }
    return ok;
}

uint32_t kl_audio_probe_info(const uint8_t *data, size_t len, uint32_t *out_info, size_t out_len) {
    if (!data || len < 4 || !out_info || out_len < 4) return 0;
    av_log_set_level(AV_LOG_ERROR);
    KlDecodedPcm decoded;
    if (!kl_decode_memory_pcm(data, len, false, &decoded)) {
        return 0;
    }
    uint64_t frames = (decoded.channels > 0) ? (uint64_t)(decoded.sample_count / (size_t)decoded.channels) : 0;
    uint32_t dur_ms = (decoded.sample_rate > 0) ? (uint32_t)((frames * 1000u) / (uint64_t)decoded.sample_rate) : 0;
    out_info[0] = (uint32_t)decoded.sample_rate;
    out_info[1] = (uint32_t)decoded.channels;
    out_info[2] = dur_ms;
    out_info[3] = (uint32_t)(frames > 0xFFFFFFFFu ? 0xFFFFFFFFu : frames);
    free(decoded.pcm);
    return 1;
}

uint32_t kl_audio_decode_buffer(const uint8_t *data, size_t len, uint32_t force_mono) {
    if (!g_aud.initialized || !data || len < 4 || g_aud.buf_count >= KL_MAX_AUDIO_BUFS) {
        return 0;
    }
    KlDecodedPcm decoded;
    if (!kl_decode_memory_pcm(data, len, force_mono != 0, &decoded)) {
        return 0;
    }

    ALuint al_buf = 0;
    if (g_aud.al_active) {
        alGenBuffers(1, &al_buf);
        ALenum al_fmt = (decoded.channels == 2) ? AL_FORMAT_STEREO16 : AL_FORMAT_MONO16;
        alBufferData(al_buf, al_fmt, decoded.pcm, (ALsizei)(decoded.sample_count * sizeof(int16_t)), decoded.sample_rate);
    }
    free(decoded.pcm);

    uint32_t id = g_aud.buf_count + 1;
    g_aud.buffers[g_aud.buf_count] = al_buf;
    g_aud.buf_count++;
    return id;
}

static uint32_t kl_alloc_source(void) {
    if (!g_aud.al_active) return 0;
    /* Reuse any stopped source first. */
    for (uint32_t i = 0; i < g_aud.src_count; i++) {
        ALint st = 0;
        alGetSourcei(g_aud.sources[i], AL_SOURCE_STATE, &st);
        if (st == AL_STOPPED || st == AL_INITIAL) {
            return i + 1;
        }
    }
    if (g_aud.src_count >= KL_MAX_AUDIO_SRCS) {
        return 0;
    }
    ALuint src = 0;
    alGenSources(1, &src);
    if (src == 0) return 0;
    g_aud.sources[g_aud.src_count] = src;
    g_aud.src_count++;
    return g_aud.src_count;
}

uint32_t kl_audio_play_2d(uint32_t buf_id, float gain, uint32_t looping) {
    if (!g_aud.al_active || buf_id == 0 || buf_id > g_aud.buf_count) return 0;
    ALuint al_buf = g_aud.buffers[buf_id - 1];
    if (al_buf == 0) return 0;

    uint32_t sid = kl_alloc_source();
    if (sid == 0) return 0;
    ALuint src = g_aud.sources[sid - 1];

    alSourceStop(src);
    alSourcei(src, AL_BUFFER, (ALint)al_buf);
    alSourcei(src, AL_SOURCE_RELATIVE, AL_TRUE);
    alSource3f(src, AL_POSITION, 0.0f, 0.0f, 0.0f);
    alSourcef(src, AL_GAIN, gain);
    alSourcei(src, AL_LOOPING, looping != 0 ? AL_TRUE : AL_FALSE);
    alSourcePlay(src);
    return sid;
}

uint32_t kl_audio_play_3d(
    uint32_t buf_id,
    float x, float y, float z,
    float gain,
    float ref_dist,
    float max_dist,
    uint32_t looping
) {
    if (!g_aud.al_active || buf_id == 0 || buf_id > g_aud.buf_count) return 0;
    ALuint al_buf = g_aud.buffers[buf_id - 1];
    if (al_buf == 0) return 0;

    uint32_t sid = kl_alloc_source();
    if (sid == 0) return 0;
    ALuint src = g_aud.sources[sid - 1];

    alSourceStop(src);
    alSourcei(src, AL_BUFFER, (ALint)al_buf);
    alSourcei(src, AL_SOURCE_RELATIVE, AL_FALSE);
    alSource3f(src, AL_POSITION, x, y, z);
    alSourcef(src, AL_GAIN, gain);
    alSourcef(src, AL_REFERENCE_DISTANCE, ref_dist > 0.1f ? ref_dist : 1.0f);
    alSourcef(src, AL_MAX_DISTANCE, max_dist > ref_dist ? max_dist : (ref_dist + 20.0f));
    alSourcef(src, AL_ROLLOFF_FACTOR, 1.0f);
    alSourcei(src, AL_LOOPING, looping != 0 ? AL_TRUE : AL_FALSE);
    alSourcePlay(src);
    return sid;
}

void kl_audio_stop(uint32_t src_id) {
    if (!g_aud.al_active || src_id == 0 || src_id > g_aud.src_count) return;
    alSourceStop(g_aud.sources[src_id - 1]);
}

uint32_t kl_audio_is_playing(uint32_t src_id) {
    if (!g_aud.al_active || src_id == 0 || src_id > g_aud.src_count) return 0;
    ALint st = 0;
    alGetSourcei(g_aud.sources[src_id - 1], AL_SOURCE_STATE, &st);
    return (st == AL_PLAYING) ? 1u : 0u;
}

float kl_audio_source_sec(uint32_t src_id) {
    if (!g_aud.al_active || src_id == 0 || src_id > g_aud.src_count) return 0.0f;
    float sec = 0.0f;
    alGetSourcef(g_aud.sources[src_id - 1], AL_SEC_OFFSET, &sec);
    return sec;
}
