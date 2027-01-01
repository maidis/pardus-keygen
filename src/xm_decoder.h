#ifndef XM_DECODER_H
#define XM_DECODER_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct XmDecoder XmDecoder;

XmDecoder *xm_decoder_create(const void *data, size_t size, uint32_t sample_rate);
void xm_decoder_destroy(XmDecoder *dec);
void xm_decoder_render_i16(XmDecoder *dec, int16_t *out_stereo, size_t frames);
const char *xm_decoder_title(const XmDecoder *dec);

#ifdef __cplusplus
}
#endif

#endif /* XM_DECODER_H */
