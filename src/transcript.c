/* See include/thalovant/transcript.h. */
#include "thalovant/transcript.h"

#include <limits.h>
#include <string.h>

#include "bus_message.h"

/* Raw bytes of the character that starts at `at`: an escape (a surrogate pair
 * is one) or a UTF-8 sequence, never past `end`. */
static int char_len(const char *js, int at, int end)
{
    unsigned char c = (unsigned char)js[at];
    int n = 1;
    if (c == '\\') {
        n = at + 1 < end && js[at + 1] == 'u' ? 6 : 2;
        if (n == 6 && at + 12 <= end && (js[at + 2] == 'd' || js[at + 2] == 'D') &&
            strchr("89abAB", js[at + 3]) != NULL && js[at + 6] == '\\' && js[at + 7] == 'u')
            n = 12;
    } else if (c >= 0xc0) {
        while (n < 4 && at + n < end && ((unsigned char)js[at + n] & 0xc0) == 0x80) n++;
    }
    return n <= end - at ? n : end - at;
}

/* The string `tok` into `out`, as much of it as fits in whole characters.
 * *cut: not all of it did. */
static int copy_words(const char *js, const thalovant_json_tok *tok, char *out, size_t cap, bool *cut)
{
    size_t used = 0;
    int at = tok->start;
    *cut = false;
    while (at < tok->end) {
        thalovant_json_tok one = *tok;
        char piece[16]; /* 12 raw bytes at most, and decoding never makes them longer */
        int n;
        one.start = at;
        one.end = at += char_len(js, at, tok->end);
        n = thalovant_json_unescape(js, &one, piece, sizeof(piece));
        if (n < 0) return n;
        if (n == 1 && piece[0] == '\0') continue;
        if (used + (size_t)n >= cap) {
            *cut = true;
            break;
        }
        memcpy(out + used, piece, (size_t)n);
        used += (size_t)n;
    }
    out[used] = '\0';
    return THALOVANT_OK;
}

/* The first element of the array `arr`; MISSING when it has none. The others
 * are only checked: an array cut short is no answer. */
static int first_of(const char *js, const thalovant_json_tok *arr, thalovant_json_tok *elem)
{
    thalovant_json_tok other;
    size_t cursor = 0;
    int rc = thalovant_json_scan_next(js, arr, &cursor, elem);
    if (rc == 0) return THALOVANT_ERR_MISSING;
    while (rc == 1) rc = thalovant_json_scan_next(js, arr, &cursor, &other);
    return rc;
}

/* data.transcriptions is [[text, confidence], ...], the best first. */
static int best_of(const char *js, const thalovant_json_tok *data, thalovant_json_tok *text)
{
    thalovant_json_tok list, best;
    int rc = thalovant_json_scan_key(js, data, "transcriptions", &list);
    if (rc != THALOVANT_OK) return rc;
    if (list.type != THALOVANT_JSON_ARRAY) return THALOVANT_ERR_MISSING;
    rc = first_of(js, &list, &best);
    if (rc != THALOVANT_OK) return rc;
    if (best.type != THALOVANT_JSON_ARRAY) return THALOVANT_ERR_MISSING;
    rc = first_of(js, &best, text);
    if (rc != THALOVANT_OK) return rc;
    return text->type == THALOVANT_JSON_STRING ? THALOVANT_OK : THALOVANT_ERR_MISSING;
}

int thalovant_transcript_parse(const char *frame, size_t len, char *words, size_t cap,
                               thalovant_transcript *out)
{
    thalovant_transcript ignored;
    thalovant_json_tok type, data, text, value, stt;
    long ms;
    int rc;
    if (out == NULL) out = &ignored;
    out->cut = out->complete = false;
    out->stt_ms = -1;
    if (words == NULL || cap == 0) return THALOVANT_ERR_INVALID;
    words[0] = '\0';
    if (frame == NULL) return THALOVANT_ERR_INVALID;
    rc = tlv_bus_message(frame, len, &type, &data);
    if (rc != THALOVANT_OK) return rc;
    if (!thalovant_json_str_eq(frame, &type, THALOVANT_TRANSCRIPT_TYPE)) return THALOVANT_ERR_MISSING;
    if (data.type != THALOVANT_JSON_OBJECT) return THALOVANT_OK;
    rc = best_of(frame, &data, &text);
    if (rc == THALOVANT_OK) rc = copy_words(frame, &text, words, cap, &out->cut);
    if (rc != THALOVANT_OK && rc != THALOVANT_ERR_MISSING) {
        words[0] = '\0';
        out->cut = false;
        return rc;
    }
    /* Only a JSON true: "true" and 1 are not a yes. */
    if (thalovant_json_scan_key(frame, &data, "complete", &value) == THALOVANT_OK)
        out->complete = value.type == THALOVANT_JSON_PRIMITIVE && value.end - value.start == 4 &&
                        memcmp(frame + value.start, "true", 4) == 0;
    if (thalovant_json_scan_key(frame, &data, "hub_ms", &value) == THALOVANT_OK &&
        value.type == THALOVANT_JSON_OBJECT &&
        thalovant_json_scan_key(frame, &value, "stt", &stt) == THALOVANT_OK &&
        stt.type == THALOVANT_JSON_PRIMITIVE && thalovant_json_as_int(frame, &stt, &ms) == THALOVANT_OK &&
        ms >= 0 && ms <= INT_MAX)
        out->stt_ms = (int)ms;
    return THALOVANT_OK;
}
