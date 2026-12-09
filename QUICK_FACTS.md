# Quick facts: thalovant-embedded-c

| Fact | Value |
| :--- | :--- |
| Package | libthalovant (static library, include/thalovant) |
| Version | 0.9.0 (VERSION) |
| Public surface | caller-buffer wire functions (include/thalovant) |
| Parity | consumer of the Python reference; acknowledges digest `1e56099da5db` in `contracts/sdk-parity.json` |
| Noise prologue | `thalovant_json_canonicalize()` (`include/thalovant/json.h`, `src/json_canonical.c`): Python `json.dumps(sort_keys=True, separators=(',',':'), ensure_ascii=False)` bytes |
| BINARY messages (audio) | `thalovant_wire_binary_payload_header()` / `_parse()` (`include/thalovant/wire.h`, `src/wire_binary_payload.c`); metadata <= 255 bytes; types `THALOVANT_HM_BIN_*` |
| Push-to-talk | send type 4 (`STT_AUDIO_TRANSCRIBE`), get `recognizer_loop:transcribe.response`; see `docs/noise-v3.md` |
| Chat apps (`/v1/bridges`) | not covered (`chat-apps` not applicable); see the Python, Node, Go or Rust SDK or the MCP server |
| Release | merge to `main` with release-relevant changes -> `auto-release.yml` |
