/* Internal: a hub's bus message, read without a token pool. Not installed. */
#ifndef TLV_BUS_MESSAGE_H
#define TLV_BUS_MESSAGE_H

#include <stddef.h>

#include "thalovant/json.h"

/*
 * The type and the data of the bus message `frame` (a whole decrypted
 * HiveMessage) carries. `type` is a string token; `data` an object token, or
 * THALOVANT_JSON_UNDEFINED when the message has no data object.
 * THALOVANT_ERR_MISSING for any frame that is not a bus message with a type;
 * THALOVANT_ERR_JSON for one that is not JSON.
 */
int tlv_bus_message(const char *frame, size_t len, thalovant_json_tok *type, thalovant_json_tok *data);

#endif
