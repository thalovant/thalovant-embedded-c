/*
 * A wake word confirmed by the hub, the device's side of the exchange.
 * Parsing and message building only: no sockets, no clock, no allocation, and
 * nothing about any model. The device detects with whatever it has; this is
 * how it asks its hub whether that was the word.
 *
 *   1. A hub that can confirm sends the bus message "thalovant.wake.verifier"
 *      once the connection is up: {"version": 1, "word": "...", "max_ms": 4000,
 *      "codecs": ["mulaw", "adpcm"], "after_check": true, "model": "..."}. Parse it with
 *      thalovant_wake_verifier_parse(), and forget it when the connection
 *      drops: the announcement is per connection. A hub that announced nothing
 *      must not be asked -- it would treat the clip as a question.
 *   2. At a trigger the device sends the audio from around it as ONE BINARY
 *      message: thalovant_wake_check_header() writes its header, the clip
 *      follows (16 kHz mono; 16-bit little-endian PCM, or a codec of
 *      thalovant/audio_codec.h that the hub listed).
 *   3. The hub answers "thalovant.wake.verdict": {"id": "7", "confirmed":
 *      true | false | null, "score": 0.98, "reason": "...", "ms": 52,
 *      "score_ms": 40}. null means it did not score the clip, and the device
 *      decides alone.
 *   4. No answer is also an answer: thalovant_wake_wait says when to stop
 *      waiting and decide alone.
 *   5. To a hub that says "after_check", the question itself may start to go
 *      while its verdict is awaited: thalovant_wake_question_header(). The hub
 *      drops it unless the check was the word.
 *
 * Both messages are rare. thalovant_json_mentions() tells the frames worth
 * parsing from the others without a token: ask it for
 * THALOVANT_WAKE_VERIFIER_TYPE before thalovant_wake_verifier_parse() and for
 * THALOVANT_WAKE_VERDICT_TYPE before thalovant_wake_verdict_parse(). One
 * filter does not serve both: an announcement does not hold the verdict's
 * type.
 *
 * The parsers take a whole decrypted HiveMessage frame and a caller-provided
 * token pool (64 tokens are enough for both messages with a small context).
 */
#ifndef THALOVANT_WAKE_CHECK_H
#define THALOVANT_WAKE_CHECK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "thalovant/audio_codec.h"
#include "thalovant/error.h"
#include "thalovant/json.h"

#define THALOVANT_WAKE_VERIFIER_TYPE "thalovant.wake.verifier"
#define THALOVANT_WAKE_VERDICT_TYPE "thalovant.wake.verdict"
/* The version of the exchange these helpers speak. */
#define THALOVANT_WAKE_CHECK_VERSION 1
#define THALOVANT_WAKE_WORD_MAX 48
#define THALOVANT_WAKE_MODEL_MAX 32

typedef struct {
    int version;
    char word[THALOVANT_WAKE_WORD_MAX]; /* the word the hub confirms */
    uint32_t max_ms;                    /* the longest clip it scores; 0: not said */
    bool mulaw;                         /* "codecs" lists "mulaw" */
    bool adpcm;                         /* "codecs" lists "adpcm" */
    bool after_check;                   /* it takes a question begun before its verdict */
    /* The hub's name for the model it scores with (0.13.0); "" when it gave
     * none, or one that does not fit. Scores of two models do not compare: a
     * rule built on a score holds for the model it was measured with. */
    char model[THALOVANT_WAKE_MODEL_MAX];
} thalovant_wake_verifier;

/*
 * Read a hub's announcement. Returns THALOVANT_OK and fills `out`;
 * THALOVANT_ERR_MISSING for any other message; THALOVANT_ERR_UNSUPPORTED for
 * an announcement of a version below THALOVANT_WAKE_CHECK_VERSION;
 * THALOVANT_ERR_INVALID for one without a usable version and word; or the
 * tokenizer's error. On anything but THALOVANT_OK `out` is zeroed, which is
 * "no hub confirms".
 */
int thalovant_wake_verifier_parse(const char *frame, size_t len, thalovant_json_tok *toks,
                                  int max_toks, thalovant_wake_verifier *out);

/*
 * Whether the hub confirms the word the device listens for: `name` (the
 * device's name for its wake word) contains the hub's `word`, ASCII case
 * ignored. "thalovant" is in "Hey Thalovant" and not in "Okay Nabu".
 */
bool thalovant_wake_verifier_confirms(const thalovant_wake_verifier *v, const char *name);

typedef enum {
    THALOVANT_WAKE_NOT_SCORED = 0, /* "confirmed": null: decide alone */
    THALOVANT_WAKE_REJECTED,       /* "confirmed": false: not the word */
    THALOVANT_WAKE_CONFIRMED       /* "confirmed": true: the word */
} thalovant_wake_answer;

/* Why a clip was not scored. */
typedef enum {
    THALOVANT_WAKE_REASON_NONE = 0,     /* it was scored, or no reason was given */
    THALOVANT_WAKE_REASON_NO_VERIFIER,  /* the hub's model is not open */
    THALOVANT_WAKE_REASON_NOT_ALLOWED,  /* this connection may not ask */
    THALOVANT_WAKE_REASON_AUDIO_FORMAT, /* not 16 kHz 16-bit, or an unknown codec */
    THALOVANT_WAKE_REASON_CLIP_LENGTH,  /* too short or too long */
    THALOVANT_WAKE_REASON_RATE,         /* too many checks from this connection */
    THALOVANT_WAKE_REASON_BUSY,         /* too many checks waiting at the hub */
    THALOVANT_WAKE_REASON_ERROR,        /* the hub failed on it */
    THALOVANT_WAKE_REASON_OTHER         /* a reason added after this library */
} thalovant_wake_reason;

typedef struct {
    bool has_id; /* false: the id was absent or not one of ours */
    uint32_t id; /* the id the check was sent under */
    thalovant_wake_answer answer;
    thalovant_wake_reason reason;
    int score_permille; /* the hub's score x 1000, or -1 when it gave none */
    /* The same score x 1,000,000, for a comparison that rounding to thousandths
     * would change; -1 when it gave none (0.13.0). */
    int32_t score_millionths;
    /* How long the hub took, in whole ms; -1 when it did not say (0.13.0). */
    int hub_ms;   /* from the whole check in to its answer out ("ms") */
    int score_ms; /* of that, the scoring itself ("score_ms") */
} thalovant_wake_verdict;

/*
 * Read a hub's verdict. Returns THALOVANT_OK and fills `out`;
 * THALOVANT_ERR_MISSING for any other message; THALOVANT_ERR_INVALID for a
 * verdict with no usable "confirmed" (has_id and id are filled in all the
 * same, so that a device can stop waiting for that check); or the tokenizer's
 * error.
 */
int thalovant_wake_verdict_parse(const char *frame, size_t len, thalovant_json_tok *toks,
                                 int max_toks, thalovant_wake_verdict *out);

/*
 * Write the header of a check's BINARY message (bin_type
 * THALOVANT_HM_BIN_STT_AUDIO_TRANSCRIBE, metadata with "wake_check": "<id>");
 * the clip, already in `codec`, follows it.
 *
 * `lang` is a language tag ("fr-FR"): letters, digits, '-' and '_' only.
 *
 * Returns THALOVANT_OK with *out_len set; THALOVANT_ERR_UNSUPPORTED when
 * `codec` is compressed and `v` does not list it (send PCM instead);
 * THALOVANT_ERR_INVALID for NULL arguments, a `v` that announced nothing or a
 * bad `lang`; THALOVANT_ERR_NOMEM when `cap` is too small.
 */
int thalovant_wake_check_header(const thalovant_wake_verifier *v, uint32_t id, const char *lang,
                                thalovant_audio_codec codec, uint8_t *out, size_t cap,
                                size_t *out_len);

/*
 * Write the header of a question's BINARY message sent while the verdict on
 * check `id` is awaited (0.13.0): metadata with "after_check": "<id>", and the
 * question's 16 kHz 16-bit PCM follows. The hub drops the question unless that
 * check was the word, so a question that must be asked anyway is sent again
 * after a verdict that was not a yes.
 *
 * `lang` and the results as thalovant_wake_check_header();
 * THALOVANT_ERR_UNSUPPORTED when `v` does not say after_check (that hub would
 * answer the question whatever its verdict).
 */
int thalovant_wake_question_header(const thalovant_wake_verifier *v, uint32_t id, const char *lang,
                                   uint8_t *out, size_t cap, size_t *out_len);

/* ------------------------------------------- how long to wait for the hub */

/* Defaults measured on the Thalovant Mini (an ESP32-S3 on Wi-Fi). */
#define THALOVANT_WAKE_DEADLINE_MS 1000u  /* from the trigger */
#define THALOVANT_WAKE_AFTER_OUT_MS 600u  /* from the clip's last byte out, when that is later */
#define THALOVANT_WAKE_CAP_MS 2500u       /* from the trigger, whatever the upload does */

typedef enum {
    THALOVANT_WAKE_WAIT = 0, /* no decision yet */
    THALOVANT_WAKE_OPEN,     /* the hub confirmed: start the turn */
    THALOVANT_WAKE_CLOSE,    /* the hub said no: end it quietly */
    THALOVANT_WAKE_ALONE     /* no verdict will come: apply the device's own cutoff */
} thalovant_wake_decision;

typedef struct {
    uint32_t deadline_ms, after_out_ms, cap_ms;
    uint32_t id;
    uint32_t asked_ms, out_ms;
    bool pending, out;
} thalovant_wake_wait;

/* Set the three times; 0 takes the default above for each. */
void thalovant_wake_wait_init(thalovant_wake_wait *w, uint32_t deadline_ms, uint32_t after_out_ms,
                              uint32_t cap_ms);

/* A check was started under `id` at `now_ms`. It replaces any earlier one. */
void thalovant_wake_wait_begin(thalovant_wake_wait *w, uint32_t id, uint32_t now_ms);

/* The clip's last byte left the device. Until then the deadline does not end
 * the wait (the hub cannot have scored it); the cap does. */
void thalovant_wake_wait_sent(thalovant_wake_wait *w, uint32_t now_ms);

/*
 * A verdict arrived. OPEN, CLOSE or ALONE (not scored) decide the pending
 * check; WAIT when nothing is pending or the verdict is for another check, so
 * a late answer never closes a later turn.
 */
thalovant_wake_decision thalovant_wake_wait_verdict(thalovant_wake_wait *w,
                                                    const thalovant_wake_verdict *verdict);

/* The connection dropped, or the check could not be sent: ALONE if one was
 * pending, WAIT otherwise. */
thalovant_wake_decision thalovant_wake_wait_abandon(thalovant_wake_wait *w);

/* Time passed. ALONE, once, when the wait is over; WAIT otherwise. */
thalovant_wake_decision thalovant_wake_wait_poll(thalovant_wake_wait *w, uint32_t now_ms);

#endif /* THALOVANT_WAKE_CHECK_H */
