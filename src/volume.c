/* See include/thalovant/volume.h. */
#include "thalovant/volume.h"

#include <stdio.h>
#include <string.h>

#include "bus_message.h"
#include "decimal.h"

/* A fraction of one as whole percent, held to 0..100; -1 for no number. */
static int percent_of(const char *frame, const thalovant_json_tok *tok)
{
    char first = frame[tok->start];
    int percent;
    if (tok->type != THALOVANT_JSON_PRIMITIVE) return -1;
    if (first == '-') return 0;
    if (first < '0' || first > '9') return -1;
    percent = (int)tlv_decimal(frame, tok, 2, 100);
    return percent < 0 ? 100 : percent; /* a number, and not within 100: above it */
}

int thalovant_volume_parse(const char *frame, size_t len, thalovant_volume_message *out)
{
    static const struct {
        const char *type;
        thalovant_volume_kind kind;
    } known[] = {
        {THALOVANT_VOLUME_PREFIX "get", THALOVANT_VOLUME_GET},
        {THALOVANT_VOLUME_PREFIX "set", THALOVANT_VOLUME_SET},
        {THALOVANT_VOLUME_PREFIX "increase", THALOVANT_VOLUME_UP},
        {THALOVANT_VOLUME_PREFIX "decrease", THALOVANT_VOLUME_DOWN},
        {THALOVANT_VOLUME_PREFIX "mute", THALOVANT_VOLUME_MUTE},
        {THALOVANT_VOLUME_PREFIX "unmute", THALOVANT_VOLUME_UNMUTE},
        {THALOVANT_VOLUME_PREFIX "mute.toggle", THALOVANT_VOLUME_TOGGLE},
    };
    thalovant_volume_kind kind = THALOVANT_VOLUME_NONE;
    thalovant_json_tok type, data, amount;
    size_t i;
    int rc;
    if (out == NULL) return THALOVANT_ERR_INVALID;
    out->kind = THALOVANT_VOLUME_NONE;
    out->percent = -1;
    if (frame == NULL) return THALOVANT_ERR_INVALID;
    rc = tlv_bus_message(frame, len, &type, &data);
    if (rc != THALOVANT_OK) return rc;
    for (i = 0; i < sizeof(known) / sizeof(known[0]); i++)
        if (thalovant_json_str_eq(frame, &type, known[i].type)) kind = known[i].kind;
    if (kind == THALOVANT_VOLUME_NONE) return THALOVANT_ERR_MISSING;
    if (kind == THALOVANT_VOLUME_SET || kind == THALOVANT_VOLUME_UP || kind == THALOVANT_VOLUME_DOWN) {
        rc = data.type == THALOVANT_JSON_OBJECT ? thalovant_json_scan_key(frame, &data, "percent", &amount)
                                                : THALOVANT_ERR_MISSING;
        if (rc != THALOVANT_OK && rc != THALOVANT_ERR_MISSING) return rc;
        if (rc == THALOVANT_OK) out->percent = percent_of(frame, &amount);
        if (kind == THALOVANT_VOLUME_SET && out->percent < 0) return THALOVANT_ERR_INVALID;
    }
    out->kind = kind;
    return THALOVANT_OK;
}

int thalovant_volume_answer(int percent, bool muted, char *out, size_t cap)
{
    char text[48];
    int n;
    percent = percent < 0 ? 0 : percent > 100 ? 100 : percent;
    /* Whole numbers only: printf's %f follows the locale and may be left out of a small libc. */
    if (percent % 100 == 0) n = sprintf(text, "{\"percent\":%d", percent / 100);
    else if (percent % 10 == 0) n = sprintf(text, "{\"percent\":0.%d", percent / 10);
    else n = sprintf(text, "{\"percent\":0.%02d", percent);
    n += sprintf(text + n, ",\"muted\":%s}", muted ? "true" : "false");
    if (out == NULL || cap <= (size_t)n) return THALOVANT_ERR_NOMEM;
    memcpy(out, text, (size_t)n + 1);
    return n;
}
