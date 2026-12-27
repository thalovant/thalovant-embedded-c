/*
 * The volume by voice: "set the volume to 40", "turn it up", "mute". The hub's
 * volume skill sends OVOS's volume messages to the device that was spoken to,
 * and the device changes its own level. No allocation and no token pool.
 *
 * The skill first asks for the level (GET), and may change nothing until it is
 * told: answer with the bus message THALOVANT_VOLUME_ANSWER_TYPE, whose data
 * thalovant_volume_answer() writes, under the session the device asks with.
 * Act on the messages in the order they came: after "mute" the skill may ask
 * for the level again, to say it.
 *
 * Included by its own name, not by thalovant/thalovant.h.
 */
#ifndef THALOVANT_VOLUME_H
#define THALOVANT_VOLUME_H

#include <stdbool.h>
#include <stddef.h>

#include "thalovant/error.h"

/* What the type of every message here starts with, for thalovant_json_mentions(). */
#define THALOVANT_VOLUME_PREFIX "mycroft.volume."
#define THALOVANT_VOLUME_ANSWER_TYPE "mycroft.volume.get.response"

typedef enum {
    THALOVANT_VOLUME_NONE = 0,
    THALOVANT_VOLUME_GET,    /* "mycroft.volume.get": say the level */
    THALOVANT_VOLUME_SET,    /* ".set": to `percent` */
    THALOVANT_VOLUME_UP,     /* ".increase": by `percent` */
    THALOVANT_VOLUME_DOWN,   /* ".decrease": by `percent` */
    THALOVANT_VOLUME_MUTE,   /* ".mute" */
    THALOVANT_VOLUME_UNMUTE, /* ".unmute": back to the level before */
    THALOVANT_VOLUME_TOGGLE  /* ".mute.toggle" */
} thalovant_volume_kind;

typedef struct {
    thalovant_volume_kind kind;
    int percent; /* SET, UP and DOWN: 0 to 100; -1 for UP and DOWN that name no
                  * amount (take the device's own step), and for the other kinds */
} thalovant_volume_message;

/*
 * Read a frame (a whole decrypted HiveMessage). Returns THALOVANT_OK and fills
 * `out`; THALOVANT_ERR_MISSING for any other message; THALOVANT_ERR_INVALID for
 * a SET without a level, or NULL arguments; THALOVANT_ERR_JSON for a frame that
 * is not JSON. On anything but THALOVANT_OK the kind is THALOVANT_VOLUME_NONE.
 *
 * The hub sends a fraction of one (0.4). It is rounded to whole percent; below
 * 0 is 0 and above 1 is 100.
 */
int thalovant_volume_parse(const char *frame, size_t len, thalovant_volume_message *out);

/*
 * Write the data of the answer to a GET: {"percent":0.4,"muted":false}, for
 * the level `percent` (held to 0..100). Returns its length, or
 * THALOVANT_ERR_NOMEM when `cap` is too small.
 */
int thalovant_volume_answer(int percent, bool muted, char *out, size_t cap);

#endif /* THALOVANT_VOLUME_H */
