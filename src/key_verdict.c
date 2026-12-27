/* See include/thalovant/key_verdict.h. */
#include "thalovant/key_verdict.h"

#include <string.h>

#include "thalovant/noise.h"

/* The start of the hub's reason when a key or an address failed too often in
 * the last minute. It comes with 1008 like a refusal, and is not one: the right
 * device gets it too when another one failed under its connection. */
static const char TOO_MANY[] = "too many failed handshakes";

static bool open_question(thalovant_key_verdict v)
{
    return v == THALOVANT_KEY_NONE || v == THALOVANT_KEY_WAITING;
}

thalovant_key_verdict thalovant_key_after_handshake(int pattern)
{
    return pattern == THALOVANT_NOISE_KK ? THALOVANT_KEY_ACCEPTED : THALOVANT_KEY_WAITING;
}

thalovant_key_verdict thalovant_key_on_frame(thalovant_key_verdict now)
{
    return now == THALOVANT_KEY_WAITING ? THALOVANT_KEY_ACCEPTED : now;
}

thalovant_key_verdict thalovant_key_on_quiet(thalovant_key_verdict now, uint32_t since_ms)
{
    return since_ms >= THALOVANT_KEY_VERDICT_MS ? thalovant_key_on_frame(now) : now;
}

thalovant_key_verdict thalovant_key_on_close(thalovant_key_verdict now, int code,
                                             const char *reason, size_t reason_len)
{
    if (!open_question(now)) return now;
    switch (code) {
    case 1008:
        return reason != NULL && reason_len >= sizeof(TOO_MANY) - 1 &&
                       memcmp(reason, TOO_MANY, sizeof(TOO_MANY) - 1) == 0
                   ? THALOVANT_KEY_LATER
                   : THALOVANT_KEY_REFUSED;
    case 1000:
    case THALOVANT_CLOSE_NO_STATUS: return THALOVANT_KEY_UNSAID;
    default: return THALOVANT_KEY_LOST;
    }
}

int thalovant_close_code(const uint8_t *body, size_t len, const char **reason, size_t *reason_len)
{
    bool said = body != NULL && len > 2;
    if (reason != NULL) *reason = said ? (const char *)body + 2 : NULL;
    if (reason_len != NULL) *reason_len = said ? len - 2 : 0;
    if (body == NULL || len < 2) return THALOVANT_CLOSE_NO_STATUS;
    return body[0] << 8 | body[1];
}

bool thalovant_key_hub_answered(thalovant_key_verdict v)
{
    return v == THALOVANT_KEY_ACCEPTED || v == THALOVANT_KEY_REFUSED || v == THALOVANT_KEY_UNSAID ||
           v == THALOVANT_KEY_LATER;
}

bool thalovant_key_refused_after(thalovant_key_refusals *r, thalovant_key_verdict v)
{
    if (r == NULL) return false;
    switch (v) {
    case THALOVANT_KEY_REFUSED:
        r->refused = true;
        r->unsaid = 0;
        break;
    case THALOVANT_KEY_UNSAID:
        if (r->unsaid < 2) r->unsaid++;
        if (r->unsaid >= 2) r->refused = true;
        break;
    case THALOVANT_KEY_LATER: break;
    case THALOVANT_KEY_NONE:
    case THALOVANT_KEY_WAITING:
    case THALOVANT_KEY_LOST:
    case THALOVANT_KEY_ACCEPTED:
    default:
        r->refused = false;
        r->unsaid = 0;
        break;
    }
    return r->refused;
}
