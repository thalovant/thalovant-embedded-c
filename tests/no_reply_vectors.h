/* Generated from the shared Python no-reply-vectors.json. */
/* Regenerate with tools/generate-no-reply-vectors.mjs; do not edit. */
typedef enum { ENDS_REPLY, ENDS_UNANSWERED, ENDS_NO_REPLY, ENDS_TIMEOUT } ask_ending;

/* A bus case: what arrives, in order, and how the ask has to end. */
typedef struct {
  const char *name;
  ask_ending ending;
  const char *text;
  size_t frames;
  const char *frame[2];
} no_reply_vector;
static const no_reply_vector NO_REPLY_VECTORS[] = {
    {"handled with nothing said is no reply", ENDS_NO_REPLY, "", 1, {"{\"msg_type\":\"bus\",\"payload\":{\"type\":\"ovos.utterance.handled\",\"data\":{},\"context\":{\"request_id\":\"req-own\"}}}"}},
    {"nothing at all before the deadline is a timeout", ENDS_TIMEOUT, "", 0, {NULL}},
    {"speech then handled is a reply", ENDS_REPLY, "hello", 2, {"{\"msg_type\":\"bus\",\"payload\":{\"type\":\"speak\",\"data\":{\"utterance\":\"hello\"},\"context\":{\"request_id\":\"req-own\"}}}", "{\"msg_type\":\"bus\",\"payload\":{\"type\":\"ovos.utterance.handled\",\"data\":{},\"context\":{\"request_id\":\"req-own\"}}}"}},
    {"an unmatched intent then handled is unanswered", ENDS_UNANSWERED, "", 2, {"{\"msg_type\":\"bus\",\"payload\":{\"type\":\"ovos.intent.unmatched\",\"data\":{\"utterance\":\"blorp\"},\"context\":{\"request_id\":\"req-own\"}}}", "{\"msg_type\":\"bus\",\"payload\":{\"type\":\"ovos.utterance.handled\",\"data\":{},\"context\":{\"request_id\":\"req-own\"}}}"}},
};

/* The query cases, which this library cannot express, and their events. */
#define NO_REPLY_QUERY_CASES 2
static const char *const NO_REPLY_QUERY_FRAMES[] = {
    "{\"msg_type\":\"query\",\"payload\":{\"msg_type\":\"bus\",\"payload\":{\"type\":\"hive.query.complete\",\"data\":{},\"context\":{\"request_id\":\"req-own\"}}},\"metadata\":{\"query_id\":\"req-own\"}}",
    "{\"msg_type\":\"bus\",\"payload\":{\"type\":\"hive.query.complete\",\"data\":{},\"context\":{\"request_id\":\"req-own\"}}}",
};
