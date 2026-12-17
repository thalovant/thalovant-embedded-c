/*
 * The upload codecs, round-tripped against the hub's decoder: the vectors hold
 * what that decoder returned for these encoders' output
 * (fixtures/wake-codec-vectors.h).
 */
#include <stdint.h>
#include <string.h>

#include "fixtures/wake-codec-vectors.h"
#include "harness.h"
#include "thalovant/audio_codec.h"

#define N 480

/* Triangle waves at three levels, the loudest clipping, over a little noise. */
static void signal_of(int16_t *pcm)
{
    unsigned long seed = 12345;
    int i;
    for (i = 0; i < N; i++) {
        int period = 12 + i / 16, phase = i % period;
        long tri = (long)(phase < period / 2 ? phase : period - phase) * 40000L / period - 10000L;
        long amp = i < 160 ? 1 : i < 320 ? 8 : 24;
        long v;
        seed = (seed * 1103515245UL + 12345UL) & 0x7fffffffUL;
        v = tri * amp / 8 + (long)(seed % 601) - 300;
        if (v > 32767) v = 32767;
        if (v < -32768) v = -32768;
        pcm[i] = (int16_t)v;
    }
}

void tlv_test_audio_codec(void)
{
    int16_t pcm[N];
    uint8_t out[N];
    thalovant_adpcm state;
    size_t i, n;
    int wrong = 0;

    signal_of(pcm);

    /* mu-law: the bytes, and what the hub hears of them. */
    thalovant_mulaw_encode(pcm, N, out);
    CHECK(memcmp(out, tlv_mulaw_bytes, N) == 0);
    for (i = 0; i < N; i++) {
        long x = pcm[i], y = tlv_mulaw_hub_samples[i];
        long off = x > y ? x - y : y - x;
        long allowed = (x < 0 ? -x : x) / 16 + 16;
        if (x > 32124 || x < -32124) allowed = 700;
        if (off > allowed) wrong++;
    }
    CHECK_INT_EQ(wrong, 0);
    /* Every value the hub can decode encodes back to its own byte (the two
     * zeros share 0xFF). */
    wrong = 0;
    for (i = 0; i < 256; i++) {
        int16_t one = tlv_mulaw_hub_codewords[i];
        uint8_t byte;
        thalovant_mulaw_encode(&one, 1, &byte);
        if (byte != (i == 0x7F ? 0xFF : i)) wrong++;
    }
    CHECK_INT_EQ(wrong, 0);

    /* ADPCM: the bytes, whole. */
    thalovant_adpcm_start(&state);
    n = thalovant_adpcm_encode(&state, pcm, N, out);
    CHECK_INT_EQ(n, N / 2);
    CHECK_INT_EQ(thalovant_adpcm_flush(&state, out + n), 0);
    CHECK(memcmp(out, tlv_adpcm_bytes, N / 2) == 0);

    /* After every sample the encoder is exactly where the hub's decoder is. */
    thalovant_adpcm_start(&state);
    wrong = 0;
    for (i = 0; i < N; i++) {
        thalovant_adpcm_encode(&state, pcm + i, 1, out);
        if (state.predictor != tlv_adpcm_hub_samples[i]) wrong++;
    }
    CHECK_INT_EQ(wrong, 0);

    /* In pieces of any size, odd ones included, the bytes are the same. */
    thalovant_adpcm_start(&state);
    n = 0;
    for (i = 0; i < N;) {
        size_t piece = 1 + (i * 7) % 61;
        if (piece > N - i) piece = N - i;
        n += thalovant_adpcm_encode(&state, pcm + i, piece, out + n);
        i += piece;
    }
    n += thalovant_adpcm_flush(&state, out + n);
    CHECK_INT_EQ(n, N / 2);
    CHECK(memcmp(out, tlv_adpcm_bytes, N / 2) == 0);

    /* An odd clip ends with one byte whose high nibble is 0. */
    thalovant_adpcm_start(&state);
    n = thalovant_adpcm_encode(&state, pcm, 5, out);
    CHECK_INT_EQ(n, 2);
    CHECK_INT_EQ(thalovant_adpcm_flush(&state, out + n), 1);
    CHECK_INT_EQ(out[2], tlv_adpcm_bytes[2] & 0x0F);
    CHECK_INT_EQ(thalovant_adpcm_flush(&state, out + n), 0);
}
