/* See bus_message.h. */
#include "bus_message.h"

#include <string.h>

/* The member `key` of `obj` into `out`: MISSING unless it is there and of `type`. */
static int member(const char *frame, const thalovant_json_tok *obj, const char *key,
                  thalovant_json_type type, thalovant_json_tok *out)
{
    int rc = thalovant_json_scan_key(frame, obj, key, out);
    if (rc != THALOVANT_OK) return rc;
    return out->type == type ? THALOVANT_OK : THALOVANT_ERR_MISSING;
}

int tlv_bus_message(const char *frame, size_t len, thalovant_json_tok *type, thalovant_json_tok *data)
{
    thalovant_json_tok root, payload, kind;
    int end = thalovant_json_scan(frame, len, 0, &root);
    int rc;
    if (end < 0) return end;
    for (; (size_t)end < len; end++)
        if (memchr(" \t\r\n", frame[end], 4) == NULL) return THALOVANT_ERR_JSON;
    if (root.type != THALOVANT_JSON_OBJECT) return THALOVANT_ERR_MISSING;
    rc = member(frame, &root, "msg_type", THALOVANT_JSON_STRING, &kind);
    if (rc != THALOVANT_OK) return rc;
    if (!thalovant_json_str_eq(frame, &kind, "bus")) return THALOVANT_ERR_MISSING;
    rc = member(frame, &root, "payload", THALOVANT_JSON_OBJECT, &payload);
    if (rc != THALOVANT_OK) return rc;
    rc = member(frame, &payload, "type", THALOVANT_JSON_STRING, type);
    if (rc != THALOVANT_OK) return rc;
    rc = member(frame, &payload, "data", THALOVANT_JSON_OBJECT, data);
    if (rc == THALOVANT_ERR_MISSING) {
        memset(data, 0, sizeof(*data));
        rc = THALOVANT_OK;
    }
    return rc;
}
