/* See decimal.h. */
#include "decimal.h"

#include <stdbool.h>

long tlv_decimal(const char *frame, const thalovant_json_tok *tok, int places, long max)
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
