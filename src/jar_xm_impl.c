/* Pure C11 wrapper around jar_xm.h with true seamless infinite looping. */
#define JAR_XM_IMPLEMENTATION
#include "jar_xm.h"
#include "xm_decoder.h"

#include <stdlib.h>
#include <string.h>

struct XmDecoder {
    jar_xm_context_t *ctx;
    uint8_t *mod_copy;
    size_t mod_size;
    uint32_t sample_rate;
    float *scratch;
    size_t scratch_frames;
};

static jar_xm_context_t *create_fresh_ctx(const uint8_t *data, size_t size, uint32_t sample_rate)
{
    jar_xm_context_t *ctx = NULL;
    if (jar_xm_create_context_safe(&ctx, (const char *)data, size, sample_rate) != 0 || !ctx) {
        return NULL;
    }
    /* Keep max_loop_count = 0 so jar_xm tracks loop_count without forcing silence. */
    jar_xm_set_max_loop_count(ctx, 0);
    return ctx;
}

XmDecoder *xm_decoder_create(const void *data, size_t size, uint32_t sample_rate)
{
    if (!data || size == 0 || sample_rate == 0) {
        return NULL;
    }

    uint8_t *copy = (uint8_t *)malloc(size);
    if (!copy) {
        return NULL;
    }
    memcpy(copy, data, size);

    jar_xm_context_t *ctx = create_fresh_ctx(copy, size, sample_rate);
    if (!ctx) {
        free(copy);
        return NULL;
    }

    XmDecoder *dec = (XmDecoder *)calloc(1, sizeof(XmDecoder));
    if (!dec) {
        jar_xm_free_context(ctx);
        free(copy);
        return NULL;
    }

    dec->ctx = ctx;
    dec->mod_copy = copy;
    dec->mod_size = size;
    dec->sample_rate = sample_rate;
    return dec;
}

void xm_decoder_destroy(XmDecoder *dec)
{
    if (!dec) {
        return;
    }
    if (dec->ctx) {
        jar_xm_free_context(dec->ctx);
    }
    free(dec->mod_copy);
    free(dec->scratch);
    free(dec);
}

void xm_decoder_render_i16(XmDecoder *dec, int16_t *out_stereo, size_t frames)
{
    if (!dec || !dec->ctx || !out_stereo || frames == 0) {
        return;
    }

    if (frames > dec->scratch_frames) {
        float *resized = (float *)realloc(dec->scratch, frames * 2u * sizeof(float));
        if (!resized) {
            return;
        }
        dec->scratch = resized;
        dec->scratch_frames = frames;
    }

    /* Render in small chunks so if the module finishes (e.g. fades global volume to 0
     * at the outro like hede.xm), we cleanly reinitialize the XM context immediately
     * so the next loop plays at full volume forever. */
    size_t rendered = 0;
    const size_t chunk_max = 512;
    while (rendered < frames) {
        const size_t chunk = (frames - rendered) > chunk_max ? chunk_max : (frames - rendered);
        jar_xm_generate_samples(dec->ctx, dec->scratch + (rendered * 2u), chunk);
        rendered += chunk;

        if (jar_xm_get_loop_count(dec->ctx) > 0) {
            jar_xm_context_t *restarted = create_fresh_ctx(dec->mod_copy, dec->mod_size, dec->sample_rate);
            if (restarted) {
                jar_xm_free_context(dec->ctx);
                dec->ctx = restarted;
            }
        }
    }

    const size_t total_samples = frames * 2u;
    for (size_t i = 0; i < total_samples; ++i) {
        float sample = dec->scratch[i] * 0.72f;
        if (sample > 1.0f) {
            sample = 1.0f;
        } else if (sample < -1.0f) {
            sample = -1.0f;
        }
        out_stereo[i] = (int16_t)(sample * 32767.0f);
    }
}

const char *xm_decoder_title(const XmDecoder *dec)
{
    if (!dec || !dec->ctx) {
        return "";
    }
    const char *name = jar_xm_get_module_name(dec->ctx);
    return name ? name : "";
}
