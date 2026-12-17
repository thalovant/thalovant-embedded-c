/*
 * The two compressed forms a hub decodes for uploaded audio, as encoders. No
 * allocation and no tables beyond the IMA step table (178 bytes).
 *
 *   mu-law  G.711, one byte a sample: half of 16-bit PCM.
 *   ADPCM   IMA, one stream from predictor 0 and step index 0, no headers,
 *           two samples a byte with the earlier one in the low nibble: a
 *           quarter of 16-bit PCM.
 *
 * Compress only for a hub whose announcement lists the codec
 * (thalovant_wake_verifier.mulaw / .adpcm in thalovant/wake_check.h);
 * otherwise send 16-bit PCM.
 */
#ifndef THALOVANT_AUDIO_CODEC_H
#define THALOVANT_AUDIO_CODEC_H

#include <stddef.h>
#include <stdint.h>

typedef enum {
    THALOVANT_AUDIO_PCM16 = 0,
    THALOVANT_AUDIO_MULAW = 1,
    THALOVANT_AUDIO_ADPCM = 2
} thalovant_audio_codec;

/* Encode `samples` samples into `out`, which holds `samples` bytes. Stateless:
 * a clip may be encoded in as many pieces as suits the caller. */
void thalovant_mulaw_encode(const int16_t *pcm, size_t samples, uint8_t *out);

/* One ADPCM encoder per message, kept across its pieces. */
typedef struct {
    int predictor; /* the sample the hub's decoder is at */
    int index;     /* the step index, 0 to 88 */
    int pending;   /* a low nibble waiting for its high one; -1: none */
} thalovant_adpcm;

void thalovant_adpcm_start(thalovant_adpcm *s);

/*
 * Encode `samples` samples into `out`, which needs room for (samples + 1) / 2
 * bytes; returns the bytes written. An odd sample waits for the next call, or
 * for thalovant_adpcm_flush().
 */
size_t thalovant_adpcm_encode(thalovant_adpcm *s, const int16_t *pcm, size_t samples, uint8_t *out);

/*
 * End the message: writes the waiting sample, if any, as one last byte and
 * returns 1, else returns 0. That byte's high nibble is 0, which a decoder
 * plays as one more sample a small step from the last.
 */
size_t thalovant_adpcm_flush(thalovant_adpcm *s, uint8_t *out);

#endif /* THALOVANT_AUDIO_CODEC_H */
