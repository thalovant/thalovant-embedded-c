# Audit

Known issues, technical debt and their status, from test runs and code reading. Each entry names the code it concerns.

## 0.17.0 no address without TLS (2027-01-02)

- **The library cannot see the connection.** It refuses to write the address (`ws_url()` in `src/wire.c`, `thalovant_mqtt_endpoint()` in `src/topics.c`); a caller that builds its own, follows a redirect or uses a proxy is not stopped. `docs/linux-websocket.md` says so.
- **`::1` is taken in that spelling only.** The Python reference also takes `0:0:0:0:0:0:0:1`; here it is refused.
- **Not run on a device** from this repository.

## 0.16.0 reading a transcript (2026-12-27)

- **Verified on the host only.** `make test` with gcc and clang: 22323 checks, 0 failures; the same under AddressSanitizer and UndefinedBehaviorSanitizer; the fuzzer runs the reader with a buffer of every size up to 255 bytes. Not run on a device or against a live hub from this repository.
- **The answers in `tests/test_transcript.c` are written by hand** from the message the hub's audio protocol builds, not captured from one.
- **An answer names no request**, so two recordings in flight are told apart by order alone (`include/thalovant/transcript.h`). The library keeps no count.

## 0.15.0 the volume by voice (2026-12-27)

- **Verified on the host only.** `make test` with gcc and clang: 22083 checks, 0 failures; the same under AddressSanitizer and UndefinedBehaviorSanitizer; the fuzzer runs the reader and its answer. Not run on a device or against a live hub from this repository.
- **The messages in `tests/test_volume.c` are written by hand**, not captured from a hub.
- **The number reader moved** from `src/wake_check.c` (`decimal_of()`) to `src/decimal.c` (`tlv_decimal()`), unchanged, so that both use one. `tests/test_wake_check.c` still covers it.

## 0.14.0 the hub's verdict on the device's key (2026-12-27)

- **Which side was wrong about 1000 and 1005.** Read in hivemind-core 5.3.10a1 and 5.3.17a1 and hivemind-websocket-protocol 1.0.6a1 and 1.0.8a1: every refusal is closed with 1008 (`_abort_noise_handshake()`, `_reject()`, and `open()` for the authorization, the access key and the password). A close without a code is left only where a write to the client failed, and 1000 only as the default of `do_disconnect()`, called once the client is already gone. Older hubs closed without a code (thalovant-python-sdk `_hive.py`, `REFUSAL_CLOSE_CODES`). So the guide was right for old hubs and out of date for these, and wrong about "too many failed handshakes", which `handle_noise_handshake_message()` of 5.3.17a1 also closes with 1008 (5.3.10a1 has no such limit).
- **The other SDKs count one 1000 or 1005 as a refusal** (the Python reference's `link-keeping-vectors.json`); `thalovant_key_refused_after()` (`src/key_verdict.c`) waits for the second in a row. One connection's verdict is the same: closed by the hub, not accepted.
- **Verified on the host only.** `make test` with gcc and clang: 21418 checks, 0 failures; the same under AddressSanitizer and UndefinedBehaviorSanitizer. Not run on a device or against a live hub from this repository.

## 0.13.0 the rest of the wake check (2026-12-26)

- **Verified on the host only.** `make test` with gcc and clang: 20072 checks, 0 failures; the same under AddressSanitizer and UndefinedBehaviorSanitizer; the fuzzer now runs both wake parsers and both headers (`tests/fuzz/protocol.c`), 1.5 million inputs without a finding. Not run on a device or against a live hub from this repository.
- **`thalovant_wake_question_header()` has no capture from the hub's own encoder** (`questions()` in `tests/test_wake_check.c`). It is compared with the header `thalovant_wire_binary_payload_header()` writes for the metadata text, and that function is tested against captured frames.
- **Two readers of one score** (`permille_of()` in `src/wake_check.c` and `tlv_decimal()` in `src/decimal.c`). The first gives -1 for an exponent, the second reads it. Kept apart so that `score_permille` answers exactly as it did.

## 0.12.0 voice device helpers (2026-12-17)

- **Verified on the host only.** `make test` with gcc and clang: 19850 checks, 0 failures. `src/resend.c`, `src/wake_check.c` and `src/audio_codec.c` have not run on a device or against a live hub from this repository; the same logic runs in the Thalovant Mini's firmware.
- **Open:** `thalovant_wake_check_header()` covers wake checks only. Whether a hub decodes a codec on a question's own audio is not announced, so no helper compresses a question.

## Fixed

- **The guides told a caller to report success too early** (2026-12-24, fixed in 0.12.2). Step 6 of `docs/noise-v3.md` said to report the connection ready after sending the encrypted `hello`, and `docs/linux-websocket.md` said nothing of a refusal. After XX the hub's refusal is a close that can come later than both. No C code was wrong: `src/` opens no socket and reports no send. `state.ready` (`include/thalovant/noise.h`, set in `src/noise.c`) means the keys are derived, and its comment now says so. The state machine in the guide was compiled as C99 with gcc and clang and run through each close code by hand; `make test` does not build the guides.
- **A backslash followed by a raw NUL passed as a JSON escape** (CodeRabbit on #48). `string_end()` in `src/json.c` checked the escape with `strchr("\"\\/bfnrt", esc)`, which matches the terminator when `esc` is 0, so `thalovant_json_parse()` and the new `thalovant_json_count()` accepted `"\<NUL>"` as a one-token string. A raw NUL is now refused first. `test_json_count` in `tests/test_json.c` failed on both calls before the fix and passes after (19688 checks, gcc and clang).
- **Shared refusal vectors lost their number spelling** (CodeRabbit on #26). `tools/generate-refusal-vectors.mjs` built each frame with `JSON.stringify` of a parsed object, so `1e+20` in `tests/fixtures/refusal-vectors.json` reached `tests/test_refusal.c` as `100000000000000000000` and the exponent form was never read through `thalovant_ask_refusal()`. On 2026-09-18 the same path turned `9223372036854775808` into `9223372036854776000`. The generator now keeps each lexeme; `make vectors-strict` fails if the committed header differs. With the lexeme restored, `make test` passes (18362 checks, 0 failures), so the reader already handled the exponent form.
- **Fixed-width `seen[8]` and an out-of-bounds read in the reply-skill check** (CodeRabbit on #24). `tests/test_ask.c` sized `seen` independently of the generated `reply_skill_vector.skills[]` and indexed `v->skills[count]` after a failed `CHECK(count < v->count)`. Shown with temporary vectors: a nine-skill case failed spuriously, and an extra id read past `skills[]` under AddressSanitizer. Both fixed.

## Python 0.14.2 parity review (2026-12-14)

- **Nothing in C leaks or mis-reads what the six changes fix.** `make test CC=gcc`: 19688 checks, 0 failures, plus 3 in the topics overflow binary. There is no `src/` file that reads an API error body, matches a sign-in callback or serializes an identity: `thalovant_identity_parse()` (`include/thalovant/identity.h`, `src/identity.c`) only copies into the caller's struct, and `tests/test_identity.c` has no output path to redact. `api-errors`, `intercom`, `browser-login` and `identity` therefore stay `not-applicable` in `contracts/sdk-parity.json`, now with the 0.14.2 reasoning written in.
- **Caller's duty, not the library's.** A device that logs a parsed `mqtt.endpoint` or hub URL logs whatever userinfo the identity file held. Documented in `FAQ.md` (since 2026-12-25 also for a name or token with no password).

## Open

- **The regional ask fields have no fixture from a reference SDK** (CodeRabbit on #47). `system_unit`, `temperature_unit`, `time_format` and `date_format` are sent by this library only, so there is nothing to capture. `regional_hints()` in `tests/test_request_helpers.c` compares the whole payload byte for byte with a written one, with and without hints; with no region, it must equal the payload of the hints-only builder. If a reference SDK gains them, capture its frame there.

- **`thalovant_wire_encode_binary()` writes frames current hubs refuse for `bin` and for unknown types** (found 2026-12-08, left unchanged in 0.9.0 on purpose; the fix changes wire bytes and needs its own release note).
  - *Evidence.* `src/wire.c:517-544`. An unknown `msg_type` becomes code 11 at `src/wire.c:523-526`, and `"3rdparty"` maps to 11 in the table at `src/wire.c:20`; `include/thalovant/wire.h:150` documents that fallback. `src/wire.c:538-541` writes `0x80 | (type << 1)`, the metadata length, the metadata and the payload, and never the 4-bit payload-type field that a BINARY (code 12) frame carries after its metadata.
  - *Verified against the hub's decoder.* Frames from this function, decoded by `hivemind_bus_client` 1.3.1a1 `decode_bitstring()` (bitstring 4.4.0, the pin in hivemind-runtime-image; hivemind-core 5.3.10a1 requires `hivemind_bus_client>=1.1.0a1,<2`): `bus` decodes as BUS; `bin` raises `MalformedBinaryFrame` ("not multiple of 8 bits": the missing nibble leaves the stream 4 bits short); `intercom` and an invented type raise `MalformedBinaryFrame: unassigned WIRE-1 message-type code 11`. The client removed code 11 (THIRDPRTY) and has rejected it since 1.2.0a1; its encoder refuses to binarize a type with no code and says to send it as text.
  - *Impact.* A caller who binarizes an unknown type, `3rdparty`, or `bin` gets a frame the hub drops as malformed. JSON message types with a known code are fine. For audio use `thalovant_wire_binary_payload_header()`, added in 0.9.0, which writes the payload-type field. The Node SDK's `encodeHiveBinaryFrame` (`src/wire.ts`) has the same fallback to 11 but refuses `bin`.
  - *Proposed fix.* See `SUGGESTIONS.md`.

## Chat apps not covered (2026-11-03)

- **What:** this SDK has no methods for the chat apps routes (`/v1/bridges`), which the Python, Node, Go and Rust SDKs and the MCP server cover. `contracts/sdk-parity.json` records `chat-apps` as not applicable.
- **Status:** a scope decision, not a defect: the API's impact records for chat apps list no obligation here. Revisit if an app built on this SDK needs to manage chat apps.

**Managed hub recovery.** The recovery path accepts only a matching request ID with the explicit interim flag. It never sends a second command.
