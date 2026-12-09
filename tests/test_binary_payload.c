/*
 * HiveMind BINARY payload messages: thalovant_wire_binary_payload_header and
 * thalovant_wire_binary_payload_parse.
 *
 * Provenance of every expected byte here:
 * - `09 80 04`, `09 80 27 b7 d4` and the `{"lang":"fr-fr"}` header were
 *   checked against the hub's own codec: hivemind_bus_client 1.3.1a1
 *   (bitstring 4.4.0, as hivemind-runtime-image pins it) get_bitstring()
 *   writes them, and decode_bitstring() reads them back as BINARY, type 4,
 *   with that metadata ({} for the empty block).
 * - The `{"a": 1}` frames for types 0..6 are that same get_bitstring()
 *   output (Python's default separators, payload b"\x01").
 * - BINARY_FRAME_VECTORS is thalovant-python-sdk
 *   contracts/conformance/binary-frames.json (v0.13.0, b421981), versioned
 *   frames from hivemind-bus-client's encoder, rendered by
 *   tools/generate-binary-frames-vectors.mjs. The Node SDK vendors the same
 *   file byte for byte (test/binary-frames.json) for its decodeHiveBinaryFrame
 *   tests; it has no BINARY encoder to take vectors from.
 * - The unversioned compressed frame in test_compressed_unversioned: see there.
 */
#include "binary_frames_vectors.h"
#include "harness.h"
#include "thalovant/json.h"
#include "thalovant/wire.h"

static void check_bytes(const uint8_t *actual, size_t actual_len, const uint8_t *want,
                        size_t want_len)
{
    CHECK_INT_EQ(actual_len, want_len);
    if (actual_len == want_len) {
        CHECK(memcmp(actual, want, want_len) == 0);
    }
}

static void test_header_vectors(void)
{
    uint8_t out[64];
    size_t n = 0;

    static const uint8_t empty[] = { 0x09, 0x80, 0x04 };
    CHECK_INT_EQ(thalovant_wire_binary_payload_header(NULL, 0,
                                                      THALOVANT_HM_BIN_STT_AUDIO_TRANSCRIBE, out,
                                                      sizeof(out), &n),
                 THALOVANT_OK);
    check_bytes(out, n, empty, sizeof(empty));

    static const uint8_t braces[] = { 0x09, 0x80, 0x27, 0xb7, 0xd4 };
    CHECK_INT_EQ(thalovant_wire_binary_payload_header("{}", 2, 4, out, sizeof(out), &n),
                 THALOVANT_OK);
    check_bytes(out, n, braces, sizeof(braces));

    static const uint8_t lang[] = { 0x09, 0x81, 0x07, 0xb2, 0x26, 0xc6, 0x16, 0xe6, 0x72, 0x23,
                                    0xa2, 0x26, 0x67, 0x22, 0xd6, 0x67, 0x22, 0x27, 0xd4 };
    const char *meta = "{\"lang\":\"fr-fr\"}";
    CHECK_INT_EQ(thalovant_wire_binary_payload_header(meta, strlen(meta), 4, out, sizeof(out), &n),
                 THALOVANT_OK);
    check_bytes(out, n, lang, sizeof(lang));
    CHECK_INT_EQ(n, THALOVANT_HM_BIN_HEADER_LEN(strlen(meta)));

    /* {"a": 1}, types 0..6, payload 01: header bytes identical but the last. */
    static const uint8_t a1[] = { 0x09, 0x80, 0x87, 0xb2, 0x26, 0x12, 0x23, 0xa2, 0x03, 0x17, 0xd0 };
    for (unsigned type = 0; type <= 6; type++) {
        uint8_t want[sizeof(a1)];
        memcpy(want, a1, sizeof(a1));
        want[sizeof(a1) - 1] = (uint8_t)(0xd0 | type);
        CHECK_INT_EQ(thalovant_wire_binary_payload_header("{\"a\": 1}", 8, type, out, sizeof(out),
                                                          &n),
                     THALOVANT_OK);
        check_bytes(out, n, want, sizeof(want));
    }
}

static void test_header_limits(void)
{
    static char meta[THALOVANT_HM_BIN_METADATA_MAX + 2];
    static uint8_t frame[THALOVANT_HM_BIN_METADATA_MAX + 16];
    size_t n = 0;
    memset(meta, 'x', sizeof(meta));
    meta[0] = '"';
    meta[THALOVANT_HM_BIN_METADATA_MAX - 1] = '"';

    /* 255 bytes is the most the 8-bit length field holds. */
    CHECK_INT_EQ(thalovant_wire_binary_payload_header(meta, THALOVANT_HM_BIN_METADATA_MAX, 15,
                                                      frame, sizeof(frame), &n),
                 THALOVANT_OK);
    CHECK_INT_EQ(n, THALOVANT_HM_BIN_METADATA_MAX + 3);
    CHECK(frame[0] == 0x09 && frame[1] == 0x8f && frame[2] == 0xf2);
    char back[THALOVANT_HM_BIN_METADATA_MAX + 1];
    thalovant_wire_binary_payload parsed;
    CHECK_INT_EQ(thalovant_wire_binary_payload_parse(frame, n, back, sizeof(back), &parsed),
                 THALOVANT_OK);
    CHECK_INT_EQ(parsed.metadata_len, THALOVANT_HM_BIN_METADATA_MAX);
    CHECK(memcmp(back, meta, THALOVANT_HM_BIN_METADATA_MAX) == 0);
    CHECK_INT_EQ(parsed.bin_type, 15);
    CHECK_INT_EQ(parsed.payload_len, 0);

    CHECK_INT_EQ(thalovant_wire_binary_payload_header(meta, THALOVANT_HM_BIN_METADATA_MAX + 1, 4,
                                                      frame, sizeof(frame), &n),
                 THALOVANT_ERR_INVALID);
    CHECK_INT_EQ(thalovant_wire_binary_payload_header("", 0, 16, frame, sizeof(frame), &n),
                 THALOVANT_ERR_INVALID);
    CHECK_INT_EQ(thalovant_wire_binary_payload_header(NULL, 2, 4, frame, sizeof(frame), &n),
                 THALOVANT_ERR_INVALID);
    CHECK_INT_EQ(thalovant_wire_binary_payload_header("{}", 2, 4, NULL, 8, &n),
                 THALOVANT_ERR_INVALID);
    CHECK_INT_EQ(thalovant_wire_binary_payload_header("{}", 2, 4, frame, sizeof(frame), NULL),
                 THALOVANT_ERR_INVALID);
    /* The header is metadata + 3 bytes; one less does not fit. */
    CHECK_INT_EQ(thalovant_wire_binary_payload_header("{}", 2, 4, frame, 4, &n),
                 THALOVANT_ERR_NOMEM);
    CHECK_INT_EQ(thalovant_wire_binary_payload_header("{}", 2, 4, frame, 5, &n), THALOVANT_OK);
}

static void test_round_trip(void)
{
    /* Header, then the audio right after it, as a caller sends it. */
    const char *meta = "{\"lang\":\"fr-fr\",\"sample_rate\":16000,\"sample_width\":2}";
    uint8_t frame[128];
    size_t n = 0;
    for (unsigned type = 0; type <= 15; type++) {
        CHECK_INT_EQ(thalovant_wire_binary_payload_header(meta, strlen(meta), type, frame,
                                                          sizeof(frame), &n),
                     THALOVANT_OK);
        frame[n] = 0xAA;
        frame[n + 1] = 0x00;
        frame[n + 2] = 0xBB;
        char back[96];
        thalovant_wire_binary_payload parsed;
        CHECK_INT_EQ(thalovant_wire_binary_payload_parse(frame, n + 3, back, sizeof(back), &parsed),
                     THALOVANT_OK);
        CHECK_INT_EQ(parsed.bin_type, type);
        CHECK_INT_EQ(parsed.version, -1);
        CHECK(!parsed.metadata_compressed);
        CHECK_STR_EQ(back, meta);
        CHECK_INT_EQ(parsed.metadata_len, strlen(meta));
        CHECK(parsed.payload == frame + n);
        CHECK_INT_EQ(parsed.payload_len, 3);
    }
    /* No metadata at all. */
    static const uint8_t bare[] = { 0x09, 0x80, 0x04, 0x01, 0x02 };
    char back[4];
    thalovant_wire_binary_payload parsed;
    CHECK_INT_EQ(thalovant_wire_binary_payload_parse(bare, sizeof(bare), back, sizeof(back), &parsed),
                 THALOVANT_OK);
    CHECK_STR_EQ(back, "");
    CHECK_INT_EQ(parsed.bin_type, THALOVANT_HM_BIN_STT_AUDIO_TRANSCRIBE);
    CHECK_INT_EQ(parsed.payload_len, 2);
    CHECK(parsed.payload == bare + 3);
}

static void test_reference_frames(void)
{
    size_t count = sizeof(BINARY_FRAME_VECTORS) / sizeof(BINARY_FRAME_VECTORS[0]);
    CHECK(count >= 10);
    for (size_t i = 0; i < count; i++) {
        const binary_frame_vector *v = &BINARY_FRAME_VECTORS[i];
        char metadata[THALOVANT_HM_BIN_METADATA_MAX + 1];
        thalovant_wire_binary_payload parsed;
        int rc = thalovant_wire_binary_payload_parse((const uint8_t *)v->frame, v->frame_len,
                                                     metadata, sizeof(metadata), &parsed);
        if (v->compressed) {
            /* Not inflated, but the clip -- never compressed -- still arrives. */
            CHECK_INT_EQ(rc, THALOVANT_ERR_UNSUPPORTED);
            CHECK(parsed.metadata_compressed);
            CHECK_INT_EQ(parsed.metadata_len, 0);
            CHECK_STR_EQ(metadata, "");
        } else {
            CHECK_INT_EQ(rc, THALOVANT_OK);
            CHECK(!parsed.metadata_compressed);
            thalovant_json_tok toks[16];
            char canonical[THALOVANT_HM_BIN_METADATA_MAX + 1];
            int n = thalovant_json_canonicalize(metadata, parsed.metadata_len, toks, 16, canonical,
                                                sizeof(canonical));
            CHECK(n >= 0);
            CHECK_STR_EQ(canonical, v->metadata);
        }
        if (rc != THALOVANT_OK && rc != THALOVANT_ERR_UNSUPPORTED) {
            fprintf(stderr, "  in case: %s\n", v->name);
            continue;
        }
        CHECK_INT_EQ(parsed.version, 1);
        CHECK_INT_EQ(parsed.bin_type, v->bin_type);
        check_bytes(parsed.payload, parsed.payload_len, (const uint8_t *)v->payload,
                    v->payload_len);
    }
}

static void test_refusals(void)
{
    char metadata[THALOVANT_HM_BIN_METADATA_MAX + 1];
    thalovant_wire_binary_payload parsed;
    const binary_frame_vector *v = &BINARY_FRAME_VECTORS[0];
    uint8_t frame[512];
    CHECK(v->frame_len <= sizeof(frame));
    memcpy(frame, v->frame, v->frame_len);

    /* A binarized BUS frame is JSON, not a payload message. */
    CHECK_INT_EQ(thalovant_wire_binary_payload_parse((const uint8_t *)BINARY_FRAMES_BUS,
                                                     BINARY_FRAMES_BUS_LEN, metadata,
                                                     sizeof(metadata), &parsed),
                 THALOVANT_ERR_INVALID);

    /* Every truncation inside the header is refused; the payload may be cut. */
    CHECK_INT_EQ(thalovant_wire_binary_payload_parse(frame, v->frame_len, metadata,
                                                     sizeof(metadata), &parsed),
                 THALOVANT_OK);
    size_t header_len = (size_t)(parsed.payload - frame);
    for (size_t cut = 0; cut < header_len; cut++) {
        CHECK_INT_EQ(thalovant_wire_binary_payload_parse(frame, cut, metadata, sizeof(metadata),
                                                         &parsed),
                     THALOVANT_ERR_INVALID);
    }
    CHECK_INT_EQ(thalovant_wire_binary_payload_parse(frame, header_len, metadata,
                                                     sizeof(metadata), &parsed),
                 THALOVANT_OK);
    CHECK_INT_EQ(parsed.payload_len, 0);
    CHECK_INT_EQ(header_len, parsed.metadata_len + 4); /* versioned: one more byte */

    /* Too little room for the metadata and its NUL. */
    size_t metadata_len = parsed.metadata_len;
    CHECK(metadata_len > 0);
    CHECK_INT_EQ(thalovant_wire_binary_payload_parse(frame, v->frame_len, metadata, metadata_len,
                                                     &parsed),
                 THALOVANT_ERR_NOMEM);
    CHECK_INT_EQ(thalovant_wire_binary_payload_parse(frame, v->frame_len, metadata,
                                                     metadata_len + 1, &parsed),
                 THALOVANT_OK);

    /* Version bits 000001 -> 000000 (version 0, accepted) and 000010 (2). */
    frame[1] = 0x01;
    CHECK_INT_EQ(thalovant_wire_binary_payload_parse(frame, v->frame_len, metadata,
                                                     sizeof(metadata), &parsed),
                 THALOVANT_OK);
    CHECK_INT_EQ(parsed.version, 0);
    frame[1] = 0x09;
    CHECK_INT_EQ(thalovant_wire_binary_payload_parse(frame, v->frame_len, metadata,
                                                     sizeof(metadata), &parsed),
                 THALOVANT_ERR_UNSUPPORTED);

    /* Three padding bits leave the payload off a byte boundary. */
    static const uint8_t misaligned[] = { 0x13, 0x00, 0x08 };
    CHECK_INT_EQ(thalovant_wire_binary_payload_parse(misaligned, sizeof(misaligned), metadata,
                                                     sizeof(metadata), &parsed),
                 THALOVANT_ERR_INVALID);
    /* All padding, no start bit. */
    static const uint8_t zeros[] = { 0x00, 0x00, 0x00 };
    CHECK_INT_EQ(thalovant_wire_binary_payload_parse(zeros, sizeof(zeros), metadata,
                                                     sizeof(metadata), &parsed),
                 THALOVANT_ERR_INVALID);
    /* A metadata length running past the frame. */
    static const uint8_t short_meta[] = { 0x09, 0x81, 0x07, 0xb2 };
    CHECK_INT_EQ(thalovant_wire_binary_payload_parse(short_meta, sizeof(short_meta), metadata,
                                                     sizeof(metadata), &parsed),
                 THALOVANT_ERR_INVALID);
    CHECK_INT_EQ(thalovant_wire_binary_payload_parse(NULL, 3, metadata, sizeof(metadata), &parsed),
                 THALOVANT_ERR_INVALID);
    CHECK_INT_EQ(thalovant_wire_binary_payload_parse(frame, 3, NULL, 0, &parsed),
                 THALOVANT_ERR_INVALID);
    CHECK_INT_EQ(thalovant_wire_binary_payload_parse(frame, 3, metadata, sizeof(metadata), NULL),
                 THALOVANT_ERR_INVALID);
}

/*
 * Unversioned, zlib-compressed metadata, as a hub sends it: byte 1 is
 * 0x80 | compressed << 4 | M >> 4. Written by hivemind_bus_client 1.3.1a1
 * get_bitstring(BINARY, payload=b"\xaa\xbb\xcc", compressed=True,
 * hivemeta={"lang": "fr-fr", "sample_rate": 16000, "sample_width": 2},
 * binary_type=STT_AUDIO_TRANSCRIBE); its decode_bitstring() reads it back as
 * type 4 with that metadata, and the 58 un-shifted bytes zlib-inflate to it.
 */
static void test_compressed_unversioned(void)
{
    static const uint8_t frame[] = {
        0x09, 0x93, 0xa7, 0x89, 0xca, 0xb5, 0x6c, 0xa4, 0x9c, 0xc4, 0xb5, 0x7b,
        0x25, 0x25, 0x04, 0xa2, 0xbd, 0x24, 0xd2, 0xb5, 0x2d, 0x25, 0x15, 0x02,
        0xa4, 0xec, 0xc2, 0xdc, 0x84, 0x98, 0xd2, 0xf4, 0xa2, 0xc4, 0x95, 0x5b,
        0x25, 0x23, 0x03, 0x43, 0x33, 0x03, 0x04, 0x08, 0x89, 0x66, 0x7a, 0x69,
        0x46, 0x42, 0x85, 0x92, 0x91, 0x8d, 0x50, 0x20, 0x00, 0xbd, 0x31, 0x1e,
        0x54, 0xaa, 0xbb, 0xcc,
    };
    CHECK(frame[1] == 0x93);
    char metadata[THALOVANT_HM_BIN_METADATA_MAX + 1];
    memset(metadata, 'x', sizeof(metadata));
    thalovant_wire_binary_payload parsed;
    CHECK_INT_EQ(thalovant_wire_binary_payload_parse(frame, sizeof(frame), metadata,
                                                     sizeof(metadata), &parsed),
                 THALOVANT_ERR_UNSUPPORTED);
    CHECK(parsed.metadata_compressed);
    CHECK_INT_EQ(parsed.version, -1);
    CHECK_INT_EQ(parsed.metadata_len, 0);
    CHECK_STR_EQ(metadata, ""); /* never the compressed bytes as text */
    CHECK_INT_EQ(parsed.bin_type, THALOVANT_HM_BIN_STT_AUDIO_TRANSCRIBE);
    static const uint8_t clip[] = { 0xaa, 0xbb, 0xcc };
    check_bytes(parsed.payload, parsed.payload_len, clip, sizeof(clip));
    CHECK(parsed.payload == frame + 3 + 58);
    /* Even a one-byte metadata buffer is enough: nothing is copied. */
    CHECK_INT_EQ(thalovant_wire_binary_payload_parse(frame, sizeof(frame), metadata, 1, &parsed),
                 THALOVANT_ERR_UNSUPPORTED);
    CHECK_INT_EQ(parsed.payload_len, 3);
}

/* The encoder never sets the compressed bit, whatever the metadata length. */
static void test_encoder_never_compresses(void)
{
    static char meta[THALOVANT_HM_BIN_METADATA_MAX];
    uint8_t out[THALOVANT_HM_BIN_METADATA_MAX + 3];
    memset(meta, 'm', sizeof(meta));
    for (size_t m = 0; m <= THALOVANT_HM_BIN_METADATA_MAX; m++) {
        size_t n = 0;
        CHECK_INT_EQ(thalovant_wire_binary_payload_header(meta, m, 4, out, sizeof(out), &n),
                     THALOVANT_OK);
        CHECK((out[1] & 0xE0) == 0x80 && (out[1] & 0x10) == 0);
        CHECK_INT_EQ(((size_t)(out[1] & 0x0F) << 4) | (out[2] >> 4), m);
    }
}

void tlv_test_binary_payload(void)
{
    test_header_vectors();
    test_header_limits();
    test_round_trip();
    test_reference_frames();
    test_refusals();
    test_compressed_unversioned();
    test_encoder_never_compresses();
}
