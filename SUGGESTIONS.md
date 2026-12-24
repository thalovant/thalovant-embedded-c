# Suggestions: thalovant-embedded-c

## Decide whether this SDK should manage chat apps

- **Problem:** chat apps (`/v1/bridges`) are not covered here; they are recorded as not applicable.
- **Proposal:** if an app or service built on this SDK needs to connect or pause chat apps, record the obligation in the API's impact file first, then port the Python reference's `chat-apps` capability (models, `SecretValue`, the twelve owner routes, `fields` on the API error).
- **Impact:** low today; avoids a silent gap if such an app appears.

## Stop `thalovant_wire_encode_binary()` writing frames hubs refuse

- **Problem:** it maps unknown message types (and `3rdparty`) to WIRE-1 code 11, which `hivemind_bus_client` has rejected as unassigned since 1.2.0a1, and it frames `bin` without the 4-bit payload-type field, so the hub reads a stream 4 bits short. Both are refused as malformed (evidence in `AUDIT.md`).
- **Proposal:** return `THALOVANT_ERR_UNSUPPORTED` for a type with no assigned code (including `3rdparty`) and for `bin`, pointing callers at text frames and at `thalovant_wire_binary_payload_header()`. Drop `3rdparty` from the type table for encoding, keep it for decoding old frames. Port the same change to the Node SDK's `encodeHiveBinaryFrame` so the two stay byte-compatible.
- **Impact:** medium; turns a silent drop at the hub into an error at the call site. A behaviour change, so a minor release with a changelog note.

## Mark the `binary` capability's reference reason as stale

- **Problem:** the Python reference's reason for this SDK under `binary` says `src/wire.c` "decodes JSON frames, not WIRE-1 bitstrings". It has decoded them since before 0.8 (`thalovant_wire_decode_binary`), and 0.9.0 adds a BINARY payload parser that delivers the clip even when the metadata is compressed.
- **Proposal:** update the reason in thalovant-python-sdk `contracts/sdk-parity.json`. The status stays `not-applicable` while zlib is out of scope; if inflating metadata is ever accepted, make it `required` with `binary-frames.json` as its vector (already vendored and tested here).
- **Impact:** low; keeps the parity record true.

## Hub-side deduplication of questions by request id

- **Problem:** `resend.h` must refuse to resend an ask of which any byte may have left, because the hub would run a second copy (a light switched twice, two timers).
- **Proposal:** the hub remembers the `request_id` of each utterance it dispatched for a minute, drops a repeat and announces that it does; only then may a device resend a written ask.
- **Impact:** medium effort, hub and all SDKs; closes the remaining lost-question case.

**Managed hub recovery.** Keep the late-answer and cancellation checks when changing request deadlines.
