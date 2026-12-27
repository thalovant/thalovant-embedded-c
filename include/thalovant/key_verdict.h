/*
 * Did the hub take this device's key? And when to tell the person that it did
 * not. No sockets, no clock, no allocation: the caller says what it saw.
 *
 * In an XX handshake the device's key travels in the last message, which the
 * device writes. The hub judges it after that: it says nothing when it takes
 * the key, and closes the connection when it does not. Until the verdict is in
 * the device must not show "connected" or report a frame as sent
 * (docs/noise-v3.md, "The last message you write is not acceptance").
 *
 * One verdict per connection:
 *
 *   thalovant_key_verdict v = THALOVANT_KEY_NONE;           on every dial
 *   v = thalovant_key_after_handshake(noise.pattern);       the handshake ended
 *   v = thalovant_key_on_frame(v);                          a frame decrypted
 *   v = thalovant_key_on_quiet(v, now - ended);             every loop turn (WSS)
 *   v = thalovant_key_on_close(v, code, reason, len);       the connection closed
 *
 * Every function gives back the verdict, and never changes one that is in, so
 * a device whose socket and timer run on two threads can settle it with one
 * compare-and-swap.
 *
 * And one thalovant_key_refusals for all of them, asked when a connection has
 * ended: thalovant_key_refused_after() says whether to show that the device
 * must be paired again.
 *
 * Included by its own name, not by thalovant/thalovant.h.
 */
#ifndef THALOVANT_KEY_VERDICT_H
#define THALOVANT_KEY_VERDICT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* A WSS connection still open this long after an XX handshake was accepted. */
#define THALOVANT_KEY_VERDICT_MS 750u

/* What to pass as the code of a close frame without one, and of a connection
 * that ended with no close frame at all (RFC 6455, 7.4.1). */
#define THALOVANT_CLOSE_NO_STATUS 1005
#define THALOVANT_CLOSE_ABNORMAL 1006

typedef enum {
    THALOVANT_KEY_NONE = 0, /* no handshake has finished on this connection */
    THALOVANT_KEY_WAITING,  /* the last handshake message went: the hub is judging */
    THALOVANT_KEY_LOST,     /* the connection ended first; it says nothing about the key */
    THALOVANT_KEY_ACCEPTED,
    THALOVANT_KEY_REFUSED,  /* the hub closed with 1008 */
    THALOVANT_KEY_UNSAID,   /* it closed with 1000 or no status: how older hubs refuse */
    THALOVANT_KEY_LATER     /* too many failed tries from here: not about this key */
} thalovant_key_verdict;

/*
 * The handshake has ended on this side. `pattern` is thalovant_noise.pattern.
 * ACCEPTED after KK, where the hub needed this device's key to answer at all;
 * WAITING after anything else.
 */
thalovant_key_verdict thalovant_key_after_handshake(int pattern);

/* A frame from the hub decrypted: a waiting verdict becomes ACCEPTED. */
thalovant_key_verdict thalovant_key_on_frame(thalovant_key_verdict now);

/*
 * The connection is still open `since_ms` after the handshake ended: a waiting
 * verdict becomes ACCEPTED at THALOVANT_KEY_VERDICT_MS. Read everything the
 * socket holds first, so that a close that arrived in time wins. Only for WSS:
 * over MQTT the hub's close does not reach the device.
 */
thalovant_key_verdict thalovant_key_on_quiet(thalovant_key_verdict now, uint32_t since_ms);

/*
 * The connection closed with `code`. `reason` is the close frame's text, not
 * NUL-terminated; NULL when there is none. A verdict that is in is kept: a
 * close after acceptance is an ordinary drop. Otherwise 1008 is REFUSED, or
 * LATER when the hub says "too many failed handshakes"; 1000 and
 * THALOVANT_CLOSE_NO_STATUS are UNSAID; anything else is LOST.
 *
 * Do not log `reason`: it can name the access key.
 */
thalovant_key_verdict thalovant_key_on_close(thalovant_key_verdict now, int code,
                                             const char *reason, size_t reason_len);

/*
 * The code of a WebSocket close frame whose payload is `body`, and its text,
 * which points into `body` (NULL and 0 when there is none; either pointer may
 * be NULL). THALOVANT_CLOSE_NO_STATUS for a payload under two bytes.
 */
int thalovant_close_code(const uint8_t *body, size_t len, const char **reason, size_t *reason_len);

/* Whether the hub itself answered on this connection, whatever it said: the
 * address and the network are good. */
bool thalovant_key_hub_answered(thalovant_key_verdict v);

/* What the connections before said. Start with zeros; keep it across dials. */
typedef struct {
    bool refused;
    uint8_t unsaid; /* UNSAID in a row */
} thalovant_key_refusals;

/*
 * A connection ended with `v`. True when the hub refuses this device: say
 * that it must be paired again, and keep trying slowly (a minute apart at
 * most), because pairing again, or a hub that forgot its old key, ends it.
 * Stop saying it when a connection is ACCEPTED, not when this says false: a
 * connection lost before the verdict says false too.
 *
 * REFUSED counts at once. UNSAID counts the second time in a row: one alone
 * can be a hub or a proxy that was stopping. LATER changes nothing: a device
 * that was refused still is, and one that was not still is not. A connection
 * that was accepted or lost starts over.
 */
bool thalovant_key_refused_after(thalovant_key_refusals *r, thalovant_key_verdict v);

#endif /* THALOVANT_KEY_VERDICT_H */
