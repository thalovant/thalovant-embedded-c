/*
 * What the hub heard: its answer to audio sent as
 * THALOVANT_HM_BIN_STT_AUDIO_TRANSCRIBE (docs/noise-v3.md, "Binary messages:
 * audio to the hub"). Nothing is allocated and no token pool is needed.
 *
 *   char words[THALOVANT_ASK_TEXT_MAX];
 *   thalovant_transcript heard;
 *   if (thalovant_transcript_parse(frame, len, words, sizeof(words), &heard) == THALOVANT_OK) {
 *       if (words[0] == '\0') nothing_heard();
 *       else ask(words);
 *   }
 *
 * The answer names no request. A device that sent a second recording before
 * the first was answered must count: the answers come back in order.
 *
 * Included by its own name, not by thalovant/thalovant.h.
 */
#ifndef THALOVANT_TRANSCRIPT_H
#define THALOVANT_TRANSCRIPT_H

#include <stdbool.h>
#include <stddef.h>

#include "thalovant/error.h"

#define THALOVANT_TRANSCRIPT_TYPE "recognizer_loop:transcribe.response"

typedef struct {
    bool cut;      /* the words did not fit in the caller's buffer: their end is missing */
    bool complete; /* the hub says these words are a whole request; false when it does not say */
    int stt_ms;    /* how long the hub took to transcribe, in whole ms; -1 when it does not say */
} thalovant_transcript;

/*
 * Read a frame (a whole decrypted HiveMessage). Returns THALOVANT_OK and fills
 * `words` with the best transcription, NUL-terminated, or "" when the hub heard
 * none; THALOVANT_ERR_MISSING for any other message; THALOVANT_ERR_JSON for a
 * frame that is not JSON; THALOVANT_ERR_INVALID for NULL arguments or `cap` 0.
 * On anything but THALOVANT_OK `words` is "".
 *
 * Words longer than `cap` - 1 bytes are cut after a whole UTF-8 character, and
 * `cut` is set: somebody who spoke for a minute still sees what was heard. A
 * NUL inside them is left out. `out` may be NULL.
 *
 * Asked for every frame, this walks the frame each time:
 * thalovant_json_mentions(frame, len, THALOVANT_TRANSCRIPT_TYPE) first is
 * cheaper.
 */
int thalovant_transcript_parse(const char *frame, size_t len, char *words, size_t cap,
                               thalovant_transcript *out);

#endif /* THALOVANT_TRANSCRIPT_H */
