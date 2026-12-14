# Quick facts: thalovant-embedded-c

| Fact | Value |
| :--- | :--- |
| Package | libthalovant (static library, include/thalovant) |
| Version | 0.11.0 (VERSION) |
| Hub frame tokens | 256 on the stack (`THALOVANT_ASK_STACK_TOKENS`), or a pool set with `thalovant_ask_use_tokens()` (0.11.0); `thalovant_json_count()` measures a frame |
| Regional ask fields | `thalovant_ask_region`, `thalovant_ask_build_payload_with_region()`, `thalovant_ask_build_frame_with_region()` (`include/thalovant/ask.h`); top-level context `system_unit`, `temperature_unit`, `time_format`, `date_format`; at most 16 bytes each (`THALOVANT_ASK_REGION_HINT_MAX`) |
| Public surface | caller-buffer wire functions (include/thalovant) |
| Parity | consumer of the Python reference; acknowledges digest `1c4d9d53a07d` (Python main 4c1bf61, 0.14.2 with #124 and #126; no SDK impact) in `contracts/sdk-parity.json` |
| Noise prologue | `thalovant_json_canonicalize()` (`include/thalovant/json.h`, `src/json_canonical.c`): Python `json.dumps(sort_keys=True, separators=(',',':'), ensure_ascii=False)` bytes |
| BINARY messages (audio) | `thalovant_wire_binary_payload_header()` / `_parse()` (`include/thalovant/wire.h`, `src/wire_binary_payload.c`); metadata <= 255 bytes; types `THALOVANT_HM_BIN_*` |
| Push-to-talk | send type 4 (`STT_AUDIO_TRANSCRIBE`), get `recognizer_loop:transcribe.response`; see `docs/noise-v3.md` |
| Chat apps (`/v1/bridges`) | not covered (`chat-apps` not applicable); see the Python, Node, Go or Rust SDK or the MCP server |
| Release | merge to `main` with release-relevant changes -> `auto-release.yml` |
