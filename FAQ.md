# FAQ: thalovant-embedded-c

**`thalovant_wire_ws_url()` or `thalovant_mqtt_endpoint()` returns `THALOVANT_ERR_CLEARTEXT` (-9). Why?**
The address has no TLS, so the access key or the broker's password would cross the network readable. Use `wss://` or `mqtts://`. For a hub on a network you trust, `thalovant_wire_ws_url_allow_cleartext()` writes a `ws://` address; `ws://localhost` needs no opt-in. MQTT has no opt-in, as in the other Thalovant SDKs.

**My device says "sent", but the hub never got the event. Why?**
Most likely the hub refused the device's key. After an XX handshake it does that by closing the connection, and the close can arrive after your first frames have gone out. Neither `state.ready` nor a write that returned means the hub accepted you. Wait for a KK handshake, a frame from the hub that decrypts, or, on WSS only, a connection still open 750 ms after the handshake once you have read what is on the socket. MQTT shows no close from the hub, so there the timer proves nothing. A close with 1000, 1008 or no status (1005) before that is a refusal: pair the device again. See [docs/noise-v3.md](docs/noise-v3.md#the-last-message-you-write-is-not-acceptance).

**The hub closed the connection. Is my device's key refused?**
Pass the close to `thalovant_key_on_close()` (`include/thalovant/key_verdict.h`). 1008 before the connection is accepted is a refusal, unless the reason starts "too many failed handshakes", which says nothing about your key: wait a minute. Hubs today do not refuse with 1000 or no status (1005); older ones did, so `thalovant_key_refused_after()` counts those the second time in a row. Anything else is a lost connection.

**The link dropped while my device was sending a question. May I send it again?**
Ask `thalovant_resend_hold()` (`include/thalovant/resend.h`). Yes, once and within 6 s, if no byte of it was handed to the socket, or if it is audio sent only to be transcribed. No if any byte of an ask may have left: the hub would run it twice.

**How does a device have its hub confirm a wake word?**
With `include/thalovant/wake_check.h`: parse the hub's announcement, send the clip after `thalovant_wake_check_header()`, parse the verdict and let `thalovant_wake_wait_poll()` say when to decide alone. Only ask a hub that announced itself on the current connection.

**May a device apply its own rule to the hub's score?**
Yes, with `thalovant_wake_verdict.score_millionths`, and only for the model the rule was measured with: compare `thalovant_wake_verifier.model` first. `score_permille` is rounded, so use it for a log and not for a cutoff.

**Every frame goes through the wake check parsers. Is that expensive?**
Ask `thalovant_json_mentions()` first, once per parser: with `THALOVANT_WAKE_VERIFIER_TYPE` before `thalovant_wake_verifier_parse()` and with `THALOVANT_WAKE_VERDICT_TYPE` before `thalovant_wake_verdict_parse()`. One filter does not serve both, since an announcement does not hold the verdict's type. It uses no tokens, and nearly every frame is something else.

**Can I compress audio before sending it?**
Only for a hub whose announcement lists the codec (`thalovant_wake_verifier.mulaw` / `.adpcm`). The encoders are in `include/thalovant/audio_codec.h`.

**How does a device tell the hub its units and clock (metric or imperial, 24 or 12 hours)?**
Build the ask with `thalovant_ask_build_frame_with_region()` and a `thalovant_ask_region` (`system_unit`, `temperature_unit`, `time_format`, `date_format`, OVOS's values). They go at the top of the message context, where the Thalovant skills read them (thalovant-skill-weather `_units()`, thalovant-skill-date-time `_clock_for()`): HiveMind and ovos-core rebuild `session` with the hub's own defaults, so a device's setting cannot travel there.

**Can I manage chat apps (Telegram, Discord, Matrix, Mattermost, Twitch bridges) with this SDK?**
No. Chat apps are managed from the console, the Python, Node, Go and Rust SDKs, or the MCP server. `contracts/sdk-parity.json` records the `chat-apps` capability as not applicable here.

**The hub finished my ask and spoke nothing. Is that a timeout error?**
The library returns no error for it, nor for a timeout: it has no ask loop and no deadline. `thalovant_ask_classify()` reports `THALOVANT_ASK_HANDLED` when the hub says the turn is over, as it does for "stop". If your loop saw that and no speech or failure, the hub had nothing to say; if your deadline passed with no speech, no recorded failure and without it, the ask timed out. See [When nothing was said](docs/esp32-mqtt.md#when-nothing-was-said).

**Why does this repository change when the Python SDK adds a feature?**
The Python SDK is the parity reference. Each consumer records the reference digest it has reviewed, and answers every capability, in `contracts/sdk-parity.json`; the reference cannot release until every consumer has.

**Does this library redact URLs, drop `input`/`ctx` from error bodies, or compare a sign-in callback port (Python 0.14.2)?**
No, and it has nothing to do so with. It reads no API error body, has no `as_dict()` and opens no callback listener, so `api-errors`, `intercom`, `browser-login` and `identity` stay not applicable in `contracts/sdk-parity.json`. If your firmware logs a `thalovant_identity` endpoint or a hub URL, cut everything between `//` and the last `@` before the host from it yourself (`user:password@`, and `token@` with no password too), and keep `input` and `ctx` out of any intercom error you log.

**How does a device take "turn it up" from its hub?**
With `include/thalovant/volume.h`: `thalovant_volume_parse()` reads the hub's `mycroft.volume.*` messages, and `thalovant_volume_answer()` writes the data of the answer when the hub asks for the level. A device that does not answer has no volume by voice. See [the voice guide](docs/esp32-voice.md#set-the-volume-to-40-changes-nothing).

**How do I build the Noise prologue?**
Canonicalize the HELLO payload and the offer payload with `thalovant_json_canonicalize()`, then append the protocol name. The function needs a token pool and an output buffer from you and keeps no state. A float, `-0` or a duplicate key is refused rather than rewritten; close the connection. See step 3 of [docs/noise-v3.md](docs/noise-v3.md#handshake-and-canonical-prologue).

**How does a push-to-talk device send speech to the hub?**
Write the header with `thalovant_wire_binary_payload_header()` (type `THALOVANT_HM_BIN_STT_AUDIO_TRANSCRIBE`, metadata like `{"lang":"fr-fr","sample_rate":16000,"sample_width":2}`), put the 16 kHz 16-bit PCM right after it, and send it as one binary Noise message, or as 65000-byte chunks with markers 3, 4, 5. The hub answers `recognizer_loop:transcribe.response`, which `thalovant_transcript_parse()` (`include/thalovant/transcript.h`) reads. See [Binary messages](docs/noise-v3.md#binary-messages-audio-to-the-hub).

**Can I send audio with `thalovant_wire_encode_binary()`?**
No. It frames JSON message types and has no payload-type field, so the hub refuses a `bin` frame from it. Use `thalovant_wire_binary_payload_header()`. `AUDIT.md` has the details.

**Why is the metadata limited to 255 bytes?**
The WIRE-1 length field is 8 bits. `hivemind_bus_client` refuses longer metadata (`MetadataTooLarge`).

## Why does `thalovant_ask_classify()` return `THALOVANT_ERR_NOMEM` on a speak? (0.11.0)

The frame needs more tokens than the parser has: 256 by default, on the stack. A speak that carries a screen card (Thalovant Weather's forecast: about 400 tokens) does not fit. Give the event functions a pool once at start, `thalovant_ask_use_tokens(pool, cap)`, from memory that lives as long as the device runs (on an ESP32, PSRAM). Then call them from one task. `thalovant_json_count(frame, len)` says what a frame needs, so log it when one still does not fit.

**Managed hub recovery.** When `thalovant_ask_classify` returns `THALOVANT_ASK_WAITING`, a managed hub has queued the matching question. Keep collecting the final reply without repeating the command. Your application owns the clock. Before any reply, you can extend the default deadline once by 45 seconds. Keep caller deadlines fixed.
