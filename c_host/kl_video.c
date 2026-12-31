#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <AL/al.h>

#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/avutil.h>
#include <libavutil/channel_layout.h>
#include <libswscale/swscale.h>
#include <libswresample/swresample.h>

#define KL_MAX_VIDEOS    4
#define KL_VID_AL_BUFS   12

extern int kl_audio_is_active(void);

typedef struct {
    bool in_use;
    bool headless;
    AVFormatContext *fmt;
    AVCodecContext *vdec;
    AVCodecContext *adec;
    struct SwsContext *sws;
    SwrContext *swr;
    AVPacket *pkt;
    AVFrame *vframe;
    AVFrame *aframe;
    int v_stream;
    int a_stream;
    uint32_t width;
    uint32_t height;
    uint32_t fps_num;
    uint32_t fps_den;
    int audio_rate;
    int audio_channels;

    bool has_al_stream;
    ALuint al_src;
    ALuint al_bufs[KL_VID_AL_BUFS];
    uint32_t al_buf_cursor;
} KlVideo;

static KlVideo g_vids[KL_MAX_VIDEOS] = {0};

static char *kl_vid_dup_str(const uint8_t *p, size_t n) {
    if (!p || n == 0 || n > 65536) return NULL;
    char *s = (char *)malloc(n + 1);
    if (!s) return NULL;
    memcpy(s, p, n);
    s[n] = '\0';
    return s;
}

static void kl_video_pump_audio(KlVideo *v) {
    if (!v->has_al_stream || !v->adec || !v->swr) return;

    while (avcodec_receive_frame(v->adec, v->aframe) >= 0) {
        int max_out = swr_get_out_samples(v->swr, v->aframe->nb_samples);
        if (max_out <= 0) continue;

        size_t bytes = (size_t)max_out * (size_t)v->audio_channels * sizeof(int16_t);
        int16_t *pcm = (int16_t *)malloc(bytes);
        if (!pcm) continue;

        uint8_t *dst[1] = { (uint8_t *)pcm };
        int got = swr_convert(v->swr, dst, max_out, (const uint8_t **)v->aframe->extended_data, v->aframe->nb_samples);
        if (got > 0) {
            /* Unqueue any already-played buffers first. */
            ALint processed = 0;
            alGetSourcei(v->al_src, AL_BUFFERS_PROCESSED, &processed);
            while (processed > 0) {
                ALuint done_buf = 0;
                alSourceUnqueueBuffers(v->al_src, 1, &done_buf);
                processed--;
            }

            ALint queued = 0;
            alGetSourcei(v->al_src, AL_BUFFERS_QUEUED, &queued);
            if (queued < KL_VID_AL_BUFS) {
                ALuint buf = v->al_bufs[v->al_buf_cursor % KL_VID_AL_BUFS];
                v->al_buf_cursor++;
                ALenum fmt = (v->audio_channels == 2) ? AL_FORMAT_STEREO16 : AL_FORMAT_MONO16;
                alBufferData(buf, fmt, pcm, (ALsizei)(got * v->audio_channels * (int)sizeof(int16_t)), v->audio_rate);
                alSourceQueueBuffers(v->al_src, 1, &buf);

                ALint st = 0;
                alGetSourcei(v->al_src, AL_SOURCE_STATE, &st);
                if (st != AL_PLAYING) {
                    alSourcePlay(v->al_src);
                }
            }
        }
        free(pcm);
    }
}

void kl_video_close(uint32_t handle) {
    if (handle == 0 || handle > KL_MAX_VIDEOS) return;
    KlVideo *v = &g_vids[handle - 1];
    if (!v->in_use) return;

    if (v->has_al_stream && kl_audio_is_active()) {
        alSourceStop(v->al_src);
        alSourcei(v->al_src, AL_BUFFER, 0);
        alDeleteSources(1, &v->al_src);
        alDeleteBuffers(KL_VID_AL_BUFS, v->al_bufs);
    }
    if (v->aframe) av_frame_free(&v->aframe);
    if (v->vframe) av_frame_free(&v->vframe);
    if (v->pkt) av_packet_free(&v->pkt);
    if (v->swr) swr_free(&v->swr);
    if (v->sws) sws_freeContext(v->sws);
    if (v->adec) avcodec_free_context(&v->adec);
    if (v->vdec) avcodec_free_context(&v->vdec);
    if (v->fmt) avformat_close_input(&v->fmt);
    memset(v, 0, sizeof(*v));
}

uint32_t kl_video_open(const uint8_t *path_ptr, size_t path_len, uint32_t headless) {
    av_log_set_level(AV_LOG_ERROR);
    uint32_t slot = 0;
    for (uint32_t i = 0; i < KL_MAX_VIDEOS; i++) {
        if (!g_vids[i].in_use) {
            slot = i + 1;
            break;
        }
    }
    if (slot == 0) return 0;

    char *path = kl_vid_dup_str(path_ptr, path_len);
    if (!path) return 0;

    KlVideo *v = &g_vids[slot - 1];
    memset(v, 0, sizeof(*v));
    v->in_use = true;
    v->headless = (headless != 0);
    v->v_stream = -1;
    v->a_stream = -1;

    if (avformat_open_input(&v->fmt, path, NULL, NULL) < 0) {
        fprintf(stderr, "klotor: avformat_open_input failed for %s\n", path);
        free(path);
        kl_video_close(slot);
        return 0;
    }
    free(path);

    if (avformat_find_stream_info(v->fmt, NULL) < 0) {
        kl_video_close(slot);
        return 0;
    }

    v->v_stream = av_find_best_stream(v->fmt, AVMEDIA_TYPE_VIDEO, -1, -1, NULL, 0);
    if (v->v_stream < 0) {
        kl_video_close(slot);
        return 0;
    }

    AVStream *vs = v->fmt->streams[v->v_stream];
    const AVCodec *vc = avcodec_find_decoder(vs->codecpar->codec_id);
    if (!vc) {
        kl_video_close(slot);
        return 0;
    }
    v->vdec = avcodec_alloc_context3(vc);
    if (!v->vdec || avcodec_parameters_to_context(v->vdec, vs->codecpar) < 0 || avcodec_open2(v->vdec, vc, NULL) < 0) {
        kl_video_close(slot);
        return 0;
    }

    v->width = (uint32_t)v->vdec->width;
    v->height = (uint32_t)v->vdec->height;
    AVRational fr = av_guess_frame_rate(v->fmt, vs, NULL);
    if (fr.num > 0 && fr.den > 0) {
        v->fps_num = (uint32_t)fr.num;
        v->fps_den = (uint32_t)fr.den;
    } else {
        v->fps_num = 30;
        v->fps_den = 1;
    }

    v->sws = sws_getContext(
        v->vdec->width, v->vdec->height, v->vdec->pix_fmt,
        v->vdec->width, v->vdec->height, AV_PIX_FMT_RGBA,
        SWS_BILINEAR, NULL, NULL, NULL
    );
    if (!v->sws) {
        kl_video_close(slot);
        return 0;
    }

    /* Optional audio stream (Bink audio tracks decoded to S16 stereo -> OpenAL queue). */
    v->a_stream = av_find_best_stream(v->fmt, AVMEDIA_TYPE_AUDIO, -1, -1, NULL, 0);
    if (v->a_stream >= 0 && !v->headless && kl_audio_is_active()) {
        AVCodecParameters *ap = v->fmt->streams[v->a_stream]->codecpar;
        const AVCodec *ac = avcodec_find_decoder(ap->codec_id);
        if (ac) {
            v->adec = avcodec_alloc_context3(ac);
            if (v->adec && avcodec_parameters_to_context(v->adec, ap) >= 0 && avcodec_open2(v->adec, ac, NULL) >= 0) {
                v->audio_rate = (v->adec->sample_rate > 0) ? v->adec->sample_rate : 44100;
                v->audio_channels = 2;
#if LIBAVUTIL_VERSION_INT >= AV_VERSION_INT(57, 28, 100)
                AVChannelLayout out_layout = {0};
                av_channel_layout_default(&out_layout, v->audio_channels);
                AVChannelLayout in_layout = {0};
                if (v->adec->ch_layout.nb_channels > 0) {
                    av_channel_layout_copy(&in_layout, &v->adec->ch_layout);
                } else {
                    av_channel_layout_default(&in_layout, 2);
                }
                if (swr_alloc_set_opts2(&v->swr, &out_layout, AV_SAMPLE_FMT_S16, v->audio_rate,
                                        &in_layout, v->adec->sample_fmt, v->audio_rate, 0, NULL) >= 0
                    && swr_init(v->swr) >= 0) {
                    alGenSources(1, &v->al_src);
                    alGenBuffers(KL_VID_AL_BUFS, v->al_bufs);
                    alSourcei(v->al_src, AL_SOURCE_RELATIVE, AL_TRUE);
                    alSource3f(v->al_src, AL_POSITION, 0.0f, 0.0f, 0.0f);
                    alSourcef(v->al_src, AL_GAIN, 1.0f);
                    v->has_al_stream = true;
                }
                av_channel_layout_uninit(&out_layout);
                av_channel_layout_uninit(&in_layout);
#else
                int in_c = v->adec->channels > 0 ? v->adec->channels : 2;
                int64_t in_ch = v->adec->channel_layout ? (int64_t)v->adec->channel_layout : av_get_default_channel_layout(in_c);
                v->swr = swr_alloc_set_opts(NULL, AV_CH_LAYOUT_STEREO, AV_SAMPLE_FMT_S16, v->audio_rate,
                                            in_ch, v->adec->sample_fmt, v->audio_rate, 0, NULL);
                if (v->swr && swr_init(v->swr) >= 0) {
                    alGenSources(1, &v->al_src);
                    alGenBuffers(KL_VID_AL_BUFS, v->al_bufs);
                    alSourcei(v->al_src, AL_SOURCE_RELATIVE, AL_TRUE);
                    alSource3f(v->al_src, AL_POSITION, 0.0f, 0.0f, 0.0f);
                    alSourcef(v->al_src, AL_GAIN, 1.0f);
                    v->has_al_stream = true;
                }
#endif
            }
        }
    }

    v->pkt = av_packet_alloc();
    v->vframe = av_frame_alloc();
    v->aframe = av_frame_alloc();
    if (!v->pkt || !v->vframe || !v->aframe) {
        kl_video_close(slot);
        return 0;
    }

    return slot;
}

uint32_t kl_video_info(uint32_t handle, uint32_t *out_info, size_t out_len) {
    if (handle == 0 || handle > KL_MAX_VIDEOS || !out_info || out_len < 4) return 0;
    KlVideo *v = &g_vids[handle - 1];
    if (!v->in_use) return 0;
    out_info[0] = v->width;
    out_info[1] = v->height;
    out_info[2] = v->fps_num;
    out_info[3] = v->fps_den;
    return 1;
}

uint32_t kl_video_next_frame(uint32_t handle, uint8_t *out_rgba, size_t out_len) {
    if (handle == 0 || handle > KL_MAX_VIDEOS || !out_rgba) return 2;
    KlVideo *v = &g_vids[handle - 1];
    if (!v->in_use) return 2;
    size_t expected = (size_t)v->width * (size_t)v->height * 4;
    if (out_len < expected) return 2;

    while (true) {
        if (avcodec_receive_frame(v->vdec, v->vframe) == 0) {
            uint8_t *dst_data[4] = { out_rgba, NULL, NULL, NULL };
            int dst_linesize[4] = { (int)(v->width * 4), 0, 0, 0 };
            sws_scale(
                v->sws,
                (const uint8_t *const *)v->vframe->data,
                v->vframe->linesize,
                0,
                (int)v->height,
                dst_data,
                dst_linesize
            );
            return 1;
        }

        int r = av_read_frame(v->fmt, v->pkt);
        if (r < 0) {
            /* Flush video decoder once at EOF */
            avcodec_send_packet(v->vdec, NULL);
            if (avcodec_receive_frame(v->vdec, v->vframe) == 0) {
                uint8_t *dst_data[4] = { out_rgba, NULL, NULL, NULL };
                int dst_linesize[4] = { (int)(v->width * 4), 0, 0, 0 };
                sws_scale(
                    v->sws,
                    (const uint8_t *const *)v->vframe->data,
                    v->vframe->linesize,
                    0,
                    (int)v->height,
                    dst_data,
                    dst_linesize
                );
                return 1;
            }
            return 0; /* EOF */
        }

        if (v->pkt->stream_index == v->v_stream) {
            avcodec_send_packet(v->vdec, v->pkt);
        } else if (v->pkt->stream_index == v->a_stream && v->adec && v->has_al_stream) {
            if (avcodec_send_packet(v->adec, v->pkt) >= 0) {
                kl_video_pump_audio(v);
            }
        }
        av_packet_unref(v->pkt);
    }
}
