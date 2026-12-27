/*
 * Minimal JSON tokenizer written for this repository (no third-party code).
 *
 * The tokenizer fills a caller-provided token array with offsets into the
 * source text; it never allocates and never copies. String tokens cover the
 * *content* between the quotes (escapes still encoded); objects, arrays, and
 * primitives cover their full source span.
 *
 * Object tokens have `size` == number of key/value pairs; each key is a
 * string token with `size` == 1 whose single child is the value. Array
 * tokens have `size` == number of elements.
 */
#ifndef THALOVANT_JSON_H
#define THALOVANT_JSON_H

#include <stdbool.h>
#include <stddef.h>

#include "thalovant/config.h"
#include "thalovant/error.h"

typedef enum {
    THALOVANT_JSON_UNDEFINED = 0,
    THALOVANT_JSON_OBJECT,
    THALOVANT_JSON_ARRAY,
    THALOVANT_JSON_STRING,
    THALOVANT_JSON_PRIMITIVE,
} thalovant_json_type;

typedef struct {
    thalovant_json_type type;
    int start;  /* byte offset of the first byte */
    int end;    /* byte offset one past the last byte */
    int size;   /* children (see header comment) */
    int parent; /* token index of the parent, -1 for the root */
} thalovant_json_tok;

/*
 * Tokenize `js` (length `len`, need not be NUL-terminated). Returns the
 * number of tokens produced, THALOVANT_ERR_JSON on syntax errors, or
 * THALOVANT_ERR_NOMEM when `max_toks` is too small. Lengths beyond INT_MAX
 * cannot be represented by token offsets and return THALOVANT_ERR_INVALID.
 */
int thalovant_json_parse(const char *js, size_t len, thalovant_json_tok *toks, int max_toks);

/* How many tokens thalovant_json_parse() needs for `js`, without storing any
 * (0.11.0): to size a pool, or to log what a frame that did not fit needed.
 * Negative on invalid JSON or input, as thalovant_json_parse(). */
int thalovant_json_count(const char *js, size_t len);

/*
 * Whether the raw bytes of `js` hold `text` (0.13.0). Nothing is parsed: a
 * cheap first test, so that a device tokenizes only the frames that may be the
 * message it waits for. True is a hint (another message may quote the words);
 * false is certain unless the sender wrote part of `text` with a JSON escape
 * (\uXXXX, or "\/" for "/"): the raw bytes are compared, not the decoded
 * text. An empty or NULL `text` is never held.
 */
bool thalovant_json_mentions(const char *js, size_t len, const char *text);

/* Index one past the subtree rooted at `idx` (i.e. the next sibling). */
int thalovant_json_skip(const thalovant_json_tok *toks, int count, int idx);

/* Raw byte-compare of a string token against a C string (no unescaping). */
bool thalovant_json_str_eq(const char *js, const thalovant_json_tok *tok, const char *str);

/*
 * Value token index for `key` in object token `obj`, or THALOVANT_ERR_MISSING.
 */
int thalovant_json_object_get(const char *js, const thalovant_json_tok *toks, int count, int obj,
                              const char *key);

/*
 * First alias (in alias order, mirroring `a ?? b ?? c` in the reference
 * SDKs) whose value exists and is not JSON null. THALOVANT_ERR_MISSING when
 * none match.
 */
int thalovant_json_object_get_alias(const char *js, const thalovant_json_tok *toks, int count,
                                    int obj, const char *const *aliases, size_t alias_count);

/*
 * Unescape a string token into `out` (NUL-terminated). Returns the decoded
 * length, THALOVANT_ERR_NOMEM if `cap` is too small, or THALOVANT_ERR_JSON
 * for invalid escapes.
 */
int thalovant_json_unescape(const char *js, const thalovant_json_tok *tok, char *out, size_t cap);

/*
 * String-coerce a value the way the reference SDKs do: strings are
 * unescaped, numbers/booleans copied verbatim, null becomes "". The result
 * is whitespace-trimmed. Objects/arrays yield THALOVANT_ERR_INVALID.
 */
int thalovant_json_as_string(const char *js, const thalovant_json_tok *tok, char *out, size_t cap);

/* Integer coercion accepting numbers and numeric strings; overflow and
 * non-integer input return THALOVANT_ERR_INVALID without changing *out. */
int thalovant_json_as_int(const char *js, const thalovant_json_tok *tok, long *out);

/*
 * Boolean coercion: true/false, non-zero numbers, and the strings
 * "1"/"true"/"yes"/"on" / "0"/"false"/"no"/"off"; anything else yields
 * `fallback`.
 */
bool thalovant_json_as_bool(const char *js, const thalovant_json_tok *tok, bool fallback);

/* JavaScript-style truthiness (null/false/0/"" are falsy). */
bool thalovant_json_is_truthy(const char *js, const thalovant_json_tok *tok);

/*
 * Full source span of a token including quotes for strings — useful for
 * slicing raw JSON out of a frame.
 */
void thalovant_json_raw_span(const thalovant_json_tok *tok, int *start, int *end);

/* ---------------------------------------------------- canonical form */

/*
 * Write `js` (length `len`) to `out` in the canonical form the HiveMind v3
 * Noise prologue needs (docs/noise-v3.md, step 3): the bytes of Python's
 *
 *   json.dumps(obj, sort_keys=True, separators=(',', ':'), ensure_ascii=False)
 *
 * Object keys are sorted recursively by Unicode code point, compared
 * unescaped; there is no whitespace; \uXXXX escapes become literal UTF-8
 * (surrogate pairs joined); output escapes only `"`, `\`, \n, \r, \t, \b,
 * \f and other control characters (as lowercase \u00xx); `/` stays as is.
 * Integers are copied verbatim. Unknown fields are kept.
 *
 * The caller provides the token pool (`max_toks` entries, at least one per
 * value and key) and `out`; the function keeps no state and is reentrant.
 * Members of one object are ordered by repeated selection, quadratic in that
 * object's member count -- sized for HELLO and parameter-offer payloads.
 *
 * Returns the output length (NUL-terminated in `out`), or:
 *   THALOVANT_ERR_JSON        malformed JSON, trailing bytes, invalid UTF-8
 *   THALOVANT_ERR_UNSUPPORTED a fraction, exponent or -0, or a lone surrogate
 *                             escape (Python could not write either back as
 *                             the same canonical bytes)
 *   THALOVANT_ERR_INVALID     a duplicate key in one object, or NULL arguments
 *   THALOVANT_ERR_NOMEM       `out` or the token pool is too small
 * On error `out` holds an empty string.
 */
int thalovant_json_canonicalize(const char *js, size_t len, thalovant_json_tok *toks, int max_toks,
                                char *out, size_t cap);

/* ------------------------------------------------------- shallow scans */

/*
 * Shallow scans read one value at a time without a token pool, so a reply
 * carrying an array of any length (the hub's intent manifest, for one) is
 * walked in bounded memory: the token describes the value's type and span
 * only, `size` counts its direct children, and `parent` is -1. The string
 * and primitive grammars are the tokenizer's, so the token helpers above
 * (thalovant_json_unescape, thalovant_json_as_string, ...) accept the
 * result. Nested containers are not validated beyond bracket balance until
 * they are scanned themselves; walking a container with the two iterators
 * below does validate its members' separators, so malformed input is
 * refused rather than handed on.
 */

/*
 * Scan the value that starts at `pos` (leading whitespace skipped) into
 * `tok`. Returns the byte offset one past the value, or THALOVANT_ERR_JSON.
 */
int thalovant_json_scan(const char *js, size_t len, size_t pos, thalovant_json_tok *tok);

/*
 * The value of `key` in the object `obj` (a token from thalovant_json_scan
 * or the tokenizer), into `value`. THALOVANT_ERR_MISSING when the key is
 * absent; a JSON null is returned as a primitive, not treated as missing.
 * All direct members are checked before returning the first matching key.
 * Members must be separated by exactly one comma: a missing, doubled, or
 * trailing comma yields THALOVANT_ERR_JSON even after a matching key. Nested
 * containers retain shallow validation until they are scanned themselves.
 */
int thalovant_json_scan_key(const char *js, const thalovant_json_tok *obj, const char *key,
                            thalovant_json_tok *value);

/*
 * Iterate the elements of the array `arr`. Start with `*cursor` at 0 and
 * call until it returns 0: each call that returns 1 has filled `elem` with
 * the next element. Elements must be separated by exactly one comma, so a
 * missing, doubled, or trailing comma yields THALOVANT_ERR_JSON, as does
 * any other syntax error.
 */
int thalovant_json_scan_next(const char *js, const thalovant_json_tok *arr, size_t *cursor,
                             thalovant_json_tok *elem);

#endif /* THALOVANT_JSON_H */
