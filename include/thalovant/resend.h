/*
 * When a question may be sent again after the link to the hub dropped, and
 * when it must not. Transport-agnostic: no sockets, no clock, no allocation.
 * The caller says what happened and what time it is, and is told whether to
 * send.
 *
 * A link that drops as somebody finishes speaking is usually back within a
 * second or two. The rule, the same in every Thalovant SDK:
 *
 *   - a question of which nothing was handed to the transport waits for the
 *     link, at most `wait_ms` (6 s by default), and is then sent, once;
 *   - an ask (an utterance, or STT_AUDIO_HANDLE audio, which the hub handles
 *     as an utterance) of which ANY byte may have been written is never sent
 *     again: the hub runs every copy it receives, so a light would be
 *     switched twice or two timers set;
 *   - audio sent only to be transcribed (STT_AUDIO_TRANSCRIBE) may go again
 *     even after part of it left: the hub only answers with words, and the
 *     question is asked once the words are back;
 *   - a hub that was not reachable when the question began is not waited for;
 *   - one question is sent again once at most.
 *
 * Times are milliseconds from any monotonic 32-bit clock; wrap-around is fine.
 * "generation" is a counter the caller increments every time a connection
 * becomes ready, so that a new connection can be told from the old one.
 *
 *   thalovant_resend r;
 *   thalovant_resend_init(&r, 0);
 *   ...
 *   if (!send_ask(...) && !thalovant_resend_hold(&r, THALOVANT_RESEND_ASK,
 *                                               written, link_was_up, gen, now))
 *       report_failure();
 *   ...
 *   every loop turn:
 *   switch (thalovant_resend_poll(&r, link_ready, gen, now)) {
 *   case THALOVANT_RESEND_SEND:    send it again; break;
 *   case THALOVANT_RESEND_GIVE_UP: report_failure(); break;
 *   default:                       break;
 *   }
 */
#ifndef THALOVANT_RESEND_H
#define THALOVANT_RESEND_H

#include <stdbool.h>
#include <stdint.h>

/* How long a question waits for its link, from the failed send. */
#define THALOVANT_RESEND_WAIT_MS 6000u
/* On the connection that refused it (no new one since), the pause before the
 * one retry: a link that is going drops within it. */
#define THALOVANT_RESEND_SAME_LINK_MS 1000u

typedef enum {
    /* Running it twice does something twice. */
    THALOVANT_RESEND_ASK = 0,
    /* The hub only transcribes it; a second copy does nothing. */
    THALOVANT_RESEND_TRANSCRIBE = 1
} thalovant_resend_kind;

typedef enum {
    THALOVANT_RESEND_WAIT = 0, /* nothing to do now */
    THALOVANT_RESEND_SEND,     /* send the kept question now; it is the last try */
    THALOVANT_RESEND_GIVE_UP   /* the link was not back in time: say it failed */
} thalovant_resend_action;

typedef struct {
    uint32_t wait_ms;
    uint32_t since_ms;   /* when the send failed */
    uint32_t generation; /* the connection it failed on */
    bool held;           /* a question waits to go again */
    bool used;           /* this question was kept once already */
} thalovant_resend;

/* A new question. `wait_ms` 0 means THALOVANT_RESEND_WAIT_MS; pass the time
 * the question has left if that is shorter. */
void thalovant_resend_init(thalovant_resend *r, uint32_t wait_ms);

/*
 * A send of the question failed, at `now_ms`, on connection `generation`.
 *
 * `may_have_left`: any byte of it may have been handed to the socket. Say
 * true when the transport cannot tell.
 * `link_was_up`: the link was ready when the question began.
 *
 * True: the question is kept, poll with thalovant_resend_poll(). False: it
 * must not be sent again; report the failure.
 */
bool thalovant_resend_hold(thalovant_resend *r, thalovant_resend_kind kind, bool may_have_left,
                           bool link_was_up, uint32_t generation, uint32_t now_ms);

/*
 * What to do with a kept question now. SEND and GIVE_UP are each returned
 * once, and the question is no longer kept after either. SEND is never
 * returned once `wait_ms` has passed, even if the link is back by then.
 */
thalovant_resend_action thalovant_resend_poll(thalovant_resend *r, bool ready,
                                              uint32_t generation, uint32_t now_ms);

/*
 * A question's audio left whole on connection `sent_generation`, to be
 * transcribed, and its words have not come (0.13.0). True: they never will,
 * because that connection is gone (the link is not `ready`, or `generation` is
 * a newer one's), so nobody need wait for a deadline: hold the recording as
 * THALOVANT_RESEND_TRANSCRIBE. False: keep waiting. Not for an ask: that its
 * answer is lost does not say that it did not run.
 */
bool thalovant_resend_words_lost(bool ready, uint32_t generation, uint32_t sent_generation);

/* The person cancelled, or a newer question replaced this one: keep nothing. */
void thalovant_resend_cancel(thalovant_resend *r);

#endif /* THALOVANT_RESEND_H */
