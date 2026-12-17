/* See include/thalovant/audio_codec.h. */
#include "thalovant/audio_codec.h"

void thalovant_mulaw_encode(const int16_t *pcm, size_t samples, uint8_t *out)
{
    size_t i;
    for (i = 0; i < samples; i++) {
        long magnitude = pcm[i];
        int sign = 0, exponent = 7;
        long bit;
        if (magnitude < 0) {
            magnitude = -magnitude;
            sign = 0x80;
        }
        if (magnitude > 32635) magnitude = 32635;
        magnitude += 0x84;
        for (bit = 0x4000; exponent > 0 && !(magnitude & bit); bit >>= 1) exponent--;
        out[i] = (uint8_t)~(sign | (exponent << 4) | (int)((magnitude >> (exponent + 3)) & 0x0F));
    }
}

static const int16_t IMA_STEPS[89] = {
    7,     8,     9,     10,    11,    12,    13,    14,    16,    17,    19,    21,    23,
    25,    28,    31,    34,    37,    41,    45,    50,    55,    60,    66,    73,    80,
    88,    97,    107,   118,   130,   143,   157,   173,   190,   209,   230,   253,   279,
    307,   337,   371,   408,   449,   494,   544,   598,   658,   724,   796,   876,   963,
    1060,  1166,  1282,  1411,  1552,  1707,  1878,  2066,  2272,  2499,  2749,  3024,  3327,
    3660,  4026,  4428,  4871,  5358,  5894,  6484,  7132,  7845,  8630,  9493,  10442, 11487,
    12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
static const int8_t IMA_INDEX[8] = {-1, -1, -1, -1, 2, 4, 6, 8};

void thalovant_adpcm_start(thalovant_adpcm *s)
{
    s->predictor = 0;
    s->index = 0;
    s->pending = -1;
}

/* One sample's 4-bit code. The predictor and the step index move exactly as
 * the decoder's will. */
static int adpcm_code(thalovant_adpcm *s, int sample)
{
    long step = IMA_STEPS[s->index];
    long diff = (long)sample - s->predictor;
    long moved = step >> 3;
    long p;
    int code = 0, index;
    if (diff < 0) {
        code = 8;
        diff = -diff;
    }
    if (diff >= step) {
        code |= 4;
        diff -= step;
        moved += step;
    }
    if (diff >= step >> 1) {
        code |= 2;
        diff -= step >> 1;
        moved += step >> 1;
    }
    if (diff >= step >> 2) {
        code |= 1;
        moved += step >> 2;
    }
    p = (code & 8) ? s->predictor - moved : s->predictor + moved;
    s->predictor = (int)(p > 32767 ? 32767 : p < -32768 ? -32768 : p);
    index = s->index + IMA_INDEX[code & 7];
    s->index = index < 0 ? 0 : index > 88 ? 88 : index;
    return code;
}

size_t thalovant_adpcm_encode(thalovant_adpcm *s, const int16_t *pcm, size_t samples, uint8_t *out)
{
    size_t i, n = 0;
    for (i = 0; i < samples; i++) {
        int code = adpcm_code(s, pcm[i]);
        if (s->pending < 0) {
            s->pending = code;
        } else {
            out[n++] = (uint8_t)(s->pending | (code << 4));
            s->pending = -1;
        }
    }
    return n;
}

size_t thalovant_adpcm_flush(thalovant_adpcm *s, uint8_t *out)
{
    if (s->pending < 0) return 0;
    out[0] = (uint8_t)s->pending;
    s->pending = -1;
    return 1;
}
