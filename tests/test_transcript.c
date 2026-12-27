/* What the hub heard, from its transcribe.response. */
#include <stdio.h>

#include "harness.h"
#include "thalovant/transcript.h"

static char words[64];
static thalovant_transcript heard;

static int parse(const char *frame)
{
    memset(words, 'x', sizeof(words));
    memset(&heard, 0x5a, sizeof(heard));
    return thalovant_transcript_parse(frame, strlen(frame), words, sizeof(words), &heard);
}

static int parse_data(const char *data)
{
    char frame[1024];
    int n = snprintf(frame, sizeof(frame),
                     "{\"msg_type\": \"bus\", \"payload\": {\"type\": \"recognizer_loop:transcribe.response\", \"data\": %s, "
                     "\"context\": {\"session\": {\"session_id\": \"s\"}}}, \"route\": []}", data);
    CHECK(n > 0 && n < (int)sizeof(frame));
    return parse(frame);
}

static void answers(void)
{
    CHECK_INT_EQ(parse_data("{\"transcriptions\": [[\"what time is it\", 0.5], [\"what time is\", 0.3]], \"lang\": \"en-US\"}"), THALOVANT_OK);
    CHECK_STR_EQ(words, "what time is it");
    CHECK(!heard.cut && !heard.complete && heard.stt_ms == -1);
    CHECK_INT_EQ(parse_data("{\"complete\": true, \"hub_ms\": {\"stt\": 120}, \"transcriptions\": [[\"Quelle heure est-il, Zo\\u00e9 ?\", 1.0]]}"), THALOVANT_OK);
    CHECK_STR_EQ(words, "Quelle heure est-il, Zo\xc3\xa9 ?");
    CHECK(heard.complete && heard.stt_ms == 120);
    CHECK_INT_EQ(parse_data("{\"transcriptions\": [[\"say \\\"complete\\\": true\"]]}"), THALOVANT_OK);
    CHECK_STR_EQ(words, "say \"complete\": true");
    CHECK(!heard.complete); /* the person's own words are not the hub's flag */
}

/* An answer with nothing in it is still the answer. */
static void nothing_heard(void)
{
    static const char *const empty[] = {
        "{\"transcriptions\": []}", "{\"transcriptions\": [], \"error\": \"stt_failed\"}", "{\"transcriptions\": [[]]}",
        "{\"transcriptions\": [[\"\", 0.0]]}", "{\"transcriptions\": [[null, 0.0]]}", "{\"transcriptions\": [\"words\"]}",
        "{\"transcriptions\": null}", "{\"transcriptions\": \"words\"}", "{}", "null", "[1]"};
    size_t i;
    for (i = 0; i < sizeof(empty) / sizeof(empty[0]); i++) {
        CHECK_INT_EQ(parse_data(empty[i]), THALOVANT_OK);
        CHECK_STR_EQ(words, "");
        CHECK(!heard.cut && !heard.complete && heard.stt_ms == -1);
    }
}

static void flags(void)
{
    static const char *const no[] = {"false", "null", "1", "\"true\"", "[true]"};
    static const char *const not_ms[] = {"-3", "\"120\"", "null", "{}", "12.5", "99999999999999999999"};
    char data[128];
    size_t i;
    for (i = 0; i < sizeof(no) / sizeof(no[0]); i++) {
        snprintf(data, sizeof(data), "{\"transcriptions\": [[\"hello\"]], \"complete\": %s}", no[i]);
        CHECK_INT_EQ(parse_data(data), THALOVANT_OK);
        CHECK(!heard.complete);
    }
    for (i = 0; i < sizeof(not_ms) / sizeof(not_ms[0]); i++) {
        snprintf(data, sizeof(data), "{\"transcriptions\": [[\"hello\"]], \"hub_ms\": {\"stt\": %s}}", not_ms[i]);
        CHECK_INT_EQ(parse_data(data), THALOVANT_OK);
        CHECK_INT_EQ(heard.stt_ms, -1);
        CHECK_STR_EQ(words, "hello");
    }
    CHECK_INT_EQ(parse_data("{\"transcriptions\": [[\"hello\"]], \"hub_ms\": 5}"), THALOVANT_OK);
    CHECK_INT_EQ(heard.stt_ms, -1);
}

static void other_frames(void)
{
    char spoken[256];
    snprintf(spoken, sizeof(spoken), "{\"msg_type\": \"bus\", \"payload\": {\"type\": \"speak\", \"data\": {\"utterance\": \"%s\"}}}",
             THALOVANT_TRANSCRIPT_TYPE);
    CHECK_INT_EQ(parse(spoken), THALOVANT_ERR_MISSING);
    CHECK_STR_EQ(words, "");
    CHECK_INT_EQ(parse("{\"msg_type\": \"hello\", \"payload\": {\"type\": \"recognizer_loop:transcribe.response\"}}"), THALOVANT_ERR_MISSING);
    CHECK_INT_EQ(parse("{\"payload\": {\"type\": \"recognizer_loop:transcribe.response\"}}"), THALOVANT_ERR_MISSING);
    CHECK_INT_EQ(parse("[\"recognizer_loop:transcribe.response\"]"), THALOVANT_ERR_MISSING);
    CHECK_INT_EQ(parse("{\"msg_type\": \"bus\", \"payload\": {\"type\": \"recognizer_loop:transcribe.response\"}}"), THALOVANT_OK);
    CHECK_INT_EQ(parse("{\"msg_type\": \"bus\", \"payload\": {\"type\": \"recognizer_loop:transcribe.response\""), THALOVANT_ERR_JSON);
    CHECK_INT_EQ(parse("{\"msg_type\": \"bus\"} x"), THALOVANT_ERR_JSON);
    CHECK_INT_EQ(parse(""), THALOVANT_ERR_JSON);
    CHECK_INT_EQ(parse_data("{\"transcriptions\": [[\"one\" \"two\"]]}"), THALOVANT_ERR_JSON);
    CHECK_STR_EQ(words, "");
    CHECK_INT_EQ(thalovant_transcript_parse(NULL, 0, words, sizeof(words), &heard), THALOVANT_ERR_INVALID);
    CHECK_INT_EQ(thalovant_transcript_parse("{}", 2, NULL, 5, &heard), THALOVANT_ERR_INVALID);
    CHECK_INT_EQ(thalovant_transcript_parse("{}", 2, words, 0, &heard), THALOVANT_ERR_INVALID);
}

/* Too long for the buffer: cut after a whole character, whichever way it is written. */
static void long_words(void)
{
    static const struct {
        const char *text, *cut_to[7]; /* by the buffer's size, 1 to 7 */
    } cases[] = {
        {"abcdefgh", {"", "a", "ab", "abc", "abcd", "abcde", "abcdef"}},
        {"a\xc3\xa9\xe2\x82\xac!", {"", "a", "a", "a\xc3\xa9", "a\xc3\xa9", "a\xc3\xa9", "a\xc3\xa9\xe2\x82\xac"}},
        {"a\\u00e9\\u20ac!", {"", "a", "a", "a\xc3\xa9", "a\xc3\xa9", "a\xc3\xa9", "a\xc3\xa9\xe2\x82\xac"}},
        {"\\n\\ud83d\\ude00!!", {"", "\n", "\n", "\n", "\n", "\n\xf0\x9f\x98\x80", "\n\xf0\x9f\x98\x80!"}},
    };
    char frame[256];
    size_t i, cap;
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        int n = snprintf(frame, sizeof(frame),
                         "{\"msg_type\":\"bus\",\"payload\":{\"type\":\"%s\",\"data\":{\"complete\":true,\"transcriptions\":[[\"%s\"]]}}}",
                         THALOVANT_TRANSCRIPT_TYPE, cases[i].text);
        for (cap = 1; cap <= 7; cap++) {
            memset(words, 'x', sizeof(words));
            CHECK_INT_EQ(thalovant_transcript_parse(frame, (size_t)n, words, cap, &heard), THALOVANT_OK);
            CHECK_STR_EQ(words, cases[i].cut_to[cap - 1]);
            CHECK(heard.cut && heard.complete);
            CHECK(words[cap] == 'x'); /* nothing past the buffer */
        }
        CHECK_INT_EQ(thalovant_transcript_parse(frame, (size_t)n, words, 9, &heard), THALOVANT_OK);
        CHECK(!heard.cut);
        CHECK_INT_EQ(thalovant_transcript_parse(frame, (size_t)n, words, 9, NULL), THALOVANT_OK);
    }
    /* A NUL would hide what follows it. */
    CHECK_INT_EQ(parse_data("{\"transcriptions\": [[\"turn \\u0000off\"]]}"), THALOVANT_OK);
    CHECK_STR_EQ(words, "turn off");
}

void tlv_test_transcript(void)
{
    answers();
    nothing_heard();
    flags();
    other_frames();
    long_words();
}
