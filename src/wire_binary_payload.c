/*
 * HiveMind BINARY payload messages (HiveMessageType "bin"): the header a
 * device writes in front of an audio clip, and the reader for the ones a hub
 * sends. Layout and provenance in include/thalovant/wire.h; the frames the
 * reader is tested on are hivemind_bus_client's own encoder output
 * (tests/fixtures/binary-frames.json).
 *
 * Kept apart from thalovant_wire_encode_binary(), which frames JSON message
 * types and has no payload-type field (see AUDIT.md).
 */
#include "thalovant/wire.h"

#include <string.h>

#define TLV_WIRE_TYPE_BINARY 12u

int thalovant_wire_binary_payload_header(const char *metadata, size_t metadata_len,
                                         unsigned bin_type, uint8_t *out, size_t cap,
                                         size_t *out_len)
{
    if (out == NULL || out_len == NULL || (metadata == NULL && metadata_len > 0) ||
        metadata_len > THALOVANT_HM_BIN_METADATA_MAX || bin_type > 15u) {
        return THALOVANT_ERR_INVALID;
    }
    size_t total = THALOVANT_HM_BIN_HEADER_LEN(metadata_len);
    if (cap < total) {
        return THALOVANT_ERR_NOMEM;
    }
    const uint8_t *meta = (const uint8_t *)metadata;
    /* 0000 | 1 start | 0 unversioned | 01 (code 12 = 01100) */
    out[0] = 0x09;
    /* 100 (rest of code 12) | 0 uncompressed | M[7:4] */
    out[1] = (uint8_t)(0x80u | ((metadata_len >> 4) & 0x0Fu));
    /* Nibble stream: M[3:0], every metadata byte, then the payload type. */
    unsigned carry = (unsigned)(metadata_len & 0x0Fu);
    size_t at = 2;
    for (size_t i = 0; i < metadata_len; i++) {
        out[at++] = (uint8_t)((carry << 4) | (meta[i] >> 4));
        carry = meta[i] & 0x0Fu;
    }
    out[at++] = (uint8_t)((carry << 4) | bin_type);
    *out_len = at;
    return THALOVANT_OK;
}

typedef struct {
    const uint8_t *data;
    size_t bit_len;
    size_t bit_pos;
} tlv_bits;

/* `width` (<= 8) bits, most significant first; -1 past the end. */
static int take(tlv_bits *b, unsigned width)
{
    if (b->bit_len - b->bit_pos < width) {
        return -1;
    }
    int value = 0;
    for (unsigned i = 0; i < width; i++) {
        uint8_t byte = b->data[b->bit_pos / 8];
        value = (value << 1) | ((byte >> (7 - (b->bit_pos % 8))) & 1);
        b->bit_pos++;
    }
    return value;
}

int thalovant_wire_binary_payload_parse(const uint8_t *frame, size_t len, char *metadata,
                                        size_t metadata_cap, thalovant_wire_binary_payload *out)
{
    if (frame == NULL || metadata == NULL || out == NULL || len > ((size_t)-1) / 8) {
        return THALOVANT_ERR_INVALID;
    }
    memset(out, 0, sizeof(*out));
    out->version = -1;
    if (metadata_cap > 0) {
        metadata[0] = '\0';
    }
    tlv_bits bits = { frame, len * 8, 0 };
    /* Left padding: zeros up to the start bit, as decode_bitstring scans. */
    int bit;
    do {
        bit = take(&bits, 1);
    } while (bit == 0);
    if (bit < 0) {
        return THALOVANT_ERR_INVALID;
    }
    int versioned = take(&bits, 1);
    if (versioned < 0) {
        return THALOVANT_ERR_INVALID;
    }
    if (versioned == 1) {
        int version = take(&bits, 8);
        if (version < 0) {
            return THALOVANT_ERR_INVALID;
        }
        if (version > 1) {
            return THALOVANT_ERR_UNSUPPORTED;
        }
        out->version = version;
    }
    int type = take(&bits, 5);
    int compressed = take(&bits, 1);
    int metadata_len = take(&bits, 8);
    if (type < 0 || compressed < 0 || metadata_len < 0) {
        return THALOVANT_ERR_INVALID;
    }
    if ((unsigned)type != TLV_WIRE_TYPE_BINARY) {
        return THALOVANT_ERR_INVALID;
    }
    /* The metadata and the four-bit type must both be there. */
    if ((bits.bit_len - bits.bit_pos) / 8 < (size_t)metadata_len ||
        bits.bit_len - bits.bit_pos - (size_t)metadata_len * 8 < 4) {
        return THALOVANT_ERR_INVALID;
    }
    if (compressed) {
        bits.bit_pos += (size_t)metadata_len * 8;
    } else {
        if (metadata_cap < (size_t)metadata_len + 1) {
            return THALOVANT_ERR_NOMEM;
        }
        for (int i = 0; i < metadata_len; i++) {
            metadata[i] = (char)take(&bits, 8);
        }
        metadata[metadata_len] = '\0';
        out->metadata_len = (size_t)metadata_len;
    }
    int bin_type = take(&bits, 4);
    if (bin_type < 0 || bits.bit_pos % 8 != 0) {
        memset(out, 0, sizeof(*out));
        out->version = -1;
        if (metadata_cap > 0) {
            metadata[0] = '\0';
        }
        return THALOVANT_ERR_INVALID;
    }
    out->bin_type = (unsigned)bin_type;
    out->metadata_compressed = compressed == 1;
    out->payload = frame + bits.bit_pos / 8;
    out->payload_len = len - bits.bit_pos / 8;
    return compressed ? THALOVANT_ERR_UNSUPPORTED : THALOVANT_OK;
}
