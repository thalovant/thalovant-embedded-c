/* The hub-confirmed wake word: announcement, check header, verdict, the wait. */
#include <stdint.h>
#include <string.h>

#include "harness.h"
#include "thalovant/wake_check.h"
#include "thalovant/wire.h"

static thalovant_json_tok toks[64];

static int verifier(const char *data, thalovant_wake_verifier *v)
{
    char frame[512];
    sprintf(frame, "{\"msg_type\":\"bus\",\"payload\":{\"type\":\"thalovant.wake.verifier\",\"data\":%s,\"context\":{}}}", data);
    return thalovant_wake_verifier_parse(frame, strlen(frame), toks, 64, v);
}

static int verdict(const char *data, thalovant_wake_verdict *v)
{
    char frame[512];
    sprintf(frame, "{\"msg_type\":\"bus\",\"payload\":{\"type\":\"thalovant.wake.verdict\",\"data\":%s,\"context\":{}}}", data);
    return thalovant_wake_verdict_parse(frame, strlen(frame), toks, 64, v);
}

static void announcements(void)
{
    thalovant_wake_verifier v;
    const char *other = "{\"msg_type\":\"bus\",\"payload\":{\"type\":\"speak\",\"data\":{\"utterance\":\"thalovant.wake.verifier\"}}}";
    CHECK_INT_EQ(verifier("{\"version\":1,\"word\":\"thalovant\",\"model\":\"x\",\"threshold\":0.5,\"max_ms\":4000,"
                          "\"codecs\":[\"mulaw\",\"adpcm\"],\"after_check\":true}", &v), THALOVANT_OK);
    CHECK_INT_EQ(v.version, 1);
    CHECK_STR_EQ(v.word, "thalovant");
    CHECK_INT_EQ(v.max_ms, 4000);
    CHECK(v.mulaw && v.adpcm && v.after_check);
    CHECK(thalovant_wake_verifier_confirms(&v, "thalovant"));
    CHECK(thalovant_wake_verifier_confirms(&v, "Hey Thalovant"));
    CHECK(!thalovant_wake_verifier_confirms(&v, "Okay Nabu"));
    CHECK(!thalovant_wake_verifier_confirms(&v, "Thalo"));
    CHECK(!thalovant_wake_verifier_confirms(&v, NULL));

    /* An older hub lists no codec and no after_check. */
    CHECK_INT_EQ(verifier("{\"version\":1,\"word\":\"thalovant\"}", &v), THALOVANT_OK);
    CHECK(!v.mulaw && !v.adpcm && !v.after_check && v.max_ms == 0);
    /* Codecs this library does not know are ignored; so are non-strings. */
    CHECK_INT_EQ(verifier("{\"version\":2,\"word\":\"zo\\u00e9\",\"codecs\":[\"opus\",7,{\"a\":[1]},\"adpcm\"]}", &v), THALOVANT_OK);
    CHECK(v.adpcm && !v.mulaw);
    CHECK_STR_EQ(v.word, "zo\xc3\xa9");

    CHECK_INT_EQ(verifier("{\"version\":0,\"word\":\"thalovant\"}", &v), THALOVANT_ERR_UNSUPPORTED);
    CHECK(!thalovant_wake_verifier_confirms(&v, "thalovant"));
    CHECK_INT_EQ(verifier("{\"word\":\"thalovant\"}", &v), THALOVANT_ERR_INVALID);
    CHECK_INT_EQ(verifier("{\"version\":1}", &v), THALOVANT_ERR_INVALID);
    CHECK_INT_EQ(verifier("{\"version\":1,\"word\":\"\"}", &v), THALOVANT_ERR_INVALID);
    CHECK_INT_EQ(v.version, 0);
    /* Another message that merely says the words is not an announcement. */
    CHECK_INT_EQ(thalovant_wake_verifier_parse(other, strlen(other), toks, 64, &v), THALOVANT_ERR_MISSING);
    {
        const char *hello = "{\"msg_type\":\"hello\",\"payload\":{\"type\":\"thalovant.wake.verifier\",\"data\":{\"version\":1,\"word\":\"thalovant\"}}}";
        CHECK_INT_EQ(thalovant_wake_verifier_parse(hello, strlen(hello), toks, 64, &v), THALOVANT_ERR_MISSING);
    }
    CHECK(thalovant_wake_verifier_parse("{", 1, toks, 64, &v) < 0);
    CHECK(thalovant_wake_verifier_parse(other, strlen(other), toks, 3, &v) < 0);
}

static void verdicts(void)
{
    thalovant_wake_verdict v;
    static const struct {
        const char *name;
        thalovant_wake_reason reason;
    } reasons[] = {
        {"no_verifier", THALOVANT_WAKE_REASON_NO_VERIFIER}, {"not_allowed", THALOVANT_WAKE_REASON_NOT_ALLOWED},
        {"audio_format", THALOVANT_WAKE_REASON_AUDIO_FORMAT}, {"clip_length", THALOVANT_WAKE_REASON_CLIP_LENGTH},
        {"rate", THALOVANT_WAKE_REASON_RATE}, {"busy", THALOVANT_WAKE_REASON_BUSY},
        {"error", THALOVANT_WAKE_REASON_ERROR}, {"something_new", THALOVANT_WAKE_REASON_OTHER},
    };
    char data[160];
    size_t i;
    CHECK_INT_EQ(verdict("{\"id\":\"7\",\"confirmed\":true,\"score\":0.987,\"audio_ms\":2000,\"ms\":32}", &v), THALOVANT_OK);
    CHECK(v.has_id && v.id == 7 && v.answer == THALOVANT_WAKE_CONFIRMED);
    CHECK_INT_EQ(v.score_permille, 987);
    CHECK_INT_EQ(v.reason, THALOVANT_WAKE_REASON_NONE);
    CHECK_INT_EQ(verdict("{\"id\":\"4294967295\",\"confirmed\":false,\"score\":0.0426}", &v), THALOVANT_OK);
    CHECK(v.has_id && v.id == UINT32_MAX && v.answer == THALOVANT_WAKE_REJECTED);
    CHECK_INT_EQ(v.score_permille, 43);
    CHECK_INT_EQ(verdict("{\"id\":\"1\",\"confirmed\":true,\"score\":1.0}", &v), THALOVANT_OK);
    CHECK_INT_EQ(v.score_permille, 1000);
    CHECK_INT_EQ(verdict("{\"id\":\"1\",\"confirmed\":true,\"score\":\"high\"}", &v), THALOVANT_OK);
    CHECK_INT_EQ(v.score_permille, -1);
    for (i = 0; i < sizeof(reasons) / sizeof(reasons[0]); i++) {
        sprintf(data, "{\"id\":\"3\",\"confirmed\":null,\"reason\":\"%s\"}", reasons[i].name);
        CHECK_INT_EQ(verdict(data, &v), THALOVANT_OK);
        CHECK(v.answer == THALOVANT_WAKE_NOT_SCORED && v.reason == reasons[i].reason);
    }
    CHECK_INT_EQ(verdict("{\"id\":\"3\",\"confirmed\":null}", &v), THALOVANT_OK);
    CHECK_INT_EQ(v.reason, THALOVANT_WAKE_REASON_NONE);
    /* An id that is not ours matches nothing. */
    CHECK_INT_EQ(verdict("{\"id\":\"4294967296\",\"confirmed\":true}", &v), THALOVANT_OK);
    CHECK(!v.has_id);
    CHECK_INT_EQ(verdict("{\"id\":\"7a\",\"confirmed\":true}", &v), THALOVANT_OK);
    CHECK(!v.has_id);
    CHECK_INT_EQ(verdict("{\"confirmed\":true}", &v), THALOVANT_OK);
    CHECK(!v.has_id);
    CHECK_INT_EQ(verdict("{\"id\":\"7\"}", &v), THALOVANT_ERR_INVALID);
    CHECK_INT_EQ(verdict("{\"id\":\"7\",\"confirmed\":1}", &v), THALOVANT_ERR_INVALID);
    CHECK_INT_EQ(verdict("{\"id\":\"7\",\"confirmed\":\"true\"}", &v), THALOVANT_ERR_INVALID);
}

/*
 * The three headers as the hub's own encoder writes them: get_bitstring() of
 * hivemind_bus_client 1.2.3a1 (bitstring 4.4.0), captured 2026-12-25 with
 *   get_bitstring(BINARY, payload=b"", compressed=False,
 *                 hivemeta={"lang": "fr-FR", "sample_rate": 16000,
 *                           "sample_width": 2, "wake_check": "7"},
 *                 binary_type=STT_AUDIO_TRANSCRIBE)
 * plus "codec": "mulaw" or "adpcm" in hivemeta for the other two. Its JSON was
 * written with separators=(",", ":"), as this library writes it: Python's
 * default puts a space after each, which the hub reads the same.
 */
static const uint8_t HEADER_PCM16[] = {
    0x09, 0x84, 0x67, 0xb2, 0x26, 0xc6, 0x16, 0xe6, 0x72, 0x23, 0xa2, 0x26, 0x67, 0x22, 0xd4, 0x65,
    0x22, 0x22, 0xc2, 0x27, 0x36, 0x16, 0xd7, 0x06, 0xc6, 0x55, 0xf7, 0x26, 0x17, 0x46, 0x52, 0x23,
    0xa3, 0x13, 0x63, 0x03, 0x03, 0x02, 0xc2, 0x27, 0x36, 0x16, 0xd7, 0x06, 0xc6, 0x55, 0xf7, 0x76,
    0x96, 0x47, 0x46, 0x82, 0x23, 0xa3, 0x22, 0xc2, 0x27, 0x76, 0x16, 0xb6, 0x55, 0xf6, 0x36, 0x86,
    0x56, 0x36, 0xb2, 0x23, 0xa2, 0x23, 0x72, 0x27, 0xd4
};
static const uint8_t HEADER_MULAW[] = {
    0x09, 0x85, 0x67, 0xb2, 0x26, 0xc6, 0x16, 0xe6, 0x72, 0x23, 0xa2, 0x26, 0x67, 0x22, 0xd4, 0x65,
    0x22, 0x22, 0xc2, 0x27, 0x36, 0x16, 0xd7, 0x06, 0xc6, 0x55, 0xf7, 0x26, 0x17, 0x46, 0x52, 0x23,
    0xa3, 0x13, 0x63, 0x03, 0x03, 0x02, 0xc2, 0x27, 0x36, 0x16, 0xd7, 0x06, 0xc6, 0x55, 0xf7, 0x76,
    0x96, 0x47, 0x46, 0x82, 0x23, 0xa3, 0x22, 0xc2, 0x27, 0x76, 0x16, 0xb6, 0x55, 0xf6, 0x36, 0x86,
    0x56, 0x36, 0xb2, 0x23, 0xa2, 0x23, 0x72, 0x22, 0xc2, 0x26, 0x36, 0xf6, 0x46, 0x56, 0x32, 0x23,
    0xa2, 0x26, 0xd7, 0x56, 0xc6, 0x17, 0x72, 0x27, 0xd4
};
static const uint8_t HEADER_ADPCM[] = {
    0x09, 0x85, 0x67, 0xb2, 0x26, 0xc6, 0x16, 0xe6, 0x72, 0x23, 0xa2, 0x26, 0x67, 0x22, 0xd4, 0x65,
    0x22, 0x22, 0xc2, 0x27, 0x36, 0x16, 0xd7, 0x06, 0xc6, 0x55, 0xf7, 0x26, 0x17, 0x46, 0x52, 0x23,
    0xa3, 0x13, 0x63, 0x03, 0x03, 0x02, 0xc2, 0x27, 0x36, 0x16, 0xd7, 0x06, 0xc6, 0x55, 0xf7, 0x76,
    0x96, 0x47, 0x46, 0x82, 0x23, 0xa3, 0x22, 0xc2, 0x27, 0x76, 0x16, 0xb6, 0x55, 0xf6, 0x36, 0x86,
    0x56, 0x36, 0xb2, 0x23, 0xa2, 0x23, 0x72, 0x22, 0xc2, 0x26, 0x36, 0xf6, 0x46, 0x56, 0x32, 0x23,
    0xa2, 0x26, 0x16, 0x47, 0x06, 0x36, 0xd2, 0x27, 0xd4
};

static void header_is(const thalovant_wake_verifier *v, thalovant_audio_codec codec, const char *expected,
                      const uint8_t *captured, size_t captured_len)
{
    uint8_t out[300];
    char metadata[256];
    size_t len = 0;
    thalovant_wire_binary_payload parsed;
    CHECK_INT_EQ(thalovant_wake_check_header(v, 7, "fr-FR", codec, out, sizeof(out), &len), THALOVANT_OK);
    CHECK_INT_EQ(len, captured_len);
    CHECK(len == captured_len && memcmp(out, captured, captured_len) == 0);
    CHECK_INT_EQ(thalovant_wire_binary_payload_parse(out, len, metadata, sizeof(metadata), &parsed), THALOVANT_OK);
    CHECK_INT_EQ(parsed.bin_type, THALOVANT_HM_BIN_STT_AUDIO_TRANSCRIBE);
    CHECK_INT_EQ(parsed.payload_len, 0);
    CHECK_STR_EQ(metadata, expected);
}

static void headers(void)
{
    thalovant_wake_verifier both, plain, none;
    uint8_t out[300];
    size_t len = 0;
    memset(&none, 0, sizeof(none));
    CHECK_INT_EQ(verifier("{\"version\":1,\"word\":\"thalovant\",\"codecs\":[\"mulaw\",\"adpcm\"]}", &both), THALOVANT_OK);
    CHECK_INT_EQ(verifier("{\"version\":1,\"word\":\"thalovant\"}", &plain), THALOVANT_OK);
    header_is(&both, THALOVANT_AUDIO_PCM16, "{\"lang\":\"fr-FR\",\"sample_rate\":16000,\"sample_width\":2,\"wake_check\":\"7\"}",
              HEADER_PCM16, sizeof(HEADER_PCM16));
    header_is(&both, THALOVANT_AUDIO_MULAW, "{\"lang\":\"fr-FR\",\"sample_rate\":16000,\"sample_width\":2,\"wake_check\":\"7\",\"codec\":\"mulaw\"}",
              HEADER_MULAW, sizeof(HEADER_MULAW));
    header_is(&both, THALOVANT_AUDIO_ADPCM, "{\"lang\":\"fr-FR\",\"sample_rate\":16000,\"sample_width\":2,\"wake_check\":\"7\",\"codec\":\"adpcm\"}",
              HEADER_ADPCM, sizeof(HEADER_ADPCM));
    header_is(&plain, THALOVANT_AUDIO_PCM16, "{\"lang\":\"fr-FR\",\"sample_rate\":16000,\"sample_width\":2,\"wake_check\":\"7\"}",
              HEADER_PCM16, sizeof(HEADER_PCM16));
    /* A codec the hub did not list is not sent. */
    CHECK_INT_EQ(thalovant_wake_check_header(&plain, 7, "fr-FR", THALOVANT_AUDIO_MULAW, out, sizeof(out), &len), THALOVANT_ERR_UNSUPPORTED);
    CHECK_INT_EQ(thalovant_wake_check_header(&plain, 7, "fr-FR", THALOVANT_AUDIO_ADPCM, out, sizeof(out), &len), THALOVANT_ERR_UNSUPPORTED);
    /* A hub that announced nothing is not asked. */
    CHECK_INT_EQ(thalovant_wake_check_header(&none, 7, "fr-FR", THALOVANT_AUDIO_PCM16, out, sizeof(out), &len), THALOVANT_ERR_INVALID);
    CHECK_INT_EQ(thalovant_wake_check_header(&both, 7, "fr\",\"x", THALOVANT_AUDIO_PCM16, out, sizeof(out), &len), THALOVANT_ERR_INVALID);
    CHECK_INT_EQ(thalovant_wake_check_header(&both, 7, "", THALOVANT_AUDIO_PCM16, out, sizeof(out), &len), THALOVANT_ERR_INVALID);
    CHECK_INT_EQ(thalovant_wake_check_header(&both, 7, "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", THALOVANT_AUDIO_PCM16, out, sizeof(out), &len), THALOVANT_ERR_INVALID);
    CHECK_INT_EQ(thalovant_wake_check_header(&both, 7, "fr-FR", THALOVANT_AUDIO_PCM16, out, 8, &len), THALOVANT_ERR_NOMEM);
}

static void waits(void)
{
    thalovant_wake_wait w;
    thalovant_wake_verdict yes, no, unscored, other;
    CHECK_INT_EQ(verdict("{\"id\":\"9\",\"confirmed\":true}", &yes), THALOVANT_OK);
    CHECK_INT_EQ(verdict("{\"id\":\"9\",\"confirmed\":false}", &no), THALOVANT_OK);
    CHECK_INT_EQ(verdict("{\"id\":\"9\",\"confirmed\":null,\"reason\":\"busy\"}", &unscored), THALOVANT_OK);
    CHECK_INT_EQ(verdict("{\"id\":\"8\",\"confirmed\":false}", &other), THALOVANT_OK);
    thalovant_wake_wait_init(&w, 0, 0, 0);
    CHECK_INT_EQ(thalovant_wake_wait_poll(&w, 99999), THALOVANT_WAKE_WAIT);

    thalovant_wake_wait_begin(&w, 9, 1000);
    CHECK_INT_EQ(thalovant_wake_wait_verdict(&w, &other), THALOVANT_WAKE_WAIT);
    CHECK_INT_EQ(thalovant_wake_wait_verdict(&w, &yes), THALOVANT_WAKE_OPEN);
    /* Decided once: a second copy, or a late one, changes nothing. */
    CHECK_INT_EQ(thalovant_wake_wait_verdict(&w, &no), THALOVANT_WAKE_WAIT);

    thalovant_wake_wait_begin(&w, 9, 1000);
    CHECK_INT_EQ(thalovant_wake_wait_verdict(&w, &no), THALOVANT_WAKE_CLOSE);
    thalovant_wake_wait_begin(&w, 9, 1000);
    CHECK_INT_EQ(thalovant_wake_wait_verdict(&w, &unscored), THALOVANT_WAKE_ALONE);

    /* The deadline, with the clip out early. */
    thalovant_wake_wait_begin(&w, 9, 1000);
    thalovant_wake_wait_sent(&w, 1200);
    CHECK_INT_EQ(thalovant_wake_wait_poll(&w, 1999), THALOVANT_WAKE_WAIT);
    CHECK_INT_EQ(thalovant_wake_wait_poll(&w, 2000), THALOVANT_WAKE_ALONE);
    CHECK_INT_EQ(thalovant_wake_wait_poll(&w, 2001), THALOVANT_WAKE_WAIT);
    /* A slow upload: the hub gets its time from the last byte out. */
    thalovant_wake_wait_begin(&w, 9, 1000);
    CHECK_INT_EQ(thalovant_wake_wait_poll(&w, 2500), THALOVANT_WAKE_WAIT);
    thalovant_wake_wait_sent(&w, 2600);
    CHECK_INT_EQ(thalovant_wake_wait_poll(&w, 3199), THALOVANT_WAKE_WAIT);
    CHECK_INT_EQ(thalovant_wake_wait_poll(&w, 3200), THALOVANT_WAKE_ALONE);
    /* A clip that never leaves: the cap. */
    thalovant_wake_wait_begin(&w, 9, 1000);
    CHECK_INT_EQ(thalovant_wake_wait_poll(&w, 3499), THALOVANT_WAKE_WAIT);
    CHECK_INT_EQ(thalovant_wake_wait_poll(&w, 3500), THALOVANT_WAKE_ALONE);
    /* The link dropped. */
    thalovant_wake_wait_begin(&w, 9, 1000);
    CHECK_INT_EQ(thalovant_wake_wait_abandon(&w), THALOVANT_WAKE_ALONE);
    CHECK_INT_EQ(thalovant_wake_wait_abandon(&w), THALOVANT_WAKE_WAIT);
    /* The clock wraps. */
    thalovant_wake_wait_begin(&w, 9, UINT32_MAX - 100);
    thalovant_wake_wait_sent(&w, UINT32_MAX - 50);
    CHECK_INT_EQ(thalovant_wake_wait_poll(&w, 500), THALOVANT_WAKE_WAIT);
    CHECK_INT_EQ(thalovant_wake_wait_poll(&w, 899), THALOVANT_WAKE_ALONE);
}

void tlv_test_wake_check(void)
{
    announcements();
    verdicts();
    headers();
    waits();
}
