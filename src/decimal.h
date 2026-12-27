/* Internal: a JSON number as a fixed-point integer. Not installed. */
#ifndef TLV_DECIMAL_H
#define TLV_DECIMAL_H

#include "thalovant/json.h"

/*
 * A JSON number of zero or more, in units of 10^-`places`, rounded half up; -1
 * for anything else or above `max`. An exponent is read: a small score is
 * written 5e-05. By hand: no strtod on a microcontroller, and no locale.
 */
long tlv_decimal(const char *frame, const thalovant_json_tok *tok, int places, long max);

#endif
