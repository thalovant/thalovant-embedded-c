/*
 * Canonical JSON for the HiveMind v3 Noise prologue (docs/noise-v3.md, step
 * 3): the bytes Python writes with
 *
 *   json.dumps(obj, sort_keys=True, separators=(',', ':'), ensure_ascii=False)
 *
 * The input is tokenized into the caller's token pool by
 * thalovant_json_parse, which already refuses malformed JSON and trailing
 * bytes. Output is then written straight from the tokens: no allocation, no
 * static state, so the function is reentrant. Object members are emitted by
 * repeated selection of the next-smallest key, which needs no scratch memory
 * and is quadratic in the member count of one object -- fine for the HELLO
 * and parameter-offer objects this exists for.
 */
#include "thalovant/json.h"

#include <limits.h>
#include <stdint.h>
#include <string.h>

/* What decode_next() produced. */
#define TLV_CANON_END 0
#define TLV_CANON_CP 1

/*
 * One code point from the string body [*p, end): a JSON escape or a UTF-8
 * sequence. Strict where Python would be unable to write the result as
 * UTF-8: a lone surrogate (escaped or encoded) is refused, as are overlong,
 * truncated and out-of-range UTF-8 sequences.
 */
static int hex4(const char *s, uint32_t *out)
{
    uint32_t v = 0;
    for (int i = 0; i < 4; i++) {
        char c = s[i];
        v <<= 4;
        if (c >= '0' && c <= '9') {
            v |= (uint32_t)(c - '0');
        } else if (c >= 'a' && c <= 'f') {
            v |= (uint32_t)(c - 'a' + 10);
        } else if (c >= 'A' && c <= 'F') {
            v |= (uint32_t)(c - 'A' + 10);
        } else {
            return THALOVANT_ERR_JSON;
        }
    }
    *out = v;
    return THALOVANT_OK;
}

static int decode_utf8(const char **p, const char *end, uint32_t *cp)
{
    const unsigned char *s = (const unsigned char *)*p;
    unsigned char b0 = s[0];
    size_t n;
    uint32_t v;
    uint32_t min;
    if (b0 < 0x80) {
        *cp = b0;
        *p += 1;
        return TLV_CANON_CP;
    }
    if (b0 >= 0xC2 && b0 <= 0xDF) {
        n = 2;
        v = b0 & 0x1Fu;
        min = 0x80;
    } else if (b0 >= 0xE0 && b0 <= 0xEF) {
        n = 3;
        v = b0 & 0x0Fu;
        min = 0x800;
    } else if (b0 >= 0xF0 && b0 <= 0xF4) {
        n = 4;
        v = b0 & 0x07u;
        min = 0x10000;
    } else {
        return THALOVANT_ERR_JSON;
    }
    if ((size_t)(end - *p) < n) {
        return THALOVANT_ERR_JSON;
    }
    for (size_t i = 1; i < n; i++) {
        if ((s[i] & 0xC0u) != 0x80u) {
            return THALOVANT_ERR_JSON;
        }
        v = (v << 6) | (s[i] & 0x3Fu);
    }
    if (v < min || v > 0x10FFFFu || (v >= 0xD800u && v <= 0xDFFFu)) {
        return THALOVANT_ERR_JSON;
    }
    *cp = v;
    *p += n;
    return TLV_CANON_CP;
}

static int decode_next(const char **p, const char *end, uint32_t *cp)
{
    if (*p >= end) {
        return TLV_CANON_END;
    }
    if (**p != '\\') {
        return decode_utf8(p, end, cp);
    }
    /* The tokenizer already checked that every escape is complete. */
    char esc = (*p)[1];
    *p += 2;
    switch (esc) {
    case '"': *cp = '"'; return TLV_CANON_CP;
    case '\\': *cp = '\\'; return TLV_CANON_CP;
    case '/': *cp = '/'; return TLV_CANON_CP;
    case 'b': *cp = '\b'; return TLV_CANON_CP;
    case 'f': *cp = '\f'; return TLV_CANON_CP;
    case 'n': *cp = '\n'; return TLV_CANON_CP;
    case 'r': *cp = '\r'; return TLV_CANON_CP;
    case 't': *cp = '\t'; return TLV_CANON_CP;
    case 'u': break;
    default: return THALOVANT_ERR_JSON;
    }
    uint32_t hi;
    if (end - *p < 4 || hex4(*p, &hi) != THALOVANT_OK) {
        return THALOVANT_ERR_JSON;
    }
    *p += 4;
    if (hi >= 0xDC00u && hi <= 0xDFFFu) {
        return THALOVANT_ERR_UNSUPPORTED; /* lone low surrogate */
    }
    if (hi >= 0xD800u && hi <= 0xDBFFu) {
        uint32_t lo;
        if (end - *p < 6 || (*p)[0] != '\\' || (*p)[1] != 'u' ||
            hex4(*p + 2, &lo) != THALOVANT_OK || lo < 0xDC00u || lo > 0xDFFFu) {
            return THALOVANT_ERR_UNSUPPORTED; /* lone high surrogate */
        }
        *p += 6;
        hi = 0x10000u + ((hi - 0xD800u) << 10) + (lo - 0xDC00u);
    }
    *cp = hi;
    return TLV_CANON_CP;
}

/*
 * Compare two string tokens by their decoded code points, which is Python's
 * str order (and UTF-8 byte order). Returns <0, 0 or >0 in *order, or a
 * negative error for an undecodable string.
 */
static int key_compare(const char *js, const thalovant_json_tok *a, const thalovant_json_tok *b,
                       int *order)
{
    const char *pa = js + a->start;
    const char *pb = js + b->start;
    const char *ea = js + a->end;
    const char *eb = js + b->end;
    for (;;) {
        uint32_t ca = 0;
        uint32_t cb = 0;
        int ra = decode_next(&pa, ea, &ca);
        int rb = decode_next(&pb, eb, &cb);
        if (ra < 0) {
            return ra;
        }
        if (rb < 0) {
            return rb;
        }
        if (ra == TLV_CANON_END || rb == TLV_CANON_END) {
            *order = (ra == TLV_CANON_CP) - (rb == TLV_CANON_CP);
            return THALOVANT_OK;
        }
        if (ca != cb) {
            *order = ca < cb ? -1 : 1;
            return THALOVANT_OK;
        }
    }
}

typedef struct {
    const char *js;
    const thalovant_json_tok *toks;
    int count;
    char *out;
    size_t cap;
    size_t used;
} tlv_canon;

static int emit(tlv_canon *c, const char *bytes, size_t n)
{
    /* One byte always stays free for the terminating NUL. */
    if (n >= c->cap - c->used) {
        return THALOVANT_ERR_NOMEM;
    }
    memcpy(c->out + c->used, bytes, n);
    c->used += n;
    return THALOVANT_OK;
}

static int emit_string(tlv_canon *c, const thalovant_json_tok *tok)
{
    static const char hex[] = "0123456789abcdef";
    const char *p = c->js + tok->start;
    const char *end = c->js + tok->end;
    int rc = emit(c, "\"", 1);
    while (rc == THALOVANT_OK) {
        uint32_t cp = 0;
        int got = decode_next(&p, end, &cp);
        if (got < 0) {
            return got;
        }
        if (got == TLV_CANON_END) {
            break;
        }
        char buf[6];
        size_t n = 0;
        switch (cp) {
        case '"': buf[0] = '\\'; buf[1] = '"'; n = 2; break;
        case '\\': buf[0] = '\\'; buf[1] = '\\'; n = 2; break;
        case '\n': buf[0] = '\\'; buf[1] = 'n'; n = 2; break;
        case '\r': buf[0] = '\\'; buf[1] = 'r'; n = 2; break;
        case '\t': buf[0] = '\\'; buf[1] = 't'; n = 2; break;
        case '\b': buf[0] = '\\'; buf[1] = 'b'; n = 2; break;
        case '\f': buf[0] = '\\'; buf[1] = 'f'; n = 2; break;
        default:
            if (cp < 0x20u) {
                buf[0] = '\\';
                buf[1] = 'u';
                buf[2] = '0';
                buf[3] = '0';
                buf[4] = hex[cp >> 4];
                buf[5] = hex[cp & 0xFu];
                n = 6;
            } else if (cp < 0x80u) {
                buf[0] = (char)cp;
                n = 1;
            } else if (cp < 0x800u) {
                buf[0] = (char)(0xC0u | (cp >> 6));
                buf[1] = (char)(0x80u | (cp & 0x3Fu));
                n = 2;
            } else if (cp < 0x10000u) {
                buf[0] = (char)(0xE0u | (cp >> 12));
                buf[1] = (char)(0x80u | ((cp >> 6) & 0x3Fu));
                buf[2] = (char)(0x80u | (cp & 0x3Fu));
                n = 3;
            } else {
                buf[0] = (char)(0xF0u | (cp >> 18));
                buf[1] = (char)(0x80u | ((cp >> 12) & 0x3Fu));
                buf[2] = (char)(0x80u | ((cp >> 6) & 0x3Fu));
                buf[3] = (char)(0x80u | (cp & 0x3Fu));
                n = 4;
            }
            break;
        }
        rc = emit(c, buf, n);
    }
    return rc == THALOVANT_OK ? emit(c, "\"", 1) : rc;
}

/* Only integers have one spelling Python keeps: refuse the rest. */
static int emit_primitive(tlv_canon *c, const thalovant_json_tok *tok)
{
    const char *s = c->js + tok->start;
    size_t n = (size_t)(tok->end - tok->start);
    if (s[0] != 't' && s[0] != 'f' && s[0] != 'n') {
        for (size_t i = 0; i < n; i++) {
            if (s[i] == '.' || s[i] == 'e' || s[i] == 'E') {
                return THALOVANT_ERR_UNSUPPORTED;
            }
        }
        if (n == 2 && s[0] == '-' && s[1] == '0') {
            return THALOVANT_ERR_UNSUPPORTED; /* Python writes -0 back as 0 */
        }
    }
    return emit(c, s, n);
}

static int emit_value(tlv_canon *c, int idx, int *next);

static int emit_object(tlv_canon *c, int obj, int *next)
{
    const thalovant_json_tok *toks = c->toks;
    int members = toks[obj].size;
    int first = obj + 1;
    int last_key = -1;
    int rc = emit(c, "{", 1);
    for (int emitted = 0; rc == THALOVANT_OK && emitted < members; emitted++) {
        /* The smallest key greater than the one written last. */
        int best = -1;
        int key = first;
        for (int i = 0; i < members; i++) {
            int order = 1;
            if (last_key >= 0) {
                rc = key_compare(c->js, &toks[key], &toks[last_key], &order);
                if (rc != THALOVANT_OK) {
                    return rc;
                }
            }
            if (order > 0) {
                if (best < 0) {
                    best = key;
                } else {
                    rc = key_compare(c->js, &toks[key], &toks[best], &order);
                    if (rc != THALOVANT_OK) {
                        return rc;
                    }
                    if (order == 0) {
                        return THALOVANT_ERR_INVALID; /* duplicate key */
                    }
                    if (order < 0) {
                        best = key;
                    }
                }
            }
            key = thalovant_json_skip(toks, c->count, key);
        }
        if (best < 0) {
            return THALOVANT_ERR_JSON;
        }
        if (emitted > 0) {
            rc = emit(c, ",", 1);
        }
        if (rc == THALOVANT_OK) {
            rc = emit_string(c, &toks[best]);
        }
        if (rc == THALOVANT_OK) {
            rc = emit(c, ":", 1);
        }
        if (rc == THALOVANT_OK) {
            int after;
            rc = emit_value(c, best + 1, &after);
        }
        last_key = best;
    }
    if (rc == THALOVANT_OK) {
        rc = emit(c, "}", 1);
    }
    *next = thalovant_json_skip(toks, c->count, obj);
    return rc;
}

static int emit_value(tlv_canon *c, int idx, int *next)
{
    const thalovant_json_tok *tok = &c->toks[idx];
    int rc;
    switch (tok->type) {
    case THALOVANT_JSON_OBJECT:
        return emit_object(c, idx, next);
    case THALOVANT_JSON_ARRAY: {
        int child = idx + 1;
        rc = emit(c, "[", 1);
        for (int i = 0; rc == THALOVANT_OK && i < tok->size; i++) {
            if (i > 0) {
                rc = emit(c, ",", 1);
            }
            if (rc == THALOVANT_OK) {
                rc = emit_value(c, child, &child);
            }
        }
        *next = child;
        return rc == THALOVANT_OK ? emit(c, "]", 1) : rc;
    }
    case THALOVANT_JSON_STRING:
        *next = idx + 1;
        return emit_string(c, tok);
    case THALOVANT_JSON_PRIMITIVE:
        *next = idx + 1;
        return emit_primitive(c, tok);
    default:
        return THALOVANT_ERR_JSON;
    }
}

int thalovant_json_canonicalize(const char *js, size_t len, thalovant_json_tok *toks, int max_toks,
                                char *out, size_t cap)
{
    if (js == NULL || toks == NULL || out == NULL || cap == 0) {
        return THALOVANT_ERR_INVALID;
    }
    out[0] = '\0';
    int count = thalovant_json_parse(js, len, toks, max_toks);
    if (count < 0) {
        return count;
    }
    tlv_canon c = { js, toks, count, out, cap, 0 };
    int next = 0;
    int rc = emit_value(&c, 0, &next);
    if (rc != THALOVANT_OK) {
        out[0] = '\0';
        return rc;
    }
    if (c.used > (size_t)INT_MAX) {
        out[0] = '\0';
        return THALOVANT_ERR_NOMEM;
    }
    out[c.used] = '\0';
    return (int)c.used;
}
