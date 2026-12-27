/* See include/thalovant/wake_check.h. */
#include "thalovant/wake_check.h"

#include <stdio.h>
#include <string.h>

#include "thalovant/wire.h"

/* Index of payload.data when the frame is a bus message of `type`, else a
 * THALOVANT_ERR_* code. */
static int bus_data(const char *frame, size_t len, thalovant_json_tok *toks, int max_toks,
                    const char *type, int *count)
{
    int payload, t, data;
    int n = thalovant_json_parse(frame, len, toks, max_toks);
    if (n < 0) return n;
    *count = n;
    if (n == 0 || toks[0].type != THALOVANT_JSON_OBJECT) return THALOVANT_ERR_MISSING;
    t = thalovant_json_object_get(frame, toks, n, 0, "msg_type");
    if (t < 0 || toks[t].type != THALOVANT_JSON_STRING || !thalovant_json_str_eq(frame, &toks[t], "bus"))
        return THALOVANT_ERR_MISSING;
    payload = thalovant_json_object_get(frame, toks, n, 0, "payload");
    if (payload < 0 || toks[payload].type != THALOVANT_JSON_OBJECT) return THALOVANT_ERR_MISSING;
    t = thalovant_json_object_get(frame, toks, n, payload, "type");
    if (t < 0 || toks[t].type != THALOVANT_JSON_STRING || !thalovant_json_str_eq(frame, &toks[t], type))
        return THALOVANT_ERR_MISSING;
    data = thalovant_json_object_get(frame, toks, n, payload, "data");
    if (data < 0 || toks[data].type != THALOVANT_JSON_OBJECT) return THALOVANT_ERR_INVALID;
    return data;
}

/* Whether an unescaped string is all there as a C string: `decoded` bytes (the
 * result of thalovant_json_unescape()), at least one, none of them NUL. "x\u0000y"
 * decodes to three bytes of which a C string shows one: a name cut that way
 * would compare equal to another's. */
static bool whole_text(int decoded, const char *text)
{
    return decoded > 0 && memchr(text, 0, (size_t)decoded) == NULL;
}

int thalovant_wake_verifier_parse(const char *frame, size_t len, thalovant_json_tok *toks,
                                  int max_toks, thalovant_wake_verifier *out)
{
    int count = 0, data, at, i, child;
    long number;
    if (out == NULL) return THALOVANT_ERR_INVALID;
    memset(out, 0, sizeof(*out));
    if (frame == NULL || toks == NULL || max_toks <= 0) return THALOVANT_ERR_INVALID;
    data = bus_data(frame, len, toks, max_toks, THALOVANT_WAKE_VERIFIER_TYPE, &count);
    if (data < 0) return data;
    at = thalovant_json_object_get(frame, toks, count, data, "version");
    if (at < 0 || toks[at].type != THALOVANT_JSON_PRIMITIVE ||
        thalovant_json_as_int(frame, &toks[at], &number) != THALOVANT_OK)
        return THALOVANT_ERR_INVALID;
    if (number < THALOVANT_WAKE_CHECK_VERSION) return THALOVANT_ERR_UNSUPPORTED;
    if (number > 0x7fff) return THALOVANT_ERR_INVALID;
    at = thalovant_json_object_get(frame, toks, count, data, "word");
    if (at < 0 || toks[at].type != THALOVANT_JSON_STRING ||
        !whole_text(thalovant_json_unescape(frame, &toks[at], out->word, sizeof(out->word)),
                    out->word)) {
        memset(out, 0, sizeof(*out));
        return THALOVANT_ERR_INVALID;
    }
    out->version = (int)number;
    at = thalovant_json_object_get(frame, toks, count, data, "max_ms");
    if (at >= 0 && toks[at].type == THALOVANT_JSON_PRIMITIVE &&
        thalovant_json_as_int(frame, &toks[at], &number) == THALOVANT_OK && number > 0 &&
        number <= 600000L)
        out->max_ms = (uint32_t)number;
    at = thalovant_json_object_get(frame, toks, count, data, "after_check");
    out->after_check = at >= 0 && toks[at].type == THALOVANT_JSON_PRIMITIVE &&
                       toks[at].end - toks[at].start == 4 &&
                       memcmp(frame + toks[at].start, "true", 4) == 0;
    at = thalovant_json_object_get(frame, toks, count, data, "model");
    if (at >= 0 && toks[at].type == THALOVANT_JSON_STRING &&
        !whole_text(thalovant_json_unescape(frame, &toks[at], out->model, sizeof(out->model)),
                    out->model))
        memset(out->model, 0, sizeof(out->model));
    at = thalovant_json_object_get(frame, toks, count, data, "codecs");
    if (at >= 0 && toks[at].type == THALOVANT_JSON_ARRAY) {
        child = at + 1;
        for (i = 0; i < toks[at].size && child < count; i++) {
            if (toks[child].type == THALOVANT_JSON_STRING) {
                if (thalovant_json_str_eq(frame, &toks[child], "mulaw")) out->mulaw = true;
                if (thalovant_json_str_eq(frame, &toks[child], "adpcm")) out->adpcm = true;
            }
            child = thalovant_json_skip(toks, count, child);
        }
    }
    return THALOVANT_OK;
}

static int lower(int c) { return c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c; }

bool thalovant_wake_verifier_confirms(const thalovant_wake_verifier *v, const char *name)
{
    size_t n, i;
    if (v == NULL || name == NULL || v->version < THALOVANT_WAKE_CHECK_VERSION || v->word[0] == '\0')
        return false;
    n = strlen(v->word);
    for (; *name != '\0'; name++) {
        for (i = 0; i < n && name[i] != '\0' && lower((unsigned char)name[i]) == lower((unsigned char)v->word[i]); i++) {
        }
        if (i == n) return true;
    }
    return false;
}

static thalovant_wake_reason reason_of(const char *frame, const thalovant_json_tok *tok)
{
    static const struct {
        const char *name;
        thalovant_wake_reason reason;
    } known[] = {
        {"no_verifier", THALOVANT_WAKE_REASON_NO_VERIFIER},
        {"not_allowed", THALOVANT_WAKE_REASON_NOT_ALLOWED},
        {"audio_format", THALOVANT_WAKE_REASON_AUDIO_FORMAT},
        {"clip_length", THALOVANT_WAKE_REASON_CLIP_LENGTH},
        {"rate", THALOVANT_WAKE_REASON_RATE},
        {"busy", THALOVANT_WAKE_REASON_BUSY},
        {"error", THALOVANT_WAKE_REASON_ERROR},
    };
    size_t i;
    if (tok->type != THALOVANT_JSON_STRING || tok->end == tok->start) return THALOVANT_WAKE_REASON_NONE;
    for (i = 0; i < sizeof(known) / sizeof(known[0]); i++)
        if (thalovant_json_str_eq(frame, tok, known[i].name)) return known[i].reason;
    return THALOVANT_WAKE_REASON_OTHER;
}

/* A JSON number from 0 to 1 as thousandths, rounded; -1 for anything else.
 * Read by hand: no strtod on a microcontroller, and no locale. An exponent is
 * not read (a score that small is reported as none). */
static int permille_of(const char *frame, const thalovant_json_tok *tok)
{
    const char *p = frame + tok->start;
    const char *end = frame + tok->end;
    int value, place, digits = 0;
    if (tok->type != THALOVANT_JSON_PRIMITIVE || p == end || (*p != '0' && *p != '1')) return -1;
    value = (*p++ - '0') * 1000;
    if (p == end) return value;
    if (*p++ != '.' || p == end) return -1;
    place = 100;
    for (; p < end; p++, digits++) {
        if (*p < '0' || *p > '9') return -1;
        if (digits < 3) {
            value += (*p - '0') * place;
            place /= 10;
        } else if (digits == 3 && *p >= '5') {
            value += 1;
        }
    }
    return value <= 1000 ? value : -1;
}

/* A JSON number of zero or more, in units of 10^-`places`, rounded half up; -1
 * for anything else or above `max`. An exponent is read: a small score is
 * written 5e-05. */
static long decimal_of(const char *frame, const thalovant_json_tok *tok, int places, long max)
{
    const char *p = frame + tok->start;
    const char *end = frame + tok->end;
    const char *q;
    long value = 0;
    long exponent = 0;
    long long keep;
    int whole = 0, digit;
    if (tok->type != THALOVANT_JSON_PRIMITIVE || p == end || *p < '0' || *p > '9') return -1;
    for (q = p; q < end && *q != 'e' && *q != 'E'; q++) {
    }
    if (q < end) {
        const char *mantissa_end = q++;
        bool minus = q < end && *q == '-';
        if (q < end && (*q == '-' || *q == '+')) q++;
        /* Kept exact up to a size no token reaches, so that it still compares
         * with the mantissa's length: 1 and a thousand zeros, e-10000, is 0. */
        for (; q < end; q++)
            if (exponent < 100000000L) exponent = exponent * 10 + (*q - '0');
        if (minus) exponent = -exponent;
        end = mantissa_end;
    }
    while (p + whole < end && p[whole] != '.') whole++;
    /* The digits that count: those before the last place kept. */
    keep = (long long)whole + exponent + places;
    if (keep < 0) return 0;
    for (; keep > 0; keep--) {
        if (p < end && *p == '.') p++;
        digit = p < end ? *p++ - '0' : 0;
        if (value > (max - digit) / 10) return -1;
        value = value * 10 + digit;
        if (p >= end && value == 0) return 0;
    }
    if (p < end && *p == '.') p++;
    if (p < end && *p >= '5') value++;
    return value <= max ? value : -1;
}

/* The data member `key` as whole milliseconds, -1 when it is absent, no number
 * of zero or more, or longer than a quarter of an hour. */
static int ms_of(const char *frame, const thalovant_json_tok *toks, int count, int data, const char *key)
{
    int at = thalovant_json_object_get(frame, toks, count, data, key);
    return at < 0 ? -1 : (int)decimal_of(frame, &toks[at], 0, 900000L);
}

int thalovant_wake_verdict_parse(const char *frame, size_t len, thalovant_json_tok *toks,
                                 int max_toks, thalovant_wake_verdict *out)
{
    int count = 0, data, at, i;
    if (out == NULL) return THALOVANT_ERR_INVALID;
    memset(out, 0, sizeof(*out));
    out->score_permille = -1;
    out->score_millionths = -1;
    out->hub_ms = out->score_ms = -1;
    if (frame == NULL || toks == NULL || max_toks <= 0) return THALOVANT_ERR_INVALID;
    data = bus_data(frame, len, toks, max_toks, THALOVANT_WAKE_VERDICT_TYPE, &count);
    if (data < 0) return data;
    at = thalovant_json_object_get(frame, toks, count, data, "id");
    if (at >= 0 && toks[at].type == THALOVANT_JSON_STRING && toks[at].end > toks[at].start) {
        uint32_t id = 0;
        for (i = toks[at].start; i < toks[at].end; i++) {
            uint32_t digit;
            if (frame[i] < '0' || frame[i] > '9') break;
            digit = (uint32_t)(frame[i] - '0');
            if (id > (UINT32_MAX - digit) / 10u) break;
            id = id * 10u + digit;
        }
        if (i == toks[at].end) {
            out->has_id = true;
            out->id = id;
        }
    }
    at = thalovant_json_object_get(frame, toks, count, data, "confirmed");
    if (at < 0 || toks[at].type != THALOVANT_JSON_PRIMITIVE) return THALOVANT_ERR_INVALID;
    switch (frame[toks[at].start]) {
    case 't': out->answer = THALOVANT_WAKE_CONFIRMED; break;
    case 'f': out->answer = THALOVANT_WAKE_REJECTED; break;
    case 'n': out->answer = THALOVANT_WAKE_NOT_SCORED; break;
    default: return THALOVANT_ERR_INVALID;
    }
    at = thalovant_json_object_get(frame, toks, count, data, "reason");
    if (at >= 0 && out->answer == THALOVANT_WAKE_NOT_SCORED) out->reason = reason_of(frame, &toks[at]);
    at = thalovant_json_object_get(frame, toks, count, data, "score");
    if (at >= 0) {
        out->score_permille = permille_of(frame, &toks[at]);
        out->score_millionths = (int32_t)decimal_of(frame, &toks[at], 6, 1000000L);
    }
    out->hub_ms = ms_of(frame, toks, count, data, "ms");
    out->score_ms = ms_of(frame, toks, count, data, "score_ms");
    return THALOVANT_OK;
}

/* Whether a check or a question may go to this hub at all: it announced itself
 * and `lang` is a language tag that needs no escaping. */
static bool may_send(const thalovant_wake_verifier *v, const char *lang, const uint8_t *out, const size_t *out_len)
{
    const char *p;
    if (v == NULL || lang == NULL || out == NULL || out_len == NULL ||
        v->version < THALOVANT_WAKE_CHECK_VERSION || v->word[0] == '\0' || lang[0] == '\0')
        return false;
    for (p = lang; *p != '\0'; p++)
        if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9') ||
              *p == '-' || *p == '_') ||
            p - lang >= 35)
            return false;
    return true;
}

/* The header whose metadata names check `id` under `key`, with `codec` at its
 * end. The arguments passed may_send(). */
static int write_header(const char *key, uint32_t id, const char *lang, const char *codec, uint8_t *out,
                        size_t cap, size_t *out_len)
{
    char metadata[THALOVANT_HM_BIN_METADATA_MAX + 1];
    /* sample_width stays 2: the width of the audio once the hub has decoded it.
     * Every part is bounded above, so this fits. */
    int n = sprintf(metadata, "{\"lang\":\"%s\",\"sample_rate\":16000,\"sample_width\":2,\"%s\":\"%lu\"%s}",
                    lang, key, (unsigned long)id, codec);
    if (n < 0) return THALOVANT_ERR_INVALID;
    return thalovant_wire_binary_payload_header(metadata, (size_t)n,
                                                THALOVANT_HM_BIN_STT_AUDIO_TRANSCRIBE, out, cap,
                                                out_len);
}

int thalovant_wake_check_header(const thalovant_wake_verifier *v, uint32_t id, const char *lang,
                                thalovant_audio_codec codec, uint8_t *out, size_t cap,
                                size_t *out_len)
{
    const char *name = "";
    if (!may_send(v, lang, out, out_len)) return THALOVANT_ERR_INVALID;
    switch (codec) {
    case THALOVANT_AUDIO_PCM16: break;
    case THALOVANT_AUDIO_MULAW:
        if (!v->mulaw) return THALOVANT_ERR_UNSUPPORTED;
        name = ",\"codec\":\"mulaw\"";
        break;
    case THALOVANT_AUDIO_ADPCM:
        if (!v->adpcm) return THALOVANT_ERR_UNSUPPORTED;
        name = ",\"codec\":\"adpcm\"";
        break;
    default: return THALOVANT_ERR_INVALID;
    }
    return write_header("wake_check", id, lang, name, out, cap, out_len);
}

int thalovant_wake_question_header(const thalovant_wake_verifier *v, uint32_t id, const char *lang,
                                   uint8_t *out, size_t cap, size_t *out_len)
{
    if (!may_send(v, lang, out, out_len)) return THALOVANT_ERR_INVALID;
    if (!v->after_check) return THALOVANT_ERR_UNSUPPORTED;
    return write_header("after_check", id, lang, "", out, cap, out_len);
}

void thalovant_wake_wait_init(thalovant_wake_wait *w, uint32_t deadline_ms, uint32_t after_out_ms,
                              uint32_t cap_ms)
{
    if (w == NULL) return;
    memset(w, 0, sizeof(*w));
    w->deadline_ms = deadline_ms != 0 ? deadline_ms : THALOVANT_WAKE_DEADLINE_MS;
    w->after_out_ms = after_out_ms != 0 ? after_out_ms : THALOVANT_WAKE_AFTER_OUT_MS;
    w->cap_ms = cap_ms != 0 ? cap_ms : THALOVANT_WAKE_CAP_MS;
}

void thalovant_wake_wait_begin(thalovant_wake_wait *w, uint32_t id, uint32_t now_ms)
{
    if (w == NULL) return;
    w->id = id;
    w->asked_ms = now_ms;
    w->out_ms = 0;
    w->out = false;
    w->pending = true;
}

void thalovant_wake_wait_sent(thalovant_wake_wait *w, uint32_t now_ms)
{
    if (w == NULL || !w->pending || w->out) return;
    w->out = true;
    w->out_ms = now_ms;
}

thalovant_wake_decision thalovant_wake_wait_verdict(thalovant_wake_wait *w,
                                                    const thalovant_wake_verdict *verdict)
{
    if (w == NULL || verdict == NULL || !w->pending || !verdict->has_id || verdict->id != w->id)
        return THALOVANT_WAKE_WAIT;
    w->pending = false;
    switch (verdict->answer) {
    case THALOVANT_WAKE_CONFIRMED: return THALOVANT_WAKE_OPEN;
    case THALOVANT_WAKE_REJECTED: return THALOVANT_WAKE_CLOSE;
    default: return THALOVANT_WAKE_ALONE;
    }
}

thalovant_wake_decision thalovant_wake_wait_abandon(thalovant_wake_wait *w)
{
    if (w == NULL || !w->pending) return THALOVANT_WAKE_WAIT;
    w->pending = false;
    return THALOVANT_WAKE_ALONE;
}

thalovant_wake_decision thalovant_wake_wait_poll(thalovant_wake_wait *w, uint32_t now_ms)
{
    uint32_t waited;
    if (w == NULL || !w->pending) return THALOVANT_WAKE_WAIT;
    waited = now_ms - w->asked_ms;
    if (waited >= w->cap_ms ||
        (waited >= w->deadline_ms && w->out && (uint32_t)(now_ms - w->out_ms) >= w->after_out_ms)) {
        w->pending = false;
        return THALOVANT_WAKE_ALONE;
    }
    return THALOVANT_WAKE_WAIT;
}
