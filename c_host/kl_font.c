#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wconversion"
#endif

#define STB_TRUETYPE_IMPLEMENTATION
#include "third_party/stb_truetype.h"

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif

/*
 * Rasterize Latin-1 (codepoints 32..255) from a TTF/OTF buffer into an RGBA8
 * atlas (RGB = 255, A = antialiased coverage with 2x2 oversampling) and emit
 * normalized glyph metrics into `out_metrics`:
 *   [0] = ascent_px
 *   [1] = descent_px (negative)
 *   [2] = line_gap_px
 *   [3] = line_height_px
 *   [4 + cp * 9 + 0..8] = u0, v0, u1, v1, xoff, yoff, w, h, xadvance
 * Total floats required in `out_metrics`: 4 + 256 * 9 = 2308.
 */
uint32_t kl_gpu_rasterize_ttf_atlas(
    const uint8_t *ttf_data,
    size_t ttf_len,
    float pixel_height,
    uint32_t atlas_w,
    uint32_t atlas_h,
    uint8_t *out_rgba,
    size_t out_rgba_len,
    float *out_metrics,
    size_t out_metrics_len
) {
    if (!ttf_data || ttf_len < 64 || !out_rgba || !out_metrics) {
        return 0u;
    }
    if (pixel_height < 6.0f || pixel_height > 256.0f) {
        return 0u;
    }
    if (atlas_w < 64u || atlas_h < 64u || atlas_w > 4096u || atlas_h > 4096u) {
        return 0u;
    }
    size_t rgba_need = (size_t)atlas_w * (size_t)atlas_h * 4u;
    if (out_rgba_len < rgba_need || out_metrics_len < (4u + 256u * 9u)) {
        return 0u;
    }

    stbtt_fontinfo font;
    int offset = stbtt_GetFontOffsetForIndex(ttf_data, 0);
    if (offset < 0 || !stbtt_InitFont(&font, ttf_data, offset)) {
        return 0u;
    }

    size_t gray_bytes = (size_t)atlas_w * (size_t)atlas_h;
    uint8_t *gray = (uint8_t *)calloc(gray_bytes, 1u);
    if (!gray) {
        return 0u;
    }

    stbtt_packedchar packed[224];
    memset(packed, 0, sizeof(packed));

    stbtt_pack_context pc;
    if (!stbtt_PackBegin(&pc, gray, (int)atlas_w, (int)atlas_h, 0, 2, NULL)) {
        free(gray);
        return 0u;
    }
    unsigned int oversample = (pixel_height <= 28.0f) ? 2u : 1u;
    stbtt_PackSetOversampling(&pc, oversample, oversample);
    int ok = stbtt_PackFontRange(&pc, ttf_data, 0, pixel_height, 32, 224, packed);
    stbtt_PackEnd(&pc);

    if (!ok) {
        free(gray);
        return 0u;
    }

    for (size_t i = 0; i < gray_bytes; ++i) {
        out_rgba[i * 4u + 0u] = 255u;
        out_rgba[i * 4u + 1u] = 255u;
        out_rgba[i * 4u + 2u] = 255u;
        out_rgba[i * 4u + 3u] = gray[i];
    }
    free(gray);

    memset(out_metrics, 0, (4u + 256u * 9u) * sizeof(float));

    float scale = stbtt_ScaleForPixelHeight(&font, pixel_height);
    int ascent = 0, descent = 0, line_gap = 0;
    stbtt_GetFontVMetrics(&font, &ascent, &descent, &line_gap);
    float asc_px = (float)ascent * scale;
    float desc_px = (float)descent * scale;
    float gap_px = (float)line_gap * scale;
    out_metrics[0] = asc_px;
    out_metrics[1] = desc_px;
    out_metrics[2] = gap_px;
    out_metrics[3] = asc_px - desc_px + gap_px;

    float inv_w = 1.0f / (float)atlas_w;
    float inv_h = 1.0f / (float)atlas_h;

    for (int i = 0; i < 224; ++i) {
        int cp = 32 + i;
        const stbtt_packedchar *ch = &packed[i];
        float *dst = &out_metrics[4u + (size_t)cp * 9u];
        dst[0] = (float)ch->x0 * inv_w;
        dst[1] = (float)ch->y0 * inv_h;
        dst[2] = (float)ch->x1 * inv_w;
        dst[3] = (float)ch->y1 * inv_h;
        dst[4] = ch->xoff;
        dst[5] = ch->yoff;
        dst[6] = ch->xoff2 - ch->xoff;
        dst[7] = ch->yoff2 - ch->yoff;
        dst[8] = ch->xadvance;
    }

    return 1u;
}
