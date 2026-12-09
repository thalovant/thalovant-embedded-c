/*
 * thalovant_json_canonicalize against Python's
 * json.dumps(obj, sort_keys=True, separators=(',', ':'), ensure_ascii=False).
 *
 * The expected strings below were produced by CPython 3 json.dumps with
 * exactly those arguments. The prologue test uses the Node SDK Noise fixture
 * (tests/fixtures/noise-node.json, rendered by tools/noise-fixture-header.py):
 * its HELLO and offer, re-serialized by Python json.dumps in their original key
 * order with default separators and `\u00e9` escaped, must canonicalize to the
 * exact bytes every recorded exchange's prologue starts with.
 */
#include <stdio.h>
#include <stdlib.h>

#include "fixtures/noise-node.h"
#include "harness.h"
#include "thalovant/json.h"

#define CANON_TOKS 64

static int canon(const char *in, char *out, size_t cap)
{
    thalovant_json_tok toks[CANON_TOKS];
    return thalovant_json_canonicalize(in, strlen(in), toks, CANON_TOKS, out, cap);
}

static void expect_canon(const char *in, const char *want)
{
    char out[256];
    int n = canon(in, out, sizeof(out));
    CHECK_INT_EQ(n, (long)strlen(want));
    CHECK_STR_EQ(out, want);
}

static void test_sorting_and_spacing(void)
{
    expect_canon("{ \"b\" : 1 ,\n\t\"a\" : [ true , null , \"x/y\" ] }",
                 "{\"a\":[true,null,\"x/y\"],\"b\":1}");
    /* Nested objects too; arrays keep their order. */
    expect_canon("{\"z\":{\"\\u00e9\":1,\"e\":2},\"A\":[]}",
                 "{\"A\":[],\"z\":{\"e\":2,\"\xc3\xa9\":1}}");
    expect_canon("[3,1,2]", "[3,1,2]");
    /* A key sorts before every key it is a prefix of. */
    expect_canon("{\"ab\":1,\"a\":2}", "{\"a\":2,\"ab\":1}");
    /* Keys compare unescaped: \u0061 is "a". */
    expect_canon("{\"b\":1,\"\\u0061\":2}", "{\"a\":2,\"b\":1}");
    /* Code point order, not UTF-16 order: U+FFFF before U+1F600. */
    expect_canon("{\"\\ud83d\\ude00\":2,\"\\uffff\":1,\"z\":0}",
                 "{\"z\":0,\"\xef\xbf\xbf\":1,\"\xf0\x9f\x98\x80\":2}");
    /* Raw UTF-8 keys and escaped ones sort alike. */
    expect_canon("{\"\xc3\xa9\":1,\"f\":2}", "{\"f\":2,\"\xc3\xa9\":1}");
    expect_canon(" { } ", "{}");
    expect_canon("[ ]", "[]");
    expect_canon("{\"a\":{},\"b\":[{}]}", "{\"a\":{},\"b\":[{}]}");
    /* Any value may be the root, as json.dumps writes it. */
    expect_canon("\"s\"", "\"s\"");
    expect_canon(" true ", "true");
    expect_canon("null", "null");
}

static void test_strings(void)
{
    /* \u escapes become UTF-8; `/` is unescaped; only the short escapes and
     * other control characters (lowercase \u00xx) stay escaped; DEL is raw. */
    expect_canon("[\"\\u001F\\u007f\\/\\\\\\\"\\b\\f\\n\\r\\t\\u0000\"]",
                 "[\"\\u001f\x7f/\\\\\\\"\\b\\f\\n\\r\\t\\u0000\"]");
    expect_canon("\"caf\\u00e9\\/voice\"", "\"caf\xc3\xa9/voice\"");
    expect_canon("\"\\u00E9\"", "\"\xc3\xa9\"");
    /* Surrogate pairs join into one four-byte sequence. */
    expect_canon("\"\\ud83d\\ude00\"", "\"\xf0\x9f\x98\x80\"");
    /* Literal UTF-8 passes through; U+2028 is not escaped by Python. */
    expect_canon("\"\xe2\x80\xa8\xf0\x9f\x98\x80\"", "\"\xe2\x80\xa8\xf0\x9f\x98\x80\"");
}

static void test_numbers(void)
{
    expect_canon("{\"n\":-5,\"z\":0,\"big\":12345678901234567890}",
                 "{\"big\":12345678901234567890,\"n\":-5,\"z\":0}");
    char out[64];
    /* Python would rewrite these, so there is no canonical spelling here. */
    CHECK_INT_EQ(canon("{\"a\":1.5}", out, sizeof(out)), THALOVANT_ERR_UNSUPPORTED);
    CHECK_STR_EQ(out, "");
    CHECK_INT_EQ(canon("[1e3]", out, sizeof(out)), THALOVANT_ERR_UNSUPPORTED);
    CHECK_INT_EQ(canon("[1E3]", out, sizeof(out)), THALOVANT_ERR_UNSUPPORTED);
    CHECK_INT_EQ(canon("[1.0]", out, sizeof(out)), THALOVANT_ERR_UNSUPPORTED);
    CHECK_INT_EQ(canon("[-0]", out, sizeof(out)), THALOVANT_ERR_UNSUPPORTED);
    CHECK_INT_EQ(canon("[-0.0]", out, sizeof(out)), THALOVANT_ERR_UNSUPPORTED);
    /* Not JSON at all. */
    CHECK_INT_EQ(canon("[01]", out, sizeof(out)), THALOVANT_ERR_JSON);
    CHECK_INT_EQ(canon("[+1]", out, sizeof(out)), THALOVANT_ERR_JSON);
}

static void test_refusals(void)
{
    char out[64];
    /* Duplicate keys, including one spelled with an escape. */
    CHECK_INT_EQ(canon("{\"a\":1,\"a\":2}", out, sizeof(out)), THALOVANT_ERR_INVALID);
    CHECK_INT_EQ(canon("{\"a\":1,\"\\u0061\":2}", out, sizeof(out)), THALOVANT_ERR_INVALID);
    CHECK_INT_EQ(canon("{\"b\":0,\"c\":{\"x\":1,\"d\":2,\"x\":3}}", out, sizeof(out)),
                 THALOVANT_ERR_INVALID);
    /* The same key in two different objects is fine. */
    expect_canon("{\"b\":{\"a\":1},\"a\":{\"a\":2}}", "{\"a\":{\"a\":2},\"b\":{\"a\":1}}");
    /* Trailing bytes and malformed text. */
    CHECK_INT_EQ(canon("{} x", out, sizeof(out)), THALOVANT_ERR_JSON);
    CHECK_INT_EQ(canon("{}{}", out, sizeof(out)), THALOVANT_ERR_JSON);
    CHECK_INT_EQ(canon("{\"a\":1,}", out, sizeof(out)), THALOVANT_ERR_JSON);
    CHECK_INT_EQ(canon("", out, sizeof(out)), THALOVANT_ERR_JSON);
    CHECK_INT_EQ(canon("\"a\x01\"", out, sizeof(out)), THALOVANT_ERR_JSON);
    /* Lone surrogates cannot be written as UTF-8. */
    CHECK_INT_EQ(canon("\"\\ud800\"", out, sizeof(out)), THALOVANT_ERR_UNSUPPORTED);
    CHECK_INT_EQ(canon("\"\\udc00\"", out, sizeof(out)), THALOVANT_ERR_UNSUPPORTED);
    CHECK_INT_EQ(canon("\"\\ud800\\u0041\"", out, sizeof(out)), THALOVANT_ERR_UNSUPPORTED);
    CHECK_INT_EQ(canon("{\"\\ud800\":1,\"a\":2}", out, sizeof(out)), THALOVANT_ERR_UNSUPPORTED);
    /* Invalid UTF-8: truncated, overlong, encoded surrogate, past U+10FFFF. */
    CHECK_INT_EQ(canon("\"\xc3\"", out, sizeof(out)), THALOVANT_ERR_JSON);
    CHECK_INT_EQ(canon("\"\xc0\xaf\"", out, sizeof(out)), THALOVANT_ERR_JSON);
    CHECK_INT_EQ(canon("\"\xe0\x80\xaf\"", out, sizeof(out)), THALOVANT_ERR_JSON);
    CHECK_INT_EQ(canon("\"\xed\xa0\x80\"", out, sizeof(out)), THALOVANT_ERR_JSON);
    CHECK_INT_EQ(canon("\"\xf4\x90\x80\x80\"", out, sizeof(out)), THALOVANT_ERR_JSON);
    CHECK_INT_EQ(canon("\"\x80\"", out, sizeof(out)), THALOVANT_ERR_JSON);
}

static void test_buffers(void)
{
    const char *in = "{\"b\":1,\"a\":2}";
    const char *want = "{\"a\":2,\"b\":1}";
    size_t n = strlen(want);
    char out[32];
    thalovant_json_tok toks[CANON_TOKS];
    /* Exactly the output plus its NUL fits; one byte less does not. */
    CHECK_INT_EQ(thalovant_json_canonicalize(in, strlen(in), toks, CANON_TOKS, out, n + 1),
                 (long)n);
    CHECK_STR_EQ(out, want);
    CHECK_INT_EQ(thalovant_json_canonicalize(in, strlen(in), toks, CANON_TOKS, out, n),
                 THALOVANT_ERR_NOMEM);
    CHECK_STR_EQ(out, "");
    CHECK_INT_EQ(thalovant_json_canonicalize(in, strlen(in), toks, CANON_TOKS, out, 1),
                 THALOVANT_ERR_NOMEM);
    /* Five tokens are needed: the object, two keys, two values. */
    CHECK_INT_EQ(thalovant_json_canonicalize(in, strlen(in), toks, 4, out, sizeof(out)),
                 THALOVANT_ERR_NOMEM);
    CHECK_INT_EQ(thalovant_json_canonicalize(in, strlen(in), toks, 5, out, sizeof(out)),
                 (long)n);
    /* The input need not be NUL-terminated: only `len` bytes are read. */
    CHECK_INT_EQ(thalovant_json_canonicalize("[1]junk", 3, toks, CANON_TOKS, out, sizeof(out)),
                 3);
    CHECK_STR_EQ(out, "[1]");
    CHECK_INT_EQ(thalovant_json_canonicalize(NULL, 0, toks, CANON_TOKS, out, sizeof(out)),
                 THALOVANT_ERR_INVALID);
    CHECK_INT_EQ(thalovant_json_canonicalize(in, strlen(in), NULL, CANON_TOKS, out, sizeof(out)),
                 THALOVANT_ERR_INVALID);
    CHECK_INT_EQ(thalovant_json_canonicalize(in, strlen(in), toks, CANON_TOKS, NULL, 8),
                 THALOVANT_ERR_INVALID);
    CHECK_INT_EQ(thalovant_json_canonicalize(in, strlen(in), toks, CANON_TOKS, out, 0),
                 THALOVANT_ERR_INVALID);
}

/* Two calls with their own pools interleave freely: no state is shared. */
static void test_reentrant(void)
{
    const char *a = "{\"y\":1,\"x\":2}";
    const char *b = "{\"q\":[1],\"p\":\"z\"}";
    thalovant_json_tok toks_a[8];
    thalovant_json_tok toks_b[8];
    char out_a[32];
    char out_b[32];
    CHECK(thalovant_json_canonicalize(a, strlen(a), toks_a, 8, out_a, sizeof(out_a)) > 0);
    CHECK(thalovant_json_canonicalize(b, strlen(b), toks_b, 8, out_b, sizeof(out_b)) > 0);
    CHECK(thalovant_json_canonicalize(a, strlen(a), toks_a, 8, out_a, sizeof(out_a)) > 0);
    CHECK_STR_EQ(out_a, "{\"x\":2,\"y\":1}");
    CHECK_STR_EQ(out_b, "{\"p\":\"z\",\"q\":[1]}");
}

static size_t unhex(const char *text, unsigned char *out, size_t cap)
{
    size_t n = strlen(text) / 2;
    if (n > cap) {
        return 0;
    }
    for (size_t i = 0; i < n; i++) {
        unsigned v = 0;
        if (sscanf(text + 2 * i, "%2x", &v) != 1) {
            return 0;
        }
        out[i] = (unsigned char)v;
    }
    return n;
}

static void test_noise_fixture_prologue(void)
{
    char hello[256];
    char offer[512];
    thalovant_json_tok toks[CANON_TOKS];
    int hello_len = thalovant_json_canonicalize(fixture_hello_json, strlen(fixture_hello_json),
                                                toks, CANON_TOKS, hello, sizeof(hello));
    int offer_len = thalovant_json_canonicalize(fixture_offer_json, strlen(fixture_offer_json),
                                                toks, CANON_TOKS, offer, sizeof(offer));
    CHECK(hello_len > 0);
    CHECK(offer_len > 0);
    /* The input really was out of order and escaped. */
    CHECK(strstr(fixture_hello_json, "\\u00e9") != NULL);
    CHECK(strncmp(fixture_offer_json, "{\"max_protocol_version\"", 23) == 0);
    if (hello_len <= 0 || offer_len <= 0) {
        return;
    }
    for (size_t i = 0; i < sizeof(noise_prologues) / sizeof(noise_prologues[0]); i++) {
        unsigned char prologue[1024];
        size_t n = unhex(noise_prologues[i].prologue, prologue, sizeof(prologue));
        size_t protocol_len = strlen(noise_prologues[i].protocol);
        CHECK_INT_EQ(n, (size_t)hello_len + (size_t)offer_len + protocol_len);
        if (n != (size_t)hello_len + (size_t)offer_len + protocol_len) {
            continue;
        }
        CHECK(memcmp(prologue, hello, (size_t)hello_len) == 0);
        CHECK(memcmp(prologue + hello_len, offer, (size_t)offer_len) == 0);
        CHECK(memcmp(prologue + hello_len + offer_len, noise_prologues[i].protocol,
                     protocol_len) == 0);
    }
}

void tlv_test_json_canonical(void)
{
    test_sorting_and_spacing();
    test_strings();
    test_numbers();
    test_refusals();
    test_buffers();
    test_reentrant();
    test_noise_fixture_prologue();
}
