/*
 * HiveMessage wire envelope — serialization, parsing, encryption envelopes,
 * and the WSS handshake helpers, mirroring the Node SDK's transport-core,
 * crypto, and wire modules.
 *
 * Frame shape (explicit nulls included, key order matches the Node SDK so
 * serialized frames are byte-comparable):
 *
 *   {"msg_type":"...","payload":{...},"metadata":{...},"route":[],
 *    "node":null,"target_site_id":null,"target_pubkey":null,
 *    "source_peer":null}
 *
 * Encrypted JSON envelope (hex-encoded, 16-byte nonce):
 *
 *   {"ciphertext":"<hex>","tag":"<hex>","nonce":"<hex>"}
 *
 * On decode the field encoding is auto-detected from the nonce exactly as
 * the Node SDK does: an even-length all-hex nonce of 16 or 12 bytes means
 * hex, anything else means Base64 — and the detected codec is applied to
 * all three fields.
 *
 * Binary envelope (MQTT transport): nonce(16) || ciphertext || tag(16).
 *
 * WSS handshake sequence (from transport-core.ts):
 *   1. Connect to "<wss endpoint>?authorization=" +
 *      urlencode(base64("<user agent>:<access_key>")).
 *   2. The hub sends a "handshake"/"shake" frame whose payload carries
 *      `preshared_key` (and neither `handshake` nor `envelope`).
 *   3. The satellite replies with a *plaintext* "hello" frame carrying
 *      pubkey, session.session_id, and site_id.
 *   4. All subsequent frames are sealed with AES-128-GCM using the
 *      identity crypto_key (JSON envelope on WSS, binary on MQTT).
 */
#ifndef THALOVANT_WIRE_H
#define THALOVANT_WIRE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "thalovant/aes_gcm.h"
#include "thalovant/config.h"
#include "thalovant/error.h"

/* ------------------------------------------------------------- messages */

typedef struct {
    const char *msg_type;       /* required, e.g. "bus", "hello" */
    const char *payload_json;   /* raw JSON object; NULL means "{}" */
    const char *metadata_json;  /* raw JSON object; NULL means "{}" */
    const char *route_json;     /* raw JSON array; NULL means "[]" */
    const char *node;           /* NULL serializes as JSON null */
    const char *target_site_id; /* NULL serializes as JSON null */
    const char *target_pubkey;  /* NULL serializes as JSON null */
    const char *source_peer;    /* NULL serializes as JSON null */
} thalovant_hive_message;

/* Serialize to the exact frame shape above. Returns the length written. */
int thalovant_wire_serialize(const thalovant_hive_message *msg, char *out, size_t cap);

typedef struct {
    char msg_type[THALOVANT_MSG_TYPE_MAX];
    /* Raw JSON slices into the input buffer; NULL when the key is absent. */
    const char *payload;
    size_t payload_len;
    const char *metadata;
    size_t metadata_len;
    /* Optional scalar routing fields; has_* is false when absent or null. */
    bool has_node;
    char node[THALOVANT_WIRE_NODE_MAX];
    bool has_target_site_id;
    char target_site_id[THALOVANT_SITE_ID_MAX];
    bool has_target_pubkey;
    char target_pubkey[THALOVANT_PUBLIC_KEY_MAX];
    bool has_source_peer;
    char source_peer[THALOVANT_WIRE_NODE_MAX];
} thalovant_wire_frame;

/* Parse a plaintext JSON frame. The slices point into `json`. */
int thalovant_wire_parse(const char *json, size_t len, thalovant_wire_frame *out);

/* True when the top-level JSON object carries a "ciphertext" key. */
bool thalovant_wire_is_encrypted(const char *json, size_t len);

/*
 * True for a "handshake"/"shake" frame whose payload has a truthy
 * `preshared_key` and neither `handshake` nor `envelope` — the only
 * handshake this library (like the Node SDK alpha) supports. Answer it
 * with a plaintext hello frame.
 */
bool thalovant_wire_is_preshared_handshake(const thalovant_wire_frame *frame);

/* ------------------------------------------------------ crypto envelopes */

/*
 * Seal `plaintext` (overwritten in place with ciphertext during sealing —
 * pass a scratch copy if you need to keep it) into the hex JSON envelope.
 * The caller supplies the 16-byte nonce from its platform RNG; never reuse
 * a nonce under the same key. Returns the envelope length.
 */
int thalovant_envelope_encrypt_json(const uint8_t key[16],
                                    const uint8_t nonce[THALOVANT_GCM_NONCE_LEN],
                                    uint8_t *plaintext, size_t plaintext_len, char *out,
                                    size_t cap);

/*
 * Open a {ciphertext,tag,nonce} envelope (hex or Base64, auto-detected).
 * `out` receives the plaintext (NUL-terminated when room allows) and must
 * hold at least the ciphertext byte length. Returns THALOVANT_ERR_AUTH on
 * tag mismatch.
 */
int thalovant_envelope_decrypt_json(const uint8_t key[16], const char *envelope_json, size_t len,
                                    uint8_t *out, size_t cap, size_t *out_len);

/* Binary envelope: out = nonce(16) || ciphertext || tag(16). */
int thalovant_envelope_encrypt_binary(const uint8_t key[16],
                                      const uint8_t nonce[THALOVANT_GCM_NONCE_LEN],
                                      const uint8_t *plaintext, size_t plaintext_len, uint8_t *out,
                                      size_t cap, size_t *out_len);

int thalovant_envelope_decrypt_binary(const uint8_t key[16], const uint8_t *in, size_t len,
                                      uint8_t *out, size_t cap, size_t *out_len);

/* ------------------------------------------------------------- handshake */

/*
 * The plaintext hello frame:
 *   {"msg_type":"hello","payload":{"pubkey":"<pubkey>","session":
 *   {"session_id":"<session_id>"},"site_id":"<site_id>"},...}
 * `pubkey` may be NULL (serializes as ""). Returns the length written.
 */
int thalovant_wire_hello(const char *pubkey, const char *session_id, const char *site_id,
                         char *out, size_t cap);

/* base64("<user_agent>:<access_key>") — the authorization query value. */
int thalovant_wire_authorization(const char *user_agent, const char *access_key, char *out,
                                 size_t cap);

/*
 * Append "?authorization=<percent-encoded authorization>" (or "&..." when
 * the endpoint already has a query string). Returns the length written.
 *
 * The address carries the access key, so ws:// is THALOVANT_ERR_CLEARTEXT
 * unless its host is this machine (thalovant_host_is_loopback()). A scheme
 * other than ws and wss is THALOVANT_ERR_INVALID. On any error `out` is "".
 */
int thalovant_wire_ws_url(const char *endpoint, const char *authorization, char *out, size_t cap);

/*
 * The same, with ws:// allowed to any host: anyone on the path can read the
 * access key. Only for a network you trust.
 */
int thalovant_wire_ws_url_allow_cleartext(const char *endpoint, const char *authorization,
                                          char *out, size_t cap);

/* ---------------------------------------------------------- binary frame */

/*
 * HiveMind binary frame (hivemind-bus-client compatible):
 *   0x80 | (type_id << 1), metadata_len(1), metadata JSON, payload JSON.
 * Metadata is limited to 255 bytes. Unknown msg_type maps to "3rdparty".
 * For JSON message types only: it writes no BINARY payload-type field, so
 * use thalovant_wire_binary_payload_header() for audio and files (AUDIT.md).
 */
int thalovant_wire_encode_binary(const thalovant_hive_message *msg, uint8_t *out, size_t cap,
                                 size_t *out_len);

typedef struct {
    const char *msg_type; /* static string, e.g. "hello" */
    int type_id;
    size_t metadata_len; /* bytes written to the metadata buffer */
    size_t payload_len;  /* bytes written to the payload buffer */
} thalovant_wire_binary_frame;

/*
 * Decode a binary frame into caller-provided metadata/payload buffers
 * (NUL-terminated JSON text). Compressed frames and protocol versions > 1
 * yield THALOVANT_ERR_UNSUPPORTED.
 */
int thalovant_wire_decode_binary(const uint8_t *frame, size_t len, char *metadata,
                                 size_t metadata_cap, char *payload, size_t payload_cap,
                                 thalovant_wire_binary_frame *out);

/* ------------------------------------------------ BINARY payload message */

/*
 * A HiveMind BINARY message (HiveMessageType "bin", WIRE-1 code 12) carries
 * raw bytes -- audio, mostly -- after a four-bit payload type. This is the
 * frame hivemind_bus_client's get_bitstring() writes and its
 * decode_bitstring() reads:
 *
 *   0x09                      four padding bits, start bit, unversioned,
 *                             the first two bits of code 12
 *   0x80 | C << 4 | M >> 4    the rest of code 12, the compressed bit C
 *                             (0x10: the metadata is zlib) and the high
 *                             nibble of the metadata length M
 *   [M & 0xF, metadata nibbles..., bin_type]   packed two per byte
 *   payload                   raw bytes, byte-aligned, never compressed
 *
 * M is the metadata's byte length: the field is 8 bits, so at most
 * THALOVANT_HM_BIN_METADATA_MAX (hivemind_bus_client refuses longer
 * metadata with MetadataTooLarge). bin_type is a HiveMindBinaryPayloadType.
 * The encoder below never sets C; a hub may, when compressing is shorter.
 * A versioned frame (0x0C, version, ...) has one more byte before the
 * nibble stream; the parser reads both forms.
 * See docs/noise-v3.md for sending one over a Noise session.
 */
#define THALOVANT_HM_BIN_UNDEFINED 0
#define THALOVANT_HM_BIN_RAW_AUDIO 1
#define THALOVANT_HM_BIN_NUMPY_IMAGE 2
#define THALOVANT_HM_BIN_FILE 3
#define THALOVANT_HM_BIN_STT_AUDIO_TRANSCRIBE 4 /* hub answers transcribe.response */
#define THALOVANT_HM_BIN_STT_AUDIO_HANDLE 5     /* hub handles it as an utterance */
#define THALOVANT_HM_BIN_TTS_AUDIO 6
#define THALOVANT_HM_BIN_METADATA_MAX 255
/* Header bytes before the payload for `metadata_len` bytes of metadata. */
#define THALOVANT_HM_BIN_HEADER_LEN(metadata_len) ((size_t)(metadata_len) + 3u)

/*
 * Write the header of a BINARY message -- everything before the payload --
 * for `metadata` (`metadata_len` bytes of JSON object text; may be NULL when
 * the length is 0) and `bin_type` (0..15). The caller appends the payload
 * bytes right after it, so audio is never copied through this function.
 * `{"lang":"fr-fr"}` with type 4 gives
 * 09 81 07 b2 26 c6 16 e6 72 23 a2 26 67 22 d6 67 22 27 d4.
 *
 * Zero-length metadata gives 09 80 <type>. hivemind_bus_client 1.2 and later
 * read it as {}; older hub clients cannot parse it, so pass "{}" when the hub
 * version is unknown.
 *
 * Returns THALOVANT_OK with *out_len = metadata_len + 3,
 * THALOVANT_ERR_INVALID for metadata over THALOVANT_HM_BIN_METADATA_MAX
 * bytes, a bin_type over 15 or NULL arguments, or THALOVANT_ERR_NOMEM when
 * `cap` is too small.
 */
int thalovant_wire_binary_payload_header(const char *metadata, size_t metadata_len,
                                         unsigned bin_type, uint8_t *out, size_t cap,
                                         size_t *out_len);

typedef struct {
    unsigned bin_type;           /* 0..15, THALOVANT_HM_BIN_* */
    int version;                 /* -1 unversioned, else the frame's version (0 or 1) */
    bool metadata_compressed;    /* zlib metadata: not inflated, metadata is "" */
    size_t metadata_len;         /* bytes written to the metadata buffer */
    const uint8_t *payload;      /* points into the frame */
    size_t payload_len;
} thalovant_wire_binary_payload;

/*
 * Read a BINARY message, unversioned (as the encoder above writes it) or
 * versioned (protocol version 0 or 1). The metadata is un-shifted into
 * `metadata` (NUL-terminated JSON text); `out->payload` points into `frame`.
 *
 * Returns THALOVANT_OK, or:
 *   THALOVANT_ERR_INVALID     not a BINARY message (another WIRE-1 type, a
 *                             truncated frame, a payload off a byte
 *                             boundary) or NULL arguments
 *   THALOVANT_ERR_NOMEM       `metadata_cap` is smaller than the metadata + 1
 *   THALOVANT_ERR_UNSUPPORTED a protocol version above 1; or zlib-compressed
 *                             metadata, which is not inflated -- `out` still
 *                             carries bin_type and the payload (the clip is
 *                             never compressed), metadata_compressed is true
 *                             and `metadata` is ""
 */
int thalovant_wire_binary_payload_parse(const uint8_t *frame, size_t len, char *metadata,
                                        size_t metadata_cap, thalovant_wire_binary_payload *out);

/* msg_type <-> integer id mapping used by the binary frame. */
int thalovant_wire_msg_type_id(const char *msg_type); /* -1 when unknown */
const char *thalovant_wire_msg_type_name(int id);     /* NULL when unknown */

#endif /* THALOVANT_WIRE_H */
