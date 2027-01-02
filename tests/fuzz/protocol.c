/* Network-free libFuzzer entry point; no fuzzer dependency in the library. */
#include <assert.h>
#include <stdint.h>
#include <string.h>

#include "thalovant/key_verdict.h"
#include "thalovant/thalovant.h"
#include "thalovant/volume.h"
#include "thalovant/transcript.h"

static bool keep_walking(const thalovant_hub_fallback *fallback, void *user)
{
    (void)fallback;
    (void)user;
    return true;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    thalovant_json_tok tokens[128];
    const char *json = (const char *)data;
    char text[1024];
    uint8_t bytes[1024];
    size_t cap = size == 0 ? 0 : data[0];
    int count = thalovant_json_parse(json, size, tokens, 128);
    if (count > 0) {
        for (int i = 0; i < count; i++) {
            long number;
            (void)thalovant_json_as_string(json, &tokens[i], text, cap);
            (void)thalovant_json_as_int(json, &tokens[i], &number);
            (void)thalovant_json_as_bool(json, &tokens[i], false);
            (void)thalovant_json_is_truthy(json, &tokens[i]);
        }
    }
    thalovant_json_tok root;
    if (thalovant_json_scan(json, size, 0, &root) >= 0) {
        if (root.type == THALOVANT_JSON_ARRAY) {
            size_t cursor = 0;
            thalovant_json_tok elem;
            while (thalovant_json_scan_next(json, &root, &cursor, &elem) == 1) {
                (void)thalovant_json_as_string(json, &elem, text, cap);
            }
        } else if (root.type == THALOVANT_JSON_OBJECT) {
            thalovant_json_tok value;
            (void)thalovant_json_scan_key(json, &root, "data", &value);
        }
    }
    thalovant_identity identity;
    thalovant_wire_frame frame;
    thalovant_ask_event ask;
    thalovant_intent_event intents;
    (void)thalovant_identity_parse(json, size, &identity);
    (void)thalovant_wire_parse(json, size, &frame);
    (void)thalovant_ask_classify(json, size, "fuzz-request", &ask);
    (void)thalovant_ask_audio_decode(json, size, NULL, text, sizeof(text), bytes, cap);
    (void)thalovant_ask_event_language(json, size, NULL, text, cap);
    char pattern[1024];
    size_t pattern_len = size < sizeof(pattern) - 1 ? size : sizeof(pattern) - 1;
    memcpy(pattern, data, pattern_len);
    pattern[pattern_len] = '\0';
    (void)thalovant_speakable(pattern, NULL, 0, text, cap);
    (void)thalovant_wire_ws_url(pattern, "key", text, cap);
    (void)thalovant_wire_ws_url_allow_cleartext(pattern, "key", text, cap);
    thalovant_location location = {pattern, NULL, NULL, NULL, false, 0, 0};
    (void)thalovant_build_location(&location, text, cap);
    thalovant_ask_request request = {"fuzz", NULL, "session", NULL, "request"};
    thalovant_ask_hints hints = {NULL, pattern, NULL};
    (void)thalovant_ask_build_frame_with_hints(&request, &hints, text, cap);
    if (thalovant_intent_classify(json, size, "fuzz-request", &intents) == THALOVANT_OK) {
        (void)thalovant_skills_fallbacks(&intents, keep_walking, NULL);
    }
    /* Canonical form is a fixed point: canonicalizing it again changes nothing. */
    char canonical[1024];
    char again[1024];
    int canon_len = thalovant_json_canonicalize(json, size, tokens, 128, canonical, sizeof(canonical));
    if (canon_len >= 0) {
        int again_len = thalovant_json_canonicalize(canonical, (size_t)canon_len, tokens, 128, again,
                                                    sizeof(again));
        assert(again_len == canon_len && memcmp(canonical, again, (size_t)canon_len) == 0);
    }
    (void)thalovant_json_canonicalize(json, size, tokens, 128, canonical, cap);
    /* BINARY payload messages: any bytes in, and a header round trip. */
    thalovant_wire_binary_payload payload;
    (void)thalovant_wire_binary_payload_parse(data, size, text, cap, &payload);
    size_t meta_len = size > 1 ? size - 1 : 0;
    if (meta_len > THALOVANT_HM_BIN_METADATA_MAX) {
        meta_len = THALOVANT_HM_BIN_METADATA_MAX;
    }
    size_t header_len = 0;
    unsigned bin_type = size > 0 ? data[0] & 0x0Fu : 0;
    if (thalovant_wire_binary_payload_header(size > 1 ? json + 1 : NULL, meta_len, bin_type, bytes,
                                             sizeof(bytes), &header_len) == THALOVANT_OK) {
        int rc = thalovant_wire_binary_payload_parse(bytes, header_len, text, sizeof(text), &payload);
        assert(rc == THALOVANT_OK && payload.bin_type == bin_type &&
               payload.metadata_len == meta_len && payload.payload_len == 0 &&
               memcmp(text, data + 1, meta_len) == 0);
    }
    /* The wake check's two messages: any bytes in, the fields within bounds. */
    thalovant_wake_verifier verifier;
    int announced = thalovant_wake_verifier_parse(json, size, tokens, 128, &verifier);
    assert(memchr(verifier.word, 0, sizeof(verifier.word)) != NULL &&
           memchr(verifier.model, 0, sizeof(verifier.model)) != NULL);
    if (announced == THALOVANT_OK) {
        size_t check_len = 0;
        assert(thalovant_json_mentions(json, size, "ver") || memchr(data, '\\', size) != NULL);
        assert(thalovant_wake_check_header(&verifier, 1, "en-US", THALOVANT_AUDIO_PCM16, bytes,
                                           sizeof(bytes), &check_len) == THALOVANT_OK);
        (void)thalovant_wake_question_header(&verifier, 1, "en-US", bytes, cap, &check_len);
    }
    thalovant_wake_verdict verdict;
    (void)thalovant_wake_verdict_parse(json, size, tokens, 128, &verdict);
    assert(verdict.score_permille >= -1 && verdict.score_permille <= 1000 &&
           verdict.score_millionths >= -1 && verdict.score_millionths <= 1000000 &&
           verdict.hub_ms >= -1 && verdict.score_ms >= -1);
    /* A close frame of any bytes: its reason stays inside it, and a verdict that is in stays. */
    const char *reason;
    size_t reason_len;
    int code = thalovant_close_code(data, size, &reason, &reason_len);
    assert(reason_len == (size > 2 ? size - 2 : 0) && (reason == NULL) == (reason_len == 0));
    thalovant_key_verdict closed = thalovant_key_on_close(THALOVANT_KEY_WAITING, code, reason, reason_len);
    assert(closed != THALOVANT_KEY_WAITING && closed != THALOVANT_KEY_ACCEPTED &&
           thalovant_key_on_close(closed, 1008, NULL, 0) == closed);
    /* The volume by voice: any bytes in, a level of 0 to 100 or none out. */
    thalovant_volume_message volume;
    int asked = thalovant_volume_parse(json, size, &volume);
    assert((asked == THALOVANT_OK) == (volume.kind != THALOVANT_VOLUME_NONE));
    assert(volume.percent >= -1 && volume.percent <= 100);
    (void)thalovant_volume_answer((int)cap, size > 1 && (data[1] & 1) != 0, text, size > 2 ? data[2] : 0);
    /* What the hub heard: within the buffer, and a cut one is the start of the whole. */
    thalovant_transcript heard;
    char whole[1024];
    if (cap > 0) {
        int read = thalovant_transcript_parse(json, size, text, cap, &heard);
        assert(memchr(text, 0, cap) != NULL && heard.stt_ms >= -1);
        assert(read == THALOVANT_OK || text[0] == '\0');
        if (read == THALOVANT_OK && thalovant_transcript_parse(json, size, whole, sizeof(whole), NULL) == THALOVANT_OK) {
            assert(strncmp(text, whole, strlen(text)) == 0);
            assert(heard.cut || strcmp(text, whole) == 0);
        }
    }
    (void)thalovant_hex_decode(json, size, bytes, cap);
    (void)thalovant_base64_decode(json, size, bytes, cap);

    /* Codec round trips vary both content and short output buffers. */
    size_t len = size < sizeof(bytes) / 2 ? size : sizeof(bytes) / 2;
    int encoded = thalovant_base64_encode(data, len, text, sizeof(text));
    assert(encoded >= 0);
    int decoded = thalovant_base64_decode(text, (size_t)encoded, bytes, sizeof(bytes));
    assert(decoded == (int)len && memcmp(data, bytes, len) == 0);
    (void)thalovant_base64_encode(data, len, text, cap);
    (void)thalovant_hex_encode(data, len, text, cap);
    return 0;
}
