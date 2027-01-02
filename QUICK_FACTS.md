# Quick facts: thalovant-embedded-c

| Fact | Value |
| :--- | :--- |
| Package | libthalovant (static library, include/thalovant) |
| Version | 0.17.0 (VERSION) |
| Hub frame tokens | 256 on the stack (`THALOVANT_ASK_STACK_TOKENS`), or a pool set with `thalovant_ask_use_tokens()` (0.11.0); `thalovant_json_count()` measures a frame |
| Regional ask fields | `thalovant_ask_region`, `thalovant_ask_build_payload_with_region()`, `thalovant_ask_build_frame_with_region()` (`include/thalovant/ask.h`); top-level context `system_unit`, `temperature_unit`, `time_format`, `date_format`; at most 16 bytes each (`THALOVANT_ASK_REGION_HINT_MAX`) |
| Addresses without TLS | `thalovant_wire_ws_url()` refuses `ws://` to another machine, `thalovant_mqtt_endpoint()` a broker without TLS: `THALOVANT_ERR_CLEARTEXT` (-9). Opt-in, WSS only: `thalovant_wire_ws_url_allow_cleartext()` |
| Public surface | caller-buffer wire functions (include/thalovant) |
| Parity | consumer of the Python reference; acknowledges digest `9204bba5f275` (thalovant-python-sdk #144) in `contracts/sdk-parity.json` |
| Hub acceptance after XX | the caller waits: a frame that decrypts, or, on WSS only, the link still open 750 ms after the handshake once everything on the socket has been read; a close with 1008 before that is a refusal (1000 or 1005: an older hub's; "too many failed handshakes": not one); `thalovant_key_*` (`include/thalovant/key_verdict.h`, not in `thalovant.h`) keeps the verdict; see `docs/noise-v3.md` |
| Resend after a dropped link | `thalovant_resend_*` (`include/thalovant/resend.h`); `thalovant_resend_words_lost()` for a transcription that will not come |
| Volume by voice | `thalovant_volume_parse()`, `thalovant_volume_answer()` (`include/thalovant/volume.h`, not in `thalovant.h`): `mycroft.volume.*`, no tokens |
| What the hub heard | `thalovant_transcript_parse()` (`include/thalovant/transcript.h`, not in `thalovant.h`): `recognizer_loop:transcribe.response`, no tokens |
| Hub-confirmed wake word | `thalovant_wake_*` (`include/thalovant/wake_check.h`): announcement, check header, question header, verdict (score, times), the wait |
| Cheap frame filter | `thalovant_json_mentions()` (`include/thalovant/json.h`): no tokens |
| Upload codecs | mu-law, IMA ADPCM encoders (`include/thalovant/audio_codec.h`) |
| Noise prologue | `thalovant_json_canonicalize()` (`include/thalovant/json.h`, `src/json_canonical.c`): Python `json.dumps(sort_keys=True, separators=(',',':'), ensure_ascii=False)` bytes |
| BINARY messages (audio) | `thalovant_wire_binary_payload_header()` / `_parse()` (`include/thalovant/wire.h`, `src/wire_binary_payload.c`); metadata <= 255 bytes; types `THALOVANT_HM_BIN_*` |
| Push-to-talk | send type 4 (`STT_AUDIO_TRANSCRIBE`), get `recognizer_loop:transcribe.response`; see `docs/noise-v3.md` |
| Chat apps (`/v1/bridges`) | not covered (`chat-apps` not applicable); see the Python, Node, Go or Rust SDK or the MCP server |
| Release | merge to `main` with release-relevant changes -> `auto-release.yml` |

**Managed hub recovery.** When `thalovant_ask_classify` returns `THALOVANT_ASK_WAITING`, a managed hub has queued the matching question. Keep collecting the final reply without repeating the command. Your application owns the clock. Before any reply, you can extend the default deadline once by 45 seconds. Keep caller deadlines fixed.
