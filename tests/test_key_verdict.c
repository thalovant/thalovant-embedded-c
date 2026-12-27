/* What the hub made of the device's key, and when to tell the person. */
#include <stdint.h>

#include "harness.h"
#include "thalovant/key_verdict.h"
#include "thalovant/noise.h"

static thalovant_key_verdict closed(thalovant_key_verdict now, int code, const char *reason)
{
    return thalovant_key_on_close(now, code, reason, reason != NULL ? strlen(reason) : 0);
}

static void accepted(void)
{
    CHECK_INT_EQ(thalovant_key_after_handshake(THALOVANT_NOISE_KK), THALOVANT_KEY_ACCEPTED);
    CHECK_INT_EQ(thalovant_key_after_handshake(THALOVANT_NOISE_XX), THALOVANT_KEY_WAITING);
    CHECK_INT_EQ(thalovant_key_on_frame(THALOVANT_KEY_WAITING), THALOVANT_KEY_ACCEPTED);
    CHECK_INT_EQ(thalovant_key_on_quiet(THALOVANT_KEY_WAITING, THALOVANT_KEY_VERDICT_MS - 1), THALOVANT_KEY_WAITING);
    CHECK_INT_EQ(thalovant_key_on_quiet(THALOVANT_KEY_WAITING, THALOVANT_KEY_VERDICT_MS), THALOVANT_KEY_ACCEPTED);
    CHECK_INT_EQ(thalovant_key_on_quiet(THALOVANT_KEY_WAITING, UINT32_MAX), THALOVANT_KEY_ACCEPTED);
    /* Neither a frame nor the time accepts a handshake that has not ended. */
    CHECK_INT_EQ(thalovant_key_on_frame(THALOVANT_KEY_NONE), THALOVANT_KEY_NONE);
    CHECK_INT_EQ(thalovant_key_on_quiet(THALOVANT_KEY_NONE, 60000), THALOVANT_KEY_NONE);
}

static void closes(void)
{
    static const thalovant_key_verdict open[] = {THALOVANT_KEY_NONE, THALOVANT_KEY_WAITING};
    static const int lost[] = {1001, 1002, THALOVANT_CLOSE_ABNORMAL, 1009, 1011, 1012, 1013, 4003, 0, -1};
    size_t i, k;
    for (i = 0; i < 2; i++) {
        /* The hub names the reason, or not: 1008 is a refusal. */
        CHECK_INT_EQ(closed(open[i], 1008, "client Noise static key contradicts the pinned key"), THALOVANT_KEY_REFUSED);
        CHECK_INT_EQ(closed(open[i], 1008, "invalid api key"), THALOVANT_KEY_REFUSED);
        CHECK_INT_EQ(closed(open[i], 1008, "invalid message"), THALOVANT_KEY_REFUSED);
        CHECK_INT_EQ(closed(open[i], 1008, NULL), THALOVANT_KEY_REFUSED);
        /* But for the one that is not about the key. */
        CHECK_INT_EQ(closed(open[i], 1008, "too many failed handshakes"), THALOVANT_KEY_LATER);
        CHECK_INT_EQ(closed(open[i], 1008, "too many failed handshakes, wait"), THALOVANT_KEY_LATER);
        CHECK_INT_EQ(closed(open[i], 1008, "too many failed handshake"), THALOVANT_KEY_REFUSED);
        /* The length bounds the read. */
        CHECK_INT_EQ(thalovant_key_on_close(open[i], 1008, "too many failed handshakes", 8), THALOVANT_KEY_REFUSED);
        CHECK_INT_EQ(closed(open[i], 1000, NULL), THALOVANT_KEY_UNSAID);
        CHECK_INT_EQ(closed(open[i], THALOVANT_CLOSE_NO_STATUS, NULL), THALOVANT_KEY_UNSAID);
        /* A hub that stops, breaks or lost its database refuses nobody. */
        for (k = 0; k < sizeof(lost) / sizeof(lost[0]); k++) CHECK_INT_EQ(closed(open[i], lost[k], NULL), THALOVANT_KEY_LOST);
    }
}

/* A verdict that is in stays: whatever comes after it is another event. */
static void settled(void)
{
    static const int codes[] = {1000, 1001, 1005, 1006, 1008, 1011};
    int v;
    size_t i;
    for (v = THALOVANT_KEY_LOST; v <= THALOVANT_KEY_LATER; v++) {
        for (i = 0; i < sizeof(codes) / sizeof(codes[0]); i++) CHECK_INT_EQ(closed((thalovant_key_verdict)v, codes[i], NULL), v);
        CHECK_INT_EQ(thalovant_key_on_frame((thalovant_key_verdict)v), v);
        CHECK_INT_EQ(thalovant_key_on_quiet((thalovant_key_verdict)v, 5000), v);
    }
}

static void close_frames(void)
{
    static const uint8_t refused[] = {0x03, 0xf0, 'n', 'o'}, bare[] = {0x03, 0xe8}, high[] = {0x0f, 0xa3};
    const char *reason = "x";
    size_t len = 9;
    CHECK_INT_EQ(thalovant_close_code(refused, sizeof(refused), &reason, &len), 1008);
    CHECK(reason == (const char *)refused + 2 && len == 2);
    CHECK_INT_EQ(thalovant_close_code(bare, sizeof(bare), &reason, &len), 1000);
    CHECK(reason == NULL && len == 0);
    CHECK_INT_EQ(thalovant_close_code(high, sizeof(high), NULL, NULL), 4003);
    CHECK_INT_EQ(thalovant_close_code(refused, 1, &reason, &len), THALOVANT_CLOSE_NO_STATUS);
    CHECK_INT_EQ(thalovant_close_code(NULL, 0, &reason, &len), THALOVANT_CLOSE_NO_STATUS);
    CHECK_INT_EQ(thalovant_close_code(NULL, 4, &reason, &len), THALOVANT_CLOSE_NO_STATUS);
    CHECK(reason == NULL && len == 0);
}

static void answered(void)
{
    CHECK(!thalovant_key_hub_answered(THALOVANT_KEY_NONE) && !thalovant_key_hub_answered(THALOVANT_KEY_WAITING));
    CHECK(!thalovant_key_hub_answered(THALOVANT_KEY_LOST));
    CHECK(thalovant_key_hub_answered(THALOVANT_KEY_ACCEPTED) && thalovant_key_hub_answered(THALOVANT_KEY_REFUSED));
    CHECK(thalovant_key_hub_answered(THALOVANT_KEY_UNSAID) && thalovant_key_hub_answered(THALOVANT_KEY_LATER));
}

static void told(void)
{
    static const thalovant_key_verdict over[] = {THALOVANT_KEY_NONE, THALOVANT_KEY_WAITING, THALOVANT_KEY_LOST,
                                                 THALOVANT_KEY_ACCEPTED};
    thalovant_key_refusals r = {false, 0};
    size_t i;
    int n;
    CHECK(thalovant_key_refused_after(&r, THALOVANT_KEY_REFUSED));
    /* Refused, dialled again and told to slow down: still refused. */
    CHECK(thalovant_key_refused_after(&r, THALOVANT_KEY_LATER) && thalovant_key_refused_after(&r, THALOVANT_KEY_LATER));
    for (i = 0; i < sizeof(over) / sizeof(over[0]); i++) {
        CHECK(thalovant_key_refused_after(&r, THALOVANT_KEY_REFUSED));
        CHECK(!thalovant_key_refused_after(&r, over[i]));
        CHECK(!thalovant_key_refused_after(&r, THALOVANT_KEY_LATER)); /* too many tries alone refuses nobody */
        /* One quiet close may be a restart; two in a row are a refusal, however many follow. */
        CHECK(!thalovant_key_refused_after(&r, THALOVANT_KEY_UNSAID));
        CHECK(!thalovant_key_refused_after(&r, over[i]));
        CHECK(!thalovant_key_refused_after(&r, THALOVANT_KEY_UNSAID));
        for (n = 0; n < 300; n++) CHECK(thalovant_key_refused_after(&r, THALOVANT_KEY_UNSAID));
    }
    /* After a named refusal one quiet close does not take it back. */
    CHECK(thalovant_key_refused_after(&r, THALOVANT_KEY_REFUSED) && thalovant_key_refused_after(&r, THALOVANT_KEY_UNSAID));
    CHECK(!thalovant_key_refused_after(NULL, THALOVANT_KEY_REFUSED));
}

void tlv_test_key_verdict(void)
{
    accepted();
    closes();
    settled();
    close_frames();
    answered();
    told();
}
