/* See include/thalovant/resend.h. */
#include "thalovant/resend.h"

#include <stddef.h>

void thalovant_resend_init(thalovant_resend *r, uint32_t wait_ms)
{
    if (r == NULL) return;
    r->wait_ms = wait_ms != 0 ? wait_ms : THALOVANT_RESEND_WAIT_MS;
    r->since_ms = 0;
    r->generation = 0;
    r->held = false;
    r->used = false;
}

bool thalovant_resend_hold(thalovant_resend *r, thalovant_resend_kind kind, bool may_have_left,
                           bool link_was_up, uint32_t generation, uint32_t now_ms)
{
    if (r == NULL) return false;
    r->held = false;
    if (r->used || !link_was_up) return false;
    /* Anything that is not known to be transcribe-only is treated as an ask. */
    if (may_have_left && kind != THALOVANT_RESEND_TRANSCRIBE) {
        r->used = true;
        return false;
    }
    r->held = true;
    r->used = true;
    r->since_ms = now_ms;
    r->generation = generation;
    return true;
}

thalovant_resend_action thalovant_resend_poll(thalovant_resend *r, bool ready,
                                              uint32_t generation, uint32_t now_ms)
{
    uint32_t waited;
    if (r == NULL || !r->held) return THALOVANT_RESEND_WAIT;
    waited = now_ms - r->since_ms;
    if (waited >= r->wait_ms) {
        r->held = false;
        return THALOVANT_RESEND_GIVE_UP;
    }
    if (ready && (generation != r->generation || waited >= THALOVANT_RESEND_SAME_LINK_MS)) {
        r->held = false;
        return THALOVANT_RESEND_SEND;
    }
    return THALOVANT_RESEND_WAIT;
}

bool thalovant_resend_words_lost(bool ready, uint32_t generation, uint32_t sent_generation)
{
    return !ready || generation != sent_generation;
}

void thalovant_resend_cancel(thalovant_resend *r)
{
    if (r == NULL) return;
    r->held = false;
    r->used = true;
}
