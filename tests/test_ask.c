/*
 * The ask frame fixture is byte-identical to the Node SDK's emitBus output
 * for client.ask("what time is it") with pinned session/request ids
 * (captured from dist/src via JSON.stringify).
 */
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>

#include "harness.h"
#include "thalovant/ask.h"
#include "reply_claim_vectors.h"

static const char ASK_FRAME_FIXTURE[] =
    "{\"msg_type\":\"bus\",\"payload\":{\"type\":\"recognizer_loop:utterance\",\"data\":"
    "{\"utterances\":[\"what time is it\"],\"lang\":\"en-us\"},\"context\":{\"request_id\":"
    "\"req-1\",\"thalovant_request_id\":\"req-1\",\"session\":{\"session_id\":\"sess-1\","
    "\"site_id\":\"kitchen\",\"lang\":\"en-us\",\"request_id\":\"req-1\"}}},\"metadata\":{},"
    "\"route\":[],\"node\":null,\"target_site_id\":null,\"target_pubkey\":null,"
    "\"source_peer\":null}";

static void test_build_frame_matches_node(void)
{
    thalovant_ask_request request = { "what time is it", "en-us", "sess-1", "kitchen", "req-1" };
    char out[1024];
    int len = thalovant_ask_build_frame(&request, out, sizeof(out));
    CHECK(len > 0);
    CHECK_STR_EQ(out, ASK_FRAME_FIXTURE);
}

static void test_build_payload_escaping_and_defaults(void)
{
    thalovant_ask_request request = { "say \"hi\"", NULL, "s", NULL, "r" };
    char out[1024];
    int len = thalovant_ask_build_payload(&request, out, sizeof(out));
    CHECK(len > 0);
    CHECK_STR_EQ(out, "{\"type\":\"recognizer_loop:utterance\",\"data\":{\"utterances\":"
                      "[\"say \\\"hi\\\"\"],\"lang\":\"en-us\"},\"context\":{\"request_id\":"
                      "\"r\",\"thalovant_request_id\":\"r\",\"session\":{\"session_id\":\"s\","
                      "\"lang\":\"en-us\",\"request_id\":\"r\"}}}");
    thalovant_ask_request invalid = { "", "en-us", "s", NULL, "r" };
    CHECK_INT_EQ(thalovant_ask_build_payload(&invalid, out, sizeof(out)),
                 THALOVANT_ERR_INVALID);
}

static int classify(const char *frame, const char *request_id, thalovant_ask_event *event)
{
    return thalovant_ask_classify(frame, strlen(frame), request_id, event);
}

static void test_classify_waiting(void)
{
    const char *frame = "{\"msg_type\":\"bus\",\"payload\":{\"type\":\"thalovant.runtime.waiting\","
        "\"data\":{\"utterance\":\"not speech\"},\"context\":{\"request_id\":\"r\",\"thalovant_interim\":true}}}";
    const char *unmarked = "{\"msg_type\":\"bus\",\"payload\":{\"type\":\"thalovant.runtime.waiting\","
        "\"data\":{},\"context\":{\"request_id\":\"r\",\"thalovant_interim\":\"true\"}}}";
    thalovant_ask_event event;
    CHECK_INT_EQ(classify(frame, "r", &event), THALOVANT_OK);
    CHECK_INT_EQ(event.kind, THALOVANT_ASK_WAITING);
    CHECK_STR_EQ(event.text, "");
    CHECK(!event.is_failure);
    CHECK_INT_EQ(classify(frame, "other", &event), THALOVANT_OK);
    CHECK_INT_EQ(event.kind, THALOVANT_ASK_IGNORE);
    const char *malformed = "{\"msg_type\":\"bus\",\"payload\":{\"type\":\"thalovant.runtime.waiting\","
        "\"data\":{},\"context\":{\"request_id\":{},\"thalovant_interim\":true}}}";
    const char *nul = "{\"msg_type\":\"bus\",\"payload\":{\"type\":\"thalovant.runtime.waiting\","
        "\"data\":{},\"context\":{\"request_id\":\"r\\u0000other\",\"thalovant_interim\":true}}}";
    CHECK_INT_EQ(classify(malformed, "r", &event), THALOVANT_OK);
    CHECK_INT_EQ(event.kind, THALOVANT_ASK_IGNORE);
    CHECK_INT_EQ(classify(nul, "r", &event), THALOVANT_OK);
    CHECK_INT_EQ(event.kind, THALOVANT_ASK_IGNORE);
    CHECK_INT_EQ(classify(unmarked, "r", &event), THALOVANT_OK);
    CHECK_INT_EQ(event.kind, THALOVANT_ASK_IGNORE);
}

static void test_classify_speak(void)
{
    const char *speak =
        "{\"msg_type\":\"bus\",\"payload\":{\"type\":\"speak\",\"data\":{\"utterance\":"
        "\"It is noon.\"},\"context\":{\"request_id\":\"req-1\"}}}";
    thalovant_ask_event event;
    CHECK_INT_EQ(classify(speak, "req-1", &event), THALOVANT_OK);
    CHECK_INT_EQ(event.kind, THALOVANT_ASK_SPEAK);
    CHECK(!event.is_failure);
    CHECK_STR_EQ(event.text, "It is noon.");
    CHECK_STR_EQ(event.request_id, "req-1");

    /* ovos.utterance.speak counts as speak; request id may live in the
     * session or in data (Node's requestIdFromMapping fallbacks). */
    const char *speak_session =
        "{\"msg_type\":\"bus\",\"payload\":{\"type\":\"ovos.utterance.speak\",\"data\":"
        "{\"utterances\":[\"One\",\"Two\"]},\"context\":{\"session\":"
        "{\"thalovant_request_id\":\"req-1\"}}}}";
    CHECK_INT_EQ(classify(speak_session, "req-1", &event), THALOVANT_OK);
    CHECK_INT_EQ(event.kind, THALOVANT_ASK_SPEAK);
    CHECK_STR_EQ(event.text, "One");

    const char *speak_data =
        "{\"msg_type\":\"bus\",\"payload\":{\"type\":\"speak\",\"data\":{\"text\":\"hi\","
        "\"correlation_id\":\"req-1\"}}}";
    CHECK_INT_EQ(classify(speak_data, "req-1", &event), THALOVANT_OK);
    CHECK_INT_EQ(event.kind, THALOVANT_ASK_SPEAK);
    CHECK_STR_EQ(event.text, "hi");
}

static void test_classify_correlation(void)
{
    thalovant_ask_event event;
    /* Different request id: ignored. */
    const char *other =
        "{\"msg_type\":\"bus\",\"payload\":{\"type\":\"speak\",\"data\":{\"utterance\":\"x\"},"
        "\"context\":{\"request_id\":\"req-2\"}}}";
    CHECK_INT_EQ(classify(other, "req-1", &event), THALOVANT_OK);
    CHECK_INT_EQ(event.kind, THALOVANT_ASK_IGNORE);
    /* No request id at all: ignored under required correlation. */
    const char *anonymous =
        "{\"msg_type\":\"bus\",\"payload\":{\"type\":\"speak\",\"data\":{\"utterance\":\"x\"}}}";
    CHECK_INT_EQ(classify(anonymous, "req-1", &event), THALOVANT_OK);
    CHECK_INT_EQ(event.kind, THALOVANT_ASK_IGNORE);
    /* ...but accepted when the caller does not require correlation. */
    CHECK_INT_EQ(classify(anonymous, NULL, &event), THALOVANT_OK);
    CHECK_INT_EQ(event.kind, THALOVANT_ASK_SPEAK);
    /* Non-bus frames and unknown bus events are ignored. */
    const char *query = "{\"msg_type\":\"query\",\"payload\":{\"type\":\"speak\"}}";
    CHECK_INT_EQ(classify(query, NULL, &event), THALOVANT_OK);
    CHECK_INT_EQ(event.kind, THALOVANT_ASK_IGNORE);
    const char *unknown =
        "{\"msg_type\":\"bus\",\"payload\":{\"type\":\"mic.level\",\"data\":{}}}";
    CHECK_INT_EQ(classify(unknown, NULL, &event), THALOVANT_OK);
    CHECK_INT_EQ(event.kind, THALOVANT_ASK_IGNORE);
}

static void test_classify_terminal_events(void)
{
    thalovant_ask_event event;
    const char *handled =
        "{\"msg_type\":\"bus\",\"payload\":{\"type\":\"ovos.utterance.handled\",\"data\":{},"
        "\"context\":{\"request_id\":\"req-1\"}}}";
    CHECK_INT_EQ(classify(handled, "req-1", &event), THALOVANT_OK);
    CHECK_INT_EQ(event.kind, THALOVANT_ASK_HANDLED);
    CHECK(!event.is_failure);

    /* Legacy Mycroft name still classifies as an intent failure. */
    const char *intent_failure =
        "{\"msg_type\":\"bus\",\"payload\":{\"type\":\"complete_intent_failure\",\"data\":{},"
        "\"context\":{\"request_id\":\"req-1\"}}}";
    CHECK_INT_EQ(classify(intent_failure, "req-1", &event), THALOVANT_OK);
    CHECK_INT_EQ(event.kind, THALOVANT_ASK_INTENT_FAILURE);
    CHECK(event.is_failure);

    /* Current OVOS name (ovos.intent.unmatched) maps to the same failure so
     * an unmatched utterance is surfaced instead of waiting out the timeout. */
    const char *unmatched =
        "{\"msg_type\":\"bus\",\"payload\":{\"type\":\"ovos.intent.unmatched\",\"data\":{},"
        "\"context\":{\"request_id\":\"req-1\"}}}";
    CHECK_INT_EQ(classify(unmatched, "req-1", &event), THALOVANT_OK);
    CHECK_INT_EQ(event.kind, THALOVANT_ASK_INTENT_FAILURE);
    CHECK(event.is_failure);

    const char *denied =
        "{\"msg_type\":\"bus\",\"payload\":{\"type\":\"hive.policy.denied\",\"data\":"
        "{\"text\":\"policy says no\"},\"context\":{\"request_id\":\"req-1\"}}}";
    CHECK_INT_EQ(classify(denied, "req-1", &event), THALOVANT_OK);
    CHECK_INT_EQ(event.kind, THALOVANT_ASK_POLICY_DENIED);
    CHECK(event.is_failure);
    CHECK_STR_EQ(event.text, "policy says no");

    const char *timeout =
        "{\"msg_type\":\"bus\",\"payload\":{\"type\":\"hive.query.timeout\",\"data\":{},"
        "\"context\":{\"request_id\":\"req-1\"}}}";
    CHECK_INT_EQ(classify(timeout, "req-1", &event), THALOVANT_OK);
    CHECK_INT_EQ(event.kind, THALOVANT_ASK_QUERY_TIMEOUT);
    CHECK(event.is_failure);
}

static void test_normalize_text(void)
{
    char text[] = "  It   is\tnoon. \n";
    CHECK_INT_EQ(thalovant_ask_normalize_text(text), 11);
    CHECK_STR_EQ(text, "It is noon.");
    char empty[] = "   ";
    CHECK_INT_EQ(thalovant_ask_normalize_text(empty), 0);
    CHECK_STR_EQ(empty, "");
}

static void test_reply_claims(void)
{
    for (size_t i = 0; i < sizeof(REPLY_CLAIM_VECTORS) / sizeof(REPLY_CLAIM_VECTORS[0]); ++i) {
        const reply_claim_vector *v = &REPLY_CLAIM_VECTORS[i];
        /* Derive the assertion the way a real caller would: run the accessor
           over each correlated event's frame, not a transcribed bit, so a
           vectors edit that changes `metas` without changing `expected` would
           be caught here exactly like the skill-id derivation above. */
        bool asserted = false;
        for (size_t f = 0; f < v->frames; ++f) {
            if (thalovant_ask_event_claim_asserted(v->frame[f], strlen(v->frame[f]), "r")) {
                asserted = true;
            }
        }
        CHECK(thalovant_reply_claimed_with_meta(v->handled, v->failed, v->stages, v->count, asserted)
            == v->claimed);
        /* thalovant_reply_claimed is thalovant_reply_claimed_with_meta with no
           assertion, unconditionally -- not just on these vectors -- so a
           caller who never learned about 0.9.2 keeps its exact prior answer. */
        CHECK(thalovant_reply_claimed(v->handled, v->failed, v->stages, v->count)
            == thalovant_reply_claimed_with_meta(v->handled, v->failed, v->stages, v->count, false));
    }
    CHECK(!thalovant_reply_claimed(true, false, NULL, 1));
    CHECK(thalovant_reply_claimed(true, false, NULL, 0));
    /* A claim asserted on a failed reply never rescues it, and asserting on a
       plain intent reply is a no-op: both already covered by the vectors loop
       above via "assertion-cannot-rescue-a-failed-reply" and
       "assertion-on-an-intent-reply-is-a-no-op", spelled out here too since
       they are the two invariants the porting notes call out explicitly. */
    const char *fallback_stage = "ovos-fallback-pipeline-plugin";
    CHECK(!thalovant_reply_claimed_with_meta(true, true, &fallback_stage, 1, true));
    CHECK(thalovant_reply_claimed_with_meta(true, false, &fallback_stage, 1, true));
    CHECK(!thalovant_reply_claimed_with_meta(true, false, &fallback_stage, 1, false));

    /* thalovant_ask_event_claim_asserted itself: only a literal JSON `true`
       under payload.data.meta.thalovant_claimed counts. */
    CHECK(thalovant_ask_event_claim_asserted(
        "{\"msg_type\":\"bus\",\"payload\":{\"type\":\"speak\",\"data\":{\"utterance\":\"x\",\"meta\":{\"thalovant_claimed\":true}},\"context\":{\"request_id\":\"r\"}}}",
        strlen("{\"msg_type\":\"bus\",\"payload\":{\"type\":\"speak\",\"data\":{\"utterance\":\"x\",\"meta\":{\"thalovant_claimed\":true}},\"context\":{\"request_id\":\"r\"}}}"),
        "r"));
    CHECK(!thalovant_ask_event_claim_asserted(
        "{\"msg_type\":\"bus\",\"payload\":{\"type\":\"speak\",\"data\":{\"utterance\":\"x\",\"meta\":{\"thalovant_claimed\":false}},\"context\":{\"request_id\":\"r\"}}}",
        strlen("{\"msg_type\":\"bus\",\"payload\":{\"type\":\"speak\",\"data\":{\"utterance\":\"x\",\"meta\":{\"thalovant_claimed\":false}},\"context\":{\"request_id\":\"r\"}}}"),
        "r"));
    CHECK(!thalovant_ask_event_claim_asserted(
        "{\"msg_type\":\"bus\",\"payload\":{\"type\":\"speak\",\"data\":{\"utterance\":\"x\",\"meta\":{\"thalovant_claimed\":\"true\"}},\"context\":{\"request_id\":\"r\"}}}",
        strlen("{\"msg_type\":\"bus\",\"payload\":{\"type\":\"speak\",\"data\":{\"utterance\":\"x\",\"meta\":{\"thalovant_claimed\":\"true\"}},\"context\":{\"request_id\":\"r\"}}}"),
        "r"));
    CHECK(!thalovant_ask_event_claim_asserted(
        "{\"msg_type\":\"bus\",\"payload\":{\"type\":\"speak\",\"data\":{\"utterance\":\"x\"},\"context\":{\"request_id\":\"r\"}}}",
        strlen("{\"msg_type\":\"bus\",\"payload\":{\"type\":\"speak\",\"data\":{\"utterance\":\"x\"},\"context\":{\"request_id\":\"r\"}}}"),
        "r"));
    CHECK(!thalovant_ask_event_claim_asserted(
        "{\"msg_type\":\"bus\",\"payload\":{\"type\":\"speak\",\"data\":{\"utterance\":\"x\",\"meta\":{\"thalovant_claimed\":true}},\"context\":{\"request_id\":\"r\"}}}",
        strlen("{\"msg_type\":\"bus\",\"payload\":{\"type\":\"speak\",\"data\":{\"utterance\":\"x\",\"meta\":{\"thalovant_claimed\":true}},\"context\":{\"request_id\":\"r\"}}}"),
        "other"));

    char out[64];
    const char *frame = "{\"msg_type\":\"bus\",\"payload\":{\"type\":\"speak\",\"data\":{\"utterance\":\"x\"},\"context\":{\"request_id\":\"r\",\"pipeline_id\":\"ovos-fallback-pipeline-plugin\",\"skill_id\":\"weather.skill\"}}}";
    CHECK_INT_EQ(thalovant_ask_event_pipeline_id(frame, strlen(frame), "r", out, sizeof(out)), 29);
    CHECK_STR_EQ(out, "ovos-fallback-pipeline-plugin");
    CHECK_INT_EQ(thalovant_ask_event_skill_id(frame, strlen(frame), "r", out, sizeof(out)), 13);
    CHECK_STR_EQ(out, "weather.skill");

    /* The shared cases, not one hand-written frame. `expected.skill_ids` used
       to be validated by nothing on this side: the header carried pipeline ids
       only, so editing it passed `make test` untouched. First-seen and unique,
       the same rule the other SDKs apply. */
    for (size_t i = 0; i < sizeof(REPLY_SKILL_VECTORS) / sizeof(REPLY_SKILL_VECTORS[0]); ++i) {
        const reply_skill_vector *v = &REPLY_SKILL_VECTORS[i];
        /* As wide as the generated vectors: a fixed width would quietly stop
           counting once a shared case named more skills than it holds. */
        const char *seen[sizeof(v->skills) / sizeof(v->skills[0])];
        size_t count = 0;
        for (size_t f = 0; f < v->frames; ++f) {
            char id[128];
            int len = thalovant_ask_event_skill_id(v->frame[f], strlen(v->frame[f]), "r", id, sizeof(id));
            if (len <= 0) continue;
            bool already = false;
            for (size_t k = 0; k < count; ++k) {
                if (strcmp(seen[k], id) == 0) { already = true; break; }
            }
            if (already) continue;
            /* One id more than the case expects is a failure, and it must stop
               here: v->skills has nothing at that index to compare against. */
            CHECK(count < v->count);
            if (count >= v->count) break;
            /* Point at the vector's copy: `id` is reused every iteration. */
            CHECK_STR_EQ(id, v->skills[count]);
            seen[count] = v->skills[count];
            count++;
        }
        CHECK_INT_EQ((int)count, (int)v->count);
    }
    CHECK_INT_EQ(thalovant_ask_event_pipeline_id(frame, strlen(frame), "other", out, sizeof(out)), THALOVANT_ERR_MISSING);
    CHECK_STR_EQ(out, "");
    CHECK_INT_EQ(thalovant_ask_event_pipeline_id(frame, strlen(frame), "r", out, 2), THALOVANT_ERR_NOMEM);
    CHECK_STR_EQ(out, "");
    CHECK_INT_EQ(thalovant_ask_event_pipeline_id(frame, strlen(frame), "r", NULL, 4), THALOVANT_ERR_INVALID);
    { const char *bad = "{\"msg_type\":\"bus\",\"payload\":{\"type\":\"speak\",\"data\":{},\"context\":{\"pipeline_id\":[]}}}";
      CHECK_INT_EQ(thalovant_ask_event_pipeline_id(bad, strlen(bad), NULL, out, sizeof(out)), THALOVANT_ERR_MISSING); CHECK_STR_EQ(out, ""); }
    { const char *bad = "{\"msg_type\":\"bus\",\"payload\":{\"type\":\"speak\",\"data\":{},\"context\":{\"pipeline_id\":\"\"}}}";
      CHECK_INT_EQ(thalovant_ask_event_pipeline_id(bad, strlen(bad), NULL, out, sizeof(out)), THALOVANT_ERR_MISSING); CHECK_STR_EQ(out, ""); }
    { const char *bad = "{\"msg_type\":\"bus\",\"payload\":{\"type\":\"speak\",\"data\":{},\"context\":{\"pipeline_id\":\"a\\u0000fallback\"}}}";
      CHECK_INT_EQ(thalovant_ask_event_pipeline_id(bad, strlen(bad), NULL, out, sizeof(out)), THALOVANT_ERR_INVALID); CHECK_STR_EQ(out, ""); }
}

/* Appends to a test frame; false (and nothing written past the end) when it
 * would not fit. */
static bool frame_append(char *buf, size_t cap, size_t *len, const char *fmt, ...)
{
    if (*len >= cap) return false;
    va_list ap;
    va_start(ap, fmt);
    int w = vsnprintf(buf + *len, cap - *len, fmt, ap);
    va_end(ap);
    if (w < 0 || (size_t)w >= cap - *len) return false;
    *len += (size_t)w;
    return true;
}

/* A speak that carries a screen card (a forecast: hours and days) needs more
 * than the default 256 tokens; with a pool it is read (0.11.0). */
static void test_classify_with_token_pool(void)
{
    static char frame[16384];
    size_t n = 0;
    bool fits = frame_append(frame, sizeof(frame), &n, "%s",
        "{\"msg_type\":\"bus\",\"payload\":{\"type\":\"ovos.utterance.speak\",\"data\":"
        "{\"utterance\":\"In Saint-Zo\u00e9 it is -2 degrees.\",\"meta\":{\"display\":{\"hours\":[");
    for (int i = 0; i < 40 && fits; i++) {
        fits = frame_append(frame, sizeof(frame), &n, "%s{\"label\":\"%d h\",\"icon\":\"rain\",\"temp\":\"%d\"}",
                            i ? "," : "", i, i - 3);
    }
    fits = fits && frame_append(frame, sizeof(frame), &n, "%s",
        "]},\"skill\":\"thalovant-skill-weather.thalovant\"}},\"context\":{\"request_id\":\"req-1\","
        "\"skill_id\":\"thalovant-skill-weather.thalovant\"}}}");
    CHECK(fits);
    int need = thalovant_json_count(frame, n);
    CHECK(need > THALOVANT_ASK_STACK_TOKENS);
    CHECK_INT_EQ(thalovant_ask_token_cap(), THALOVANT_ASK_STACK_TOKENS);

    thalovant_ask_event event;
    CHECK_INT_EQ(thalovant_ask_classify(frame, n, "req-1", &event), THALOVANT_ERR_NOMEM);

    static thalovant_json_tok pool[1024];
    thalovant_ask_use_tokens(pool, 1024);
    CHECK_INT_EQ(thalovant_ask_token_cap(), 1024);
    CHECK_INT_EQ(thalovant_ask_classify(frame, n, "req-1", &event), THALOVANT_OK);
    CHECK_INT_EQ(event.kind, THALOVANT_ASK_SPEAK);
    CHECK_STR_EQ(event.text, "In Saint-Zo\xc3\xa9 it is -2 degrees.");
    char skill[64];
    CHECK(thalovant_ask_event_skill_id(frame, n, "req-1", skill, sizeof(skill)) > 0);
    CHECK_STR_EQ(skill, "thalovant-skill-weather.thalovant");

    /* A pool smaller than the frame still says so. */
    thalovant_ask_use_tokens(pool, need - 1);
    CHECK_INT_EQ(thalovant_ask_classify(frame, n, "req-1", &event), THALOVANT_ERR_NOMEM);
    thalovant_ask_use_tokens(pool, need);
    CHECK_INT_EQ(thalovant_ask_classify(frame, n, "req-1", &event), THALOVANT_OK);

    /* NULL goes back to the stack. */
    thalovant_ask_use_tokens(NULL, 1024);
    CHECK_INT_EQ(thalovant_ask_token_cap(), THALOVANT_ASK_STACK_TOKENS);
    CHECK_INT_EQ(thalovant_ask_classify(frame, n, "req-1", &event), THALOVANT_ERR_NOMEM);
}

void tlv_test_ask(void)
{
    test_reply_claims();
    test_build_frame_matches_node();
    test_build_payload_escaping_and_defaults();
    test_classify_waiting();
    test_classify_speak();
    test_classify_correlation();
    test_classify_terminal_events();
    test_classify_with_token_pool();
    test_normalize_text();
}
