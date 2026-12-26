/*
 * When a question may be sent again after the link dropped. A small model of a
 * hub behind a connection that can be cut counts what the hub received.
 */
#include <stdint.h>

#include "harness.h"
#include "thalovant/resend.h"

typedef struct {
    bool ready;
    uint32_t generation;
    int cut_after; /* bytes the link still takes before it is cut; -1: never */
    int received;  /* whole questions the hub has */
} link_model;

/* Send a 10-byte question. Returns true when all of it was accepted;
 * *written says whether any byte was. */
static bool send_question(link_model *l, bool *written)
{
    *written = false;
    if (!l->ready) return false;
    if (l->cut_after >= 0 && l->cut_after < 10) {
        *written = l->cut_after > 0;
        l->ready = false;
        l->cut_after = -1;
        return false;
    }
    *written = true;
    l->received++;
    return true;
}

/* Ask once, then run the device's loop for ten seconds, the link coming back
 * at `back_at` ms (0: never). Returns how often a send was attempted. */
static int ask(link_model *l, thalovant_resend_kind kind, uint32_t back_at, bool *gave_up)
{
    thalovant_resend r;
    bool written;
    bool was_up = l->ready || l->cut_after >= 0;
    int attempts = 1;
    uint32_t now;
    *gave_up = false;
    thalovant_resend_init(&r, 0);
    if (l->cut_after == -2) { /* down already, though it was up */
        l->cut_after = -1;
        was_up = true;
    }
    if (send_question(l, &written)) return attempts;
    if (!thalovant_resend_hold(&r, kind, written, was_up, l->generation, 0)) {
        *gave_up = true;
    }
    for (now = 100; now <= 10000; now += 100) {
        if (back_at != 0 && now == back_at) {
            l->ready = true;
            l->generation++;
        }
        switch (thalovant_resend_poll(&r, l->ready, l->generation, now)) {
        case THALOVANT_RESEND_SEND:
            attempts++;
            if (!send_question(l, &written) &&
                !thalovant_resend_hold(&r, kind, written, true, l->generation, now))
                *gave_up = true;
            break;
        case THALOVANT_RESEND_GIVE_UP:
            *gave_up = true;
            break;
        default: break;
        }
    }
    return attempts;
}

void tlv_test_resend(void)
{
    thalovant_resend r;
    link_model l;
    bool gave_up;

    /* Down as the question ends, back after 1.5 s: it goes, once. */
    l = (link_model){false, 1, -2, 0};
    CHECK_INT_EQ(ask(&l, THALOVANT_RESEND_ASK, 1500, &gave_up), 2);
    CHECK_INT_EQ(l.received, 1);
    CHECK(!gave_up);

    /* Cut before the first byte: the same. */
    l = (link_model){true, 1, 0, 0};
    CHECK_INT_EQ(ask(&l, THALOVANT_RESEND_ASK, 1500, &gave_up), 2);
    CHECK_INT_EQ(l.received, 1);

    /* Cut after some of it left: an ask is never sent again. */
    l = (link_model){true, 1, 4, 0};
    CHECK_INT_EQ(ask(&l, THALOVANT_RESEND_ASK, 1500, &gave_up), 1);
    CHECK_INT_EQ(l.received, 0);
    CHECK(gave_up);

    /* The same cut on audio that is only transcribed: it goes again. */
    l = (link_model){true, 1, 4, 0};
    CHECK_INT_EQ(ask(&l, THALOVANT_RESEND_TRANSCRIBE, 1500, &gave_up), 2);
    CHECK_INT_EQ(l.received, 1);

    /* A link that takes everything: one send. */
    l = (link_model){true, 1, -1, 0};
    CHECK_INT_EQ(ask(&l, THALOVANT_RESEND_ASK, 0, &gave_up), 1);
    CHECK_INT_EQ(l.received, 1);

    /* A hub that was away all along is not waited for. */
    l = (link_model){false, 1, -1, 0};
    CHECK_INT_EQ(ask(&l, THALOVANT_RESEND_ASK, 1500, &gave_up), 1);
    CHECK_INT_EQ(l.received, 0);
    CHECK(gave_up);

    /* Never back: given up on, nothing sent. */
    l = (link_model){false, 1, -2, 0};
    CHECK_INT_EQ(ask(&l, THALOVANT_RESEND_ASK, 0, &gave_up), 1);
    CHECK(gave_up);

    /* Back after the window: too late to send. */
    l = (link_model){false, 1, -2, 0};
    CHECK_INT_EQ(ask(&l, THALOVANT_RESEND_ASK, 6500, &gave_up), 1);
    CHECK_INT_EQ(l.received, 0);
    CHECK(gave_up);

    /* Once only, even if the retry fails with nothing written. */
    thalovant_resend_init(&r, 0);
    CHECK(thalovant_resend_hold(&r, THALOVANT_RESEND_ASK, false, true, 1, 0));
    CHECK_INT_EQ(thalovant_resend_poll(&r, true, 2, 300), THALOVANT_RESEND_SEND);
    CHECK(!thalovant_resend_hold(&r, THALOVANT_RESEND_ASK, false, true, 2, 300));
    CHECK_INT_EQ(thalovant_resend_poll(&r, true, 3, 900), THALOVANT_RESEND_WAIT);

    /* On the same connection it waits a second first. */
    thalovant_resend_init(&r, 0);
    CHECK(thalovant_resend_hold(&r, THALOVANT_RESEND_ASK, false, true, 5, 1000));
    CHECK_INT_EQ(thalovant_resend_poll(&r, true, 5, 1999), THALOVANT_RESEND_WAIT);
    CHECK_INT_EQ(thalovant_resend_poll(&r, true, 5, 2000), THALOVANT_RESEND_SEND);

    /* A shorter wait, the caller's own time. */
    thalovant_resend_init(&r, 800);
    CHECK(thalovant_resend_hold(&r, THALOVANT_RESEND_ASK, false, true, 1, 0));
    CHECK_INT_EQ(thalovant_resend_poll(&r, true, 2, 800), THALOVANT_RESEND_GIVE_UP);
    CHECK_INT_EQ(thalovant_resend_poll(&r, true, 2, 900), THALOVANT_RESEND_WAIT);

    /* Cancelled: nothing goes. */
    thalovant_resend_init(&r, 0);
    CHECK(thalovant_resend_hold(&r, THALOVANT_RESEND_ASK, false, true, 1, 0));
    thalovant_resend_cancel(&r);
    CHECK_INT_EQ(thalovant_resend_poll(&r, true, 2, 100), THALOVANT_RESEND_WAIT);

    /* Words awaited on a connection that is gone will not come. */
    CHECK(!thalovant_resend_words_lost(true, 4, 4));
    CHECK(thalovant_resend_words_lost(false, 4, 4)); /* it dropped */
    CHECK(thalovant_resend_words_lost(true, 5, 4));  /* and is back already */
    CHECK(thalovant_resend_words_lost(true, 0, UINT32_MAX));

    /* An unknown kind is treated as an ask. */
    thalovant_resend_init(&r, 0);
    CHECK(!thalovant_resend_hold(&r, (thalovant_resend_kind)99, true, true, 1, 0));

    /* The clock wraps. */
    thalovant_resend_init(&r, 0);
    CHECK(thalovant_resend_hold(&r, THALOVANT_RESEND_ASK, false, true, 1, UINT32_MAX - 1000));
    CHECK_INT_EQ(thalovant_resend_poll(&r, true, 2, 500), THALOVANT_RESEND_SEND);
}
