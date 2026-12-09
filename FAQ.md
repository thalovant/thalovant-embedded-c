# FAQ: thalovant-embedded-c

**Can I manage chat apps (Telegram, Discord, Matrix, Mattermost, Twitch bridges) with this SDK?**
No. Chat apps are managed from the console, the Python, Node, Go and Rust SDKs, or the MCP server. `contracts/sdk-parity.json` records the `chat-apps` capability as not applicable here.

**The hub finished my ask and spoke nothing. Is that a timeout error?**
The library returns no error for it, nor for a timeout: it has no ask loop and no deadline. `thalovant_ask_classify()` reports `THALOVANT_ASK_HANDLED` when the hub says the turn is over, as it does for "stop". If your loop saw that and no speech or failure, the hub had nothing to say; if your deadline passed with no speech, no recorded failure and without it, the ask timed out. See [When nothing was said](docs/esp32-mqtt.md#when-nothing-was-said).

**Why does this repository change when the Python SDK adds a feature?**
The Python SDK is the parity reference. Each consumer records the reference digest it has reviewed, and answers every capability, in `contracts/sdk-parity.json`; the reference cannot release until every consumer has.

**How do I build the Noise prologue?**
Canonicalize the HELLO payload and the offer payload with `thalovant_json_canonicalize()`, then append the protocol name. The function needs a token pool and an output buffer from you and keeps no state. A float, `-0` or a duplicate key is refused rather than rewritten; close the connection. See step 3 of [docs/noise-v3.md](docs/noise-v3.md#handshake-and-canonical-prologue).

**How does a push-to-talk device send speech to the hub?**
Write the header with `thalovant_wire_binary_payload_header()` (type `THALOVANT_HM_BIN_STT_AUDIO_TRANSCRIBE`, metadata like `{"lang":"fr-fr","sample_rate":16000,"sample_width":2}`), put the 16 kHz 16-bit PCM right after it, and send it as one binary Noise message, or as 65000-byte chunks with markers 3, 4, 5. The hub answers `recognizer_loop:transcribe.response`. See [Binary messages](docs/noise-v3.md#binary-messages-audio-to-the-hub).

**Can I send audio with `thalovant_wire_encode_binary()`?**
No. It frames JSON message types and has no payload-type field, so the hub refuses a `bin` frame from it. Use `thalovant_wire_binary_payload_header()`. `AUDIT.md` has the details.

**Why is the metadata limited to 255 bytes?**
The WIRE-1 length field is 8 bits. `hivemind_bus_client` refuses longer metadata (`MetadataTooLarge`).
