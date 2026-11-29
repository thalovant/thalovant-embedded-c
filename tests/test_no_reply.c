/*
 * How an ask ends when nothing is said, against the vectors every SDK shares:
 * contracts/conformance/no-reply-vectors.json in the Python SDK, vendored here
 * and turned into no_reply_vectors.h by tools/generate-no-reply-vectors.mjs.
 *
 * This library has no ask loop and no deadline, so it does not decide how an
 * ask ends. run_ask() below is a caller's loop, written as the rule in
 * include/thalovant/ask.h; the end of the array is its deadline. What these
 * tests hold the library to is the classification that rule reads.
 */
#include "harness.h"
#include "thalovant/ask.h"
#include "no_reply_vectors.h"

typedef struct {
    ask_ending ending;
    bool unreadable;
    char text[THALOVANT_ASK_TEXT_MAX];
} ask_result;

static ask_result run_ask(const char *const *frames, size_t count)
{
    ask_result result = { ENDS_TIMEOUT, false, "" };
    bool spoke = false;
    bool handled = false;
    bool failed = false;
    for (size_t i = 0; i < count; ++i) {
        thalovant_ask_event event;
        if (thalovant_ask_classify(frames[i], strlen(frames[i]), "req-own", &event) < 0) {
            result.unreadable = true;
            continue;
        }
        if (event.kind == THALOVANT_ASK_SPEAK) {
            if (thalovant_ask_normalize_text(event.text) > 0) {
                spoke = true;
                memcpy(result.text, event.text, sizeof(result.text));
            }
        } else if (event.kind == THALOVANT_ASK_HANDLED) {
            handled = true;
        } else if (event.is_failure) {
            failed = true;
        }
    }
    if (spoke) result.ending = ENDS_REPLY;
    else if (failed) result.ending = ENDS_UNANSWERED;
    else if (handled && !result.unreadable) result.ending = ENDS_NO_REPLY;
    return result;
}

static void test_every_bus_case_ends_the_way_its_vector_names(void)
{
    for (size_t i = 0; i < sizeof(NO_REPLY_VECTORS) / sizeof(NO_REPLY_VECTORS[0]); ++i) {
        const no_reply_vector *want = &NO_REPLY_VECTORS[i];
        ask_result got = run_ask(want->frame, want->frames);
        CHECK(!got.unreadable);
        CHECK_INT_EQ(got.ending, want->ending);
        CHECK_STR_EQ(got.text, want->text);
        if (got.ending != want->ending) fprintf(stderr, "  case: %s\n", want->name);
    }
}

/* Why the query cases are not run above: neither the query message nor the
 * event that ends one is something this library reads. A client that sends its
 * own queries has to read hive.query.complete itself. */
static void test_the_query_cases_are_outside_this_library(void)
{
    CHECK_INT_EQ(NO_REPLY_QUERY_CASES, 2);
    for (size_t i = 0; i < sizeof(NO_REPLY_QUERY_FRAMES) / sizeof(NO_REPLY_QUERY_FRAMES[0]); ++i) {
        const char *frame = NO_REPLY_QUERY_FRAMES[i];
        thalovant_ask_event event;
        CHECK_INT_EQ(thalovant_ask_classify(frame, strlen(frame), NULL, &event), THALOVANT_OK);
        CHECK_INT_EQ(event.kind, THALOVANT_ASK_IGNORE);
    }
}

/* Only the hub's word on this request says it finished. */
static void test_another_requests_handled_leaves_a_timeout(void)
{
    static const char *const frames[] = {
        "{\"msg_type\":\"bus\",\"payload\":{\"type\":\"ovos.utterance.handled\",\"data\":{},"
        "\"context\":{\"request_id\":\"req-other\"}}}",
        "{\"msg_type\":\"bus\",\"payload\":{\"type\":\"ovos.utterance.handled\",\"data\":{}}}",
    };
    ask_result got = run_ask(frames, sizeof(frames) / sizeof(frames[0]));
    CHECK_INT_EQ(got.ending, ENDS_TIMEOUT);
}

/* Speech too long to extract is refused, not ignored: a caller that checks the
 * return value does not report "nothing to say" about a hub that spoke. */
static void test_speech_too_long_to_read_is_not_nothing_said(void)
{
    char speech[THALOVANT_ASK_TEXT_MAX + 1];
    memset(speech, 'a', sizeof(speech) - 1);
    speech[sizeof(speech) - 1] = '\0';
    char speak[THALOVANT_ASK_TEXT_MAX + 160];
    snprintf(speak, sizeof(speak),
             "{\"msg_type\":\"bus\",\"payload\":{\"type\":\"speak\",\"data\":{\"utterance\":\"%s\"},"
             "\"context\":{\"request_id\":\"req-own\"}}}", speech);
    thalovant_ask_event event;
    CHECK_INT_EQ(thalovant_ask_classify(speak, strlen(speak), "req-own", &event),
                 THALOVANT_ERR_NOMEM);
    CHECK_INT_EQ(event.kind, THALOVANT_ASK_IGNORE);

    const char *const frames[] = {
        speak,
        "{\"msg_type\":\"bus\",\"payload\":{\"type\":\"ovos.utterance.handled\",\"data\":{},"
        "\"context\":{\"request_id\":\"req-own\"}}}",
    };
    ask_result got = run_ask(frames, sizeof(frames) / sizeof(frames[0]));
    CHECK(got.unreadable);
    CHECK(got.ending != ENDS_NO_REPLY);
}

void tlv_test_no_reply(void)
{
    test_every_bus_case_ends_the_way_its_vector_names();
    test_the_query_cases_are_outside_this_library();
    test_another_requests_handled_leaves_a_timeout();
    test_speech_too_long_to_read_is_not_nothing_said();
}
