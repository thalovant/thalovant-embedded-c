# Changelog

## 0.17.0 - 2027-01-02

The library no longer writes an address that would send the access key, or the broker's password, over a network without encryption. **A device that uses `ws://` to another machine, or MQTT without TLS, stops connecting until it changes.**

- **`thalovant_wire_ws_url()` refuses `ws://`** with the new `THALOVANT_ERR_CLEARTEXT` (-9), unless the host is `localhost`, in 127.0.0.0/8 or `::1`. Use `wss://`. On a network you trust, call `thalovant_wire_ws_url_allow_cleartext()`.
- It takes `ws://` and `wss://` only, in any case. Another scheme, or none, is `THALOVANT_ERR_INVALID`; it used to be copied.
- **`thalovant_mqtt_endpoint()` refuses a broker without TLS** with the same error, on this machine too, as the other Thalovant SDKs do. With `tls` set, `tcp://` becomes `mqtts://` as `mqtt://` did. A scheme other than `mqtt`, `mqtts`, `tcp` and `ssl` is `THALOVANT_ERR_INVALID`.
- After any error both leave `""` in the buffer, so a caller that missed the error has no address to dial.
- New: `thalovant_host_is_loopback()` (`thalovant/topics.h`).

## 0.16.0 - 2026-12-27

The library could send audio to be transcribed and not read the answer. Additions only: nothing that was here changed. The new header is not in `thalovant/thalovant.h`: include it by name.

- **What the hub heard** (`thalovant/transcript.h`). `thalovant_transcript_parse()` reads a `recognizer_loop:transcribe.response` frame: the best transcription into the caller's buffer, `""` when nothing was heard, with no token pool. Words that do not fit are cut after a whole character and marked, instead of refused.
- It also reads two members some hubs add: `complete` (the words are a whole request) and `hub_ms.stt` (how long the hub took).

## 0.15.0 - 2026-12-27

The volume by voice. Additions only: nothing that was here changed. The new header is not in `thalovant/thalovant.h`: include it by name.

- **What the hub asks of the device's volume** (`thalovant/volume.h`). `thalovant_volume_parse()` reads OVOS's `mycroft.volume.*` messages (the level, a new one, louder, softer, mute, unmute, toggle) without a token pool, and turns the fraction they carry into whole percent.
- **The answer to "what is the volume?"**: `thalovant_volume_answer()` writes its data without floating-point printing.

## 0.14.0 - 2026-12-27

Whether the hub took the device's key, as functions instead of a sample to copy, and a correction to the guide. Additions only: nothing that was here changed. The new header is not in `thalovant/thalovant.h`: include it by name.

- **The hub's verdict on the device's key** (`thalovant/key_verdict.h`). `thalovant_key_after_handshake()`, `_on_frame()`, `_on_quiet()` and `_on_close()` keep one connection's verdict; `thalovant_key_refused_after()` says, over several connections, when to ask for the device to be paired again; `thalovant_close_code()` reads a WebSocket close frame.
- **Corrected: "too many failed handshakes" is not a refused key** (`docs/noise-v3.md`). The hub closes with 1008 for it too, and the guide and its sample called every 1008 a refusal. The right device gets it when another one failed on the same connection, or from the same address, within the last minute. A device that copied the sample may have asked to be paired again for nothing.
- **Corrected: 1000 and no status are an older hub's refusal.** The guide listed them beside 1008. Hubs today name every refusal with 1008. The new functions still take the two for a refusal, the second time in a row.
- The guide now says to go by the close code and not by its text, except for "too many failed handshakes", and to go on trying slowly after a refusal.

## 0.13.0 - 2026-12-26

The rest of the wake check, so that a device needs no JSON code of its own for it. Additions, and one stricter check (a NUL inside the hub's word): no function signature, constant or wire byte that was here changed. `thalovant_wake_verifier` and `thalovant_wake_verdict` have new fields at their end, so rebuild what includes them.

- **The hub's model, by name.** `thalovant_wake_verifier.model`: scores of two models do not compare, so a rule built on a score needs to know whose score it is.
- **The score without rounding to thousandths.** `thalovant_wake_verdict.score_millionths` (`score_permille` stays): 0.2996 is 300 thousandths, which a cutoff of 0.3 takes for a yes. An exponent (`5e-05`) is read.
- **Where the time went.** `hub_ms` and `score_ms`: the hub's own time for a check, and the scoring's part of it.
- **A verdict without a usable answer still names its check.** `thalovant_wake_verdict_parse()` returns `THALOVANT_ERR_INVALID` as before, and now fills in `has_id` and `id`.
- **The question while the verdict is awaited.** `thalovant_wake_question_header()` writes the header of a question sent early to a hub that says `after_check`. The library read that field and had nothing to act on it with.
- **A name with a NUL inside is no name.** A `model` such as `"x\u0000y"` is read as none, so that it never compares equal to the model `x`. The one change to something that was here: an announcement whose `word` holds a NUL is now `THALOVANT_ERR_INVALID`; it used to be read as the shorter word, or as an empty one that no check could be sent for.
- `thalovant_json_mentions()` (`thalovant/json.h`): whether a frame holds a text, without a token. Most frames are not the one a parser waits for.
- `thalovant_resend_words_lost()` (`thalovant/resend.h`): the connection that carried a recording is gone, so its words will not come. Hold the recording now instead of waiting for a deadline.

## 0.12.4 - 2026-12-25

- **A blank port is blank at any length.** A port made of 32 spaces or more did not fit the buffer `thalovant_json_as_int()` reads a number in, so `thalovant_identity_parse()` refused the file with `THALOVANT_ERR_INVALID` instead of taking the next spelling. Leading whitespace, escaped or not, is now skipped first. No function or wire byte changed. Found by the automated review of #59.

## 0.12.3 - 2026-12-25

No function, wire byte or error code was added or changed; one field of an identity file is read differently.

- **A blank port hides no other.** `thalovant_identity_parse()` takes the first of `default_port`, `defaultPort`, `port` and `hub_http_port` that is not null, empty or spaces; all blank gives 5679. Before, `{"defaultPort": "", "port": 5681}` gave 5679. `port` now comes before `hub_http_port`, as in the other SDKs: this matters only to a file that holds both with different values. A value that is no port is still `THALOVANT_ERR_INVALID`.
- **What to cut from a hub address before you log it.** The FAQ said `user:password@`; an address can also carry a name or token alone (`mqtt://token@broker`). Cut everything between `//` and the last `@` before the host.
- **Where the compressed-metadata bit is** (`docs/noise-v3.md`). It is counted from the byte that holds the frame's start bit, which is `09` in an unversioned frame and `0c` in a versioned one, not always from a `09`. Reading `metadata_compressed` was and stays the simple way.
- The headers of `thalovant_wake_check_header()` (PCM16, mu-law, ADPCM) are now compared byte for byte with what the hub's own encoder writes.

## 0.12.2 - 2026-12-24

Documentation only: no function, wire byte or error code changed.

- **The last handshake message you write is not acceptance.** After XX, a hub that refuses this device's key says so by closing the connection, after your last handshake message and possibly after your first frames. The guides did not say it, so a device that followed them could report an event as sent that the hub never took. [docs/noise-v3.md](docs/noise-v3.md#the-last-message-you-write-is-not-acceptance) now says what to wait for (a KK handshake, a frame that decrypts, the link still open 750 ms after the handshake, or the close), which close codes are a refusal (1000, 1005 and 1008 before any frame from the hub), and shows a small state machine for it. `docs/linux-websocket.md`, `docs/esp32-voice.md` and the comment on `thalovant_noise.ready` point to it.
- If your firmware reports "connected" or "sent" as soon as its handshake or its write is done, add this wait. The library cannot do it for you: it has no socket and no clock.
- `contracts/sdk-parity.json` acknowledges the Python reference `afabee10879a` (thalovant-python-sdk #134).

## 0.12.1 - 2026-12-24

- When `thalovant_ask_classify` returns `THALOVANT_ASK_WAITING`, a managed hub has queued the matching question. Keep collecting the final reply without repeating the command. Your application owns the clock. Before any reply, you can extend the default deadline once by 45 seconds. Keep caller deadlines fixed.

## 0.12.0 - 2026-12-17

Three helpers for voice devices. All are caller-buffer, allocation-free and transport-agnostic; nothing that was here changed.

- **When a question may be resent after the link dropped** (`thalovant/resend.h`). A question of which nothing left waits up to 6 s for the link and goes once. An ask of which any byte may have been written is never sent again, so a command cannot run twice. Audio sent only to be transcribed may go again. Same rule as the other Thalovant SDKs (thalovant-python-sdk #130) and the Thalovant Mini.
- **A wake word confirmed by the hub** (`thalovant/wake_check.h`). Parses the hub's `thalovant.wake.verifier` announcement and `thalovant.wake.verdict` answers (with the reasons for a clip that was not scored), writes the header of a check, and says when to stop waiting for the hub and decide alone. Nothing about any model.
- **Compressed audio upload** (`thalovant/audio_codec.h`). G.711 mu-law (2:1) and IMA ADPCM (4:1) encoders as the hub decodes them, tested against the output of the hub's own decoder. `thalovant_wake_check_header()` refuses a codec the hub did not list.
- New guide, [docs/esp32-voice.md](docs/esp32-voice.md): what bites when building a voice device on an ESP32.

## Unreleased

- No SDK impact: `contracts/sdk-parity.json` acknowledges the Python reference `1c4d9d53a07d` (thalovant-python-sdk 4c1bf61: 0.14.2, #124, #126). The six changes (the API error's `detail` read from `message`; `fields`; intercom errors without `input`/`ctx`; no transport cause for an unreachable API; the native sign-in port; `user:password@` stripped from every URL in `as_dict`) all belong to the control plane or to identity objects this library does not have, so no code, vector or version changes. No release.

## 0.11.1 - 2026-12-14

- Automated patch release of the unreleased changes on `main` since v0.11.0.

## 0.11.0 - 2026-12-13

- `thalovant_ask_use_tokens()` (`thalovant/ask.h`) gives the ask event functions a token pool to parse hub frames into: `thalovant_ask_classify()`, `thalovant_ask_audio_decode()`, `thalovant_ask_event_*()`, `thalovant_ask_refusal_*()`. Without one they keep a stack array of `THALOVANT_ASK_STACK_TOKENS`, which defaults to `THALOVANT_WIRE_MAX_TOKENS` (256).
  - Why: a speak that carries a screen card did not fit and came back `THALOVANT_ERR_NOMEM`. Thalovant Weather's forecast card (12 hours, 5 days) needs about 400 tokens, so the Thalovant Mini lost the sentence and heard only the end of the turn.
  - The pool is shared, so call the event functions from one task at a time. A device that always sets a pool can define `THALOVANT_ASK_STACK_TOKENS` as 1 to keep their stack small.
  - `thalovant_ask_token_cap()` says the current limit.
- `thalovant_json_count()` (`thalovant/json.h`) returns the tokens `thalovant_json_parse()` needs, without storing any: use it to size a pool, or to log what a frame that did not fit needed.
- Fixed: a backslash followed by a raw NUL byte inside a string was taken for an escape; `thalovant_json_parse()` and `thalovant_json_count()` now return `THALOVANT_ERR_JSON` for it.

## 0.10.0 - 2026-12-13

- `thalovant_ask_build_payload_with_region()` and `thalovant_ask_build_frame_with_region()` (`thalovant/ask.h`) add a device's regional settings at the top of the message context: `system_unit` ("metric"/"imperial"), `temperature_unit` ("celsius"/"fahrenheit"), `time_format` ("full" for 24 h, "half" for 12 h) and `date_format` ("DMY"/"MDY"/"YMD"), OVOS's names. The hub's skills read a device's own settings there; the session carries the hub's. A new `thalovant_ask_region` struct holds them, so `thalovant_ask_hints` and every caller's initializer are unchanged. Each value is trimmed, a blank one is left out, one longer than `THALOVANT_ASK_REGION_HINT_MAX` (16) bytes is `THALOVANT_ERR_INVALID`. With a NULL region the frame is byte for byte what `*_with_hints` builds (tested).

## 0.9.0 - 2026-12-08

- `thalovant_json_canonicalize()` (`thalovant/json.h`) writes the canonical JSON the Noise prologue needs (`docs/noise-v3.md`, step 3): the bytes of Python `json.dumps(sort_keys=True, separators=(',', ':'), ensure_ascii=False)`. Keys sort recursively by code point, compared unescaped; `\uXXXX` becomes UTF-8 with surrogate pairs joined; only `"`, `\`, the short escapes and other control characters stay escaped (`\u00xx`, lowercase); `/` is not escaped. The caller provides the token pool and output buffer, and the function keeps no state, so it is reentrant. Fractions, exponents, `-0` and lone surrogates return `THALOVANT_ERR_UNSUPPORTED`; duplicate keys return `THALOVANT_ERR_INVALID`; malformed JSON, invalid UTF-8 and trailing bytes return `THALOVANT_ERR_JSON`. Tested against the Node SDK Noise fixture: the HELLO and offer, given out of order and with `\u00e9` escaped, canonicalize to the first bytes of all four recorded prologues. A differential run against CPython agreed on 6000 random documents.
- `thalovant_wire_binary_payload_header()` and `thalovant_wire_binary_payload_parse()` (`thalovant/wire.h`) write and read HiveMind BINARY messages (audio, files) the way `hivemind_bus_client` does: `09`, `0x80 | (M >> 4)`, the nibble stream `[M & 0xF, metadata..., bin_type]`, then the raw payload. The header goes in front of the audio, so the clip is never copied, and the parser points into the caller's frame. Metadata is at most 255 bytes (the length field is 8 bits; the hub's client refuses more). The parser reads unversioned and versioned frames; for zlib-compressed metadata (bit `0x10` of the second byte of an unversioned frame, of the third of a versioned one, whose 8-bit version comes first; read `metadata_compressed` rather than the byte) it returns `THALOVANT_ERR_UNSUPPORTED` with `metadata_compressed` set and no metadata text, but still delivers the payload type and the clip. The encoder never sets that bit. `THALOVANT_HM_BIN_*` names the payload types.
- Vendors `binary-frames.json` from thalovant-python-sdk (v0.13.0): BINARY frames from `hivemind_bus_client`'s own encoder, now run through the parser. `tools/generate-binary-frames-vectors.mjs` renders it as `tests/binary_frames_vectors.h`, and `make vectors` checks it.
- `docs/noise-v3.md` shows how a binary message travels over Noise: marker `1`, or chunks of at most 65000 bytes after markers `3`, `4` and `5`, with nothing encrypted in between. It also covers the push-to-talk flow: type 4 (`STT_AUDIO_TRANSCRIBE`) gets `recognizer_loop:transcribe.response` back.
- `tools/noise-fixture-header.py` also renders the fixture's HELLO, offer and all four prologues. Its constants are now `const` pointers, so more than one test file can include the header.
- `thalovant_wire_encode_binary()` is unchanged. Do not use it for `bin` or for message types it does not know: see `AUDIT.md`.

## 0.8.4 - 2026-11-29

- Says how an ask ends when the hub finishes it and speaks nothing, as for "stop" (thalovant-python-sdk 0.14.1, `ThalovantNoReplyError`). This library has no ask loop, deadline or timeout error code, so it adds no error: no function, error code or behaviour changes. `include/thalovant/ask.h` and `docs/esp32-mqtt.md` now give the caller's rule. `THALOVANT_ASK_HANDLED` with no speech and no failure is a hub with nothing to say, and the connection stays; a deadline with no speech, no recorded failure and no `HANDLED` is a timeout. After a negative return from `thalovant_ask_classify()` do not report "nothing to say", because that frame may have been the speech.
- Vendors `no-reply-vectors.json` and runs its four bus cases through `thalovant_ask_classify()`, with the caller's loop written in the test. The two query cases are not run: this library builds no query frame and does not classify `hive.query.complete`.
- `make vectors`, and so `make test`, now fails when any generated vector header has drifted. It reported only the last check's result.

## 0.8.3 - 2026-11-14

- Automated patch release of the unreleased changes on `main` since v0.8.2.

## 0.8.2 - 2026-11-08

- Automated patch release of the unreleased changes on `main` since v0.8.1.

## 0.8.1 - 2026-11-03

- Automated patch release of the unreleased changes on `main` since v0.8.0.

## 0.8.0 - 2026-10-11

- `thalovant_intent_list_all_build_payload()` / `_frame()` ask `ovos.intent.list` with no language anywhere in the frame, so the hub lists every language it loaded. A hub loads its `lang` and `secondary_langs` and lists nothing under any other tag: measured on all 13 public hubs on 2026-10-11, a phone set to es-ES, ja-JP or de-DE got zero rows from a hub that answers those people in its own language. The existing builders still read a NULL `lang` as `en-us`, byte for byte.
- `thalovant_intent_event` gains `session_lang`, the `context.session.lang` the hub stamped on its reply. On a reply to the language-less listing it is the language the hub opened the session in, its own default (en-US on Daily Desk, which lists fr-FR first).
- Which of the hub's languages to show stays the caller's choice. This library holds no inventory and has no closest-language matcher; that needs CLDR's language distance data, the same footprint question as zlib under `binary`. `include/thalovant/intents.h` spells out the reference's order: candidates are languages with an enabled template row, then the same language in another region, then `session_lang` when the hub listed it, then the most template rows with the first listed winning a tie. The tests walk a real reply through that order.
- `thalovant_skills_list_build_payload()` / `_frame()` ask `ovos.skills.list`, and `thalovant_skills_fallbacks()` delivers the fallback skills of its reply: rows whose `capabilities` holds `"fallback"` and whose `session_id` is absent, null, `""` or `"default"`. Malformed rows are skipped. Ids come trimmed, once each, in skill-id order, with no allocation. Known and unknown stay apart: a count (0 is a known empty list) against `THALOVANT_ERR_HUB_REFUSED` for `ok: false`, `THALOVANT_ERR_MISSING` when `skills` is not a list, and `THALOVANT_ERR_POLICY_DENIED` for a denial. No priority is reported, because none is served. A connection needs `ovos.skills.list` on its allow-list.
- `ovos.skills.fallback.list` is deprecated. ovos-core #988 reverted it the day #951 added it, so no hub answers it and a caller waiting on it spent its whole timeout for nothing. Its constants, builders and `THALOVANT_FALLBACK_LIST_RESPONSE` stay so nothing exported disappears.
- Acknowledges parity references `600b10e7e159` (thalovant-python-sdk 0.9.6) and `5b973a65ab58` (0.9.7). 0.9.6 asks the usual form when a listing has keyword rows but no sentence, not only when it is empty. That is a change to the reference's retry loop, and this library has no loop: the caller sends every listing and decides on the answer, so nothing here changes for it. `src/intents.c`, `include/thalovant/intents.h` and `tests/test_intents.c` are now declared under the contract's `runtime` capability.

## 0.7.3 - 2026-10-02

- Automated patch release of the unreleased changes on `main` since v0.7.2.

## 0.7.2 — unreleased

- `thalovant_reply_claimed_with_meta()` lets a skill positively claim a fallback-tier answer. `thalovant_reply_claimed()` treated every fallback-stage reply as "nothing matched," because OVOS's own fallback priority band puts a skill that vocabulary-gates its own narrow answers in the same tier as the fleet's generic catch-all -- `pipeline_id` alone cannot tell them apart. A skill's own `speak` event may now carry `data.meta.thalovant_claimed = true`; the new `thalovant_ask_event_claim_asserted()` reads that literal-`true` signal off a correlated event, and `thalovant_reply_claimed_with_meta()` checks it first, before the existing pipeline-tier heuristic, and after the handled/failed guard so it can never rescue a failed reply. `thalovant_reply_claimed()` keeps its exact prior signature and behavior, calling the new function with no assertion.
- Acknowledges parity reference `841f3bbeec23` (thalovant-python-sdk 0.9.2, not yet merged to `main`; recorded ahead of it as a coordinated additive rollout per `contracts/README.md`, superseding the `50d65c1596a9` reference acknowledged earlier on this branch). `reply-claim-vectors.json` re-vendored with its new `metas` and `names` arrays and eight new cases; `tools/generate-reply-claim-vectors.mjs` now also emits one bus frame per context carrying that context's meta (and, when present, its non-`speak` event name), so the C tests derive claim assertion through the real accessor rather than a transcribed bit.
- Fixes two CodeRabbit findings from review: `thalovant_ask_event_claim_asserted()` now rejects any event that is not `speak`/`ovos.utterance.speak` before reading `data.meta.thalovant_claimed`, so a correlated `ovos.utterance.handled` frame carrying the same meta shape can no longer be misread as the skill's own assertion (matches the reference's `50d65c1596a9` -> `841f3bbeec23` fix). `tools/generate-reply-claim-vectors.mjs` no longer passes `Array.prototype.map`'s index argument as `meta` when building the skill-id frames, which had silently corrupted `tests/reply_claim_vectors.h` with `"meta":0`-style indices instead of each case's real fixture metadata.

## 0.7.1 — 2026-09-28

- `docs/noise-v3.md` no longer tells callers never to "retry with weaker authentication on a failed handshake". That contradicted the KK-then-XX rule every SDK follows. When a pinned KK attempt is refused (the hub closes with 1000, 1008 or no status during it) or its answer does not authenticate, the caller opens one new connection at once and uses XX. A KK attempt that only ran out of time is not retried. The pin is still checked when XX completes, so it is not weaker, and only XX tells a changed password from a changed hub key. The page now says how to do it with `thalovant_noise_select` and `thalovant_noise_init`.
- Acknowledges parity reference `d33dc2be8b00` (thalovant-python-sdk 0.9.1). The new `link-carriers` capability is declared not applicable, since the caller owns every carrier. The `binary` declaration now says what `src/wire.c` does: it decodes WIRE-1 and refuses a compressed part, and zlib is the real blocker. Nothing else in this library changes. Its two required capabilities, `refusal` and `runtime`, have unchanged vectors.

## 0.7.0

- `thalovant_ask_refusal()` reads what the hub said when it refused: the type, the code, the reason, and -- for a spent `intent_quota_exceeded` -- which counter ran out, its limit, how much was used and how long until it resets. Without them an integrator could only say "refused", which is what an app showed somebody who had simply used up the day. `thalovant_ask_refusal_allowed()` walks the types the connection may publish, non-blank and trimmed, one bounded copy at a time.
- `thalovant_refusal_belongs_to_ask()` is the shared rule for a denial the hub could not correlate. The hub builds `hive.policy.denied` with source and destination context only, so it carries no request id and names the refused type instead: that is enough when the caller has one utterance out, and a guess when a second ask, a query, or a fire-and-forget utterance inside `THALOVANT_UNTRACKED_UTTERANCE_GRACE_SECONDS` could be the one refused. The counts stay the caller's, as correlation ids already are: this library owns no sockets and no ask loop.
- A count is whole, non-negative and no larger than `THALOVANT_POLICY_COUNT_MAX` (2**53-1, the largest whole number every JSON decoder holds exactly); anything else reads as 0. Above that ceiling a decoder backed by a double can no longer tell one whole number from the next, so two SDKs would report different allowances for the same denial. A number past `LLONG_MAX` reads as 0 too, rather than the clamped value `strtoll` returns.
- **Breaking:** the quota fields of `thalovant_refusal` are `int64_t` rather than `long`. The ceiling above is the contract's and does not shrink on a target whose `long` is 32 bits.
- Declares the parity contract's new `refusal` capability. `tests/refusal_vectors.h` is generated from the shared `refusal-vectors.json` by `tools/generate-refusal-vectors.mjs`, and `make vectors-strict` re-checks it, so a changed expectation upstream has something here to notice it.

## 0.6.3 - 2026-09-16

- Automated patch release of the unreleased changes on `main` since v0.6.2.

## 0.6.2 - 2026-09-16

- Automated patch release of the unreleased changes on `main` since v0.6.1.

## 0.6.1 — 2026-09-13

- Add caller-buffer pipeline/skill stamp extraction and a reply-claim classifier; retain caller ownership of ordered ID storage. Reject embedded NUL and undersized buffers.

## 0.6.0 — 2026-09-12

- Add allocation-free request language/pipeline/location hints, location JSON construction, speakable intent patterns, audio event classification and bounded embedded audio decoding.
- Expose reply media budgets and event language extraction while preserving existing request wire bytes and transport-agnostic integration.

## 0.5.1 - 2026-09-09

- Validate every direct object member separator before a shallow key lookup
  returns a matching value, including malformed suffixes after that value.
  Preserve first-duplicate-key precedence, bounded memory, and shallow nested
  container validation. Malformed intent-response objects are now refused.
- Make legacy examples stop before sealing or publishing failed buffers,
  document unique active correlation IDs and the unmatched-intent event, and
  cover slash-only MQTT prefixes.

## 0.5.0 - 2026-09-09

- Add fallback-handler query builders and reply classification, preserving
  unknown versus known-empty inventories. Document silent manifest fallback
  and successful replies superseding a soft intent miss.
- Reject codec sizes that overflow size arithmetic or the public int result,
  malformed Base64 padding, malformed JSON numbers, unrepresentable JSON
  offsets, and overflowing integer conversions.
- Add a Node-generated fallback-query fixture and regression cases. Run
  network-free protocol fuzzing with fatal ASan/UBSan checks in every PR's CI,
  alongside the GCC/Clang unit suites and sanitizer suite.

## 0.4.1 - 2026-09-09

- Reject invalid Noise pattern/step combinations before reading handshake token
  tables, including a caller-modified KK session at terminal step 2. Preserve
  output buffers, clear reported output length, and wipe failed state.
- Document the legacy crypto-key entropy requirement without changing its
  Node-compatible derivation; v3 Noise uses separate AES256 session keys.
- Add read/write bounds regressions for both patterns and invalid caller state.

## 0.4.0 - 2026-09-09

- Add allocation-free HiveMind v3 Noise XXpsk2/KKpsk0 with mutually advertised
  AESGCM negotiation, X25519, SHA256/HKDF, AES256-GCM and the exact Argon2id PSK.
- Enforce persisted caller hub pins, ordered transport counters, chunk sequence
  checks, and terminal authentication/protocol errors. Caller owns networking,
  entropy, static keys, pin storage and reassembly; 64 MiB Argon scratch is
  optional when the exact prederived PSK is securely provisioned.
- Add independent Node XX/KK transcripts, RFC X25519, NIST AES256, Argon KATs,
  tamper/replay/pin/capacity/reconnect tests. Legacy API remains available and
  its examples are explicitly marked v2-only.

## 0.3.0 - 2026-09-05

- `thalovant_intent_list_rows` returns the new `THALOVANT_ERR_HUB_REFUSED`
  for an `ovos.intent.list.response` that says `{"ok": false, "error": ...}`,
  where it used to return the same zero rows an empty manifest returns. A
  refused listing has told us nothing, and walking it as no intents showed a
  person a device that can do nothing; the hub's own words are in
  `thalovant_intent_event.error`. `thalovant_intent_definitions` keeps
  returning 0 for a describe that says `ok: false`, which is a real answer —
  the hub does not know that registration, so the intent simply has no
  sentences. Reported by the Kotlin port's review (thalovant-python-sdk#34).
- Add `thalovant_intent_allowed_types`, the walker for the message types a
  `hive.policy.denied` says the connection may publish. The list carries
  only non-empty string entries, trimmed: a number or a null there is not a
  message type, and neither is `""` or `"  "`, and naming one would send an
  operator reading which types to allow after `"3"`, `"null"`, or nothing at
  all. `thalovant_intent_event.allowed_count` now counts those entries
  rather than every JSON element, and a list naming no type — or one too
  malformed to walk — leaves `allowed_json` NULL with the denial still
  standing on `denied_type`, `code` and `reason`. Reported by the Kotlin
  port's review (thalovant-python-sdk#34) and its follow-up on the blanks
  (thalovant-python-sdk#35).
- Document what a connection's allow-list must hold for the inventory:
  `ovos.intent.list` to read the manifest, and `ovos.intent.describe` only
  when it goes on to ask for the sentences behind a registration.

## 0.2.0 - 2026-09-05

- Add the intent inventory (`thalovant_intents`): a satellite asks its hub
  what can be said over its own session, with no control-plane credential,
  from the runtime's intent manifest (OVOS-INTENT-4 §10).
  `thalovant_intent_list_build_payload`/`_frame` send `ovos.intent.list` for
  a language (`include_definitions` asks the runtime to attach each row's
  definition); `thalovant_intent_describe_build_payload`/`_frame` send
  `ovos.intent.describe` for one registration. Both carry the request id
  and language in the context the way the ask frame does, so the hub echoes
  them back.
- Add `thalovant_intent_classify`, the reply classifier alongside
  `thalovant_ask_classify`: `ovos.intent.list.response`,
  `ovos.intent.describe.response` and `hive.policy.denied`, correlated by
  `context.request_id`. A reply carrying another request's id is ignored; one
  carrying none is delivered with an empty `request_id` so a describe can be
  matched by the definition's own `skill_id`/`intent_name`/`lang`, as the
  contract asks of a hub that does not echo the id. A bare bus payload (the
  binary frame decoder's output) is accepted as well as the full frame.
- Rows, definitions and sample sentences stream through callbacks into
  caller-owned structs — `thalovant_intent_list_rows`,
  `thalovant_intent_definitions`, `thalovant_intent_samples` — so a manifest
  of any size is walked in bounded memory; no aggregate is built and nothing
  allocates. `method` `template`/`keyword` map to engines
  `THALOVANT_INTENT_ENGINE_PADATIOUS`/`_ADAPT`; a sample flags whether it
  carries a `{slot}`. `thalovant_intent_same_language` compares tags
  case-insensitively with `_`/`-` folded (`fr-fr` is answered as `fr-FR`).
- Recognise `hive.policy.denied` as its own outcome: the event carries
  `denied_type`, `code` (`THALOVANT_POLICY_CODE_ACL_DISALLOWED_TYPE`),
  `reason` and the raw `allowed` list, and the walkers return the new
  `THALOVANT_ERR_POLICY_DENIED`, so a refused query surfaces at once instead
  of waiting out a timeout.
- Add the event-name constants (`THALOVANT_EVENT_INTENT_LIST`,
  `..._LIST_RESPONSE`, `..._DESCRIBE`, `..._DESCRIBE_RESPONSE`,
  `THALOVANT_EVENT_POLICY_DENIED`, and the engines' manifest names
  `THALOVANT_EVENT_ADAPT_MANIFEST[_GET]`/`THALOVANT_EVENT_PADATIOUS_MANIFEST[_GET]`).
  The names-only engine-manifest fallback of the desktop SDKs is not driven
  by this library; the constants let an integrator send it as a plain bus
  frame.
- Add shallow JSON scans to `thalovant_json`: `thalovant_json_scan`,
  `thalovant_json_scan_key` and `thalovant_json_scan_next` read one value at
  a time without a token pool (the tokenizer's string and primitive grammar,
  shared), for payloads larger than `THALOVANT_WIRE_MAX_TOKENS` can hold.
  Walking a container validates its separators — exactly one comma between
  members, none before the closing bracket — so malformed input is refused
  with `THALOVANT_ERR_JSON` instead of being handed to a caller.
- New `config.h` limits: `THALOVANT_LANG_MAX`, `THALOVANT_EVENT_NAME_MAX`,
  `THALOVANT_INTENT_SKILL_ID_MAX`, `THALOVANT_INTENT_NAME_MAX`,
  `THALOVANT_INTENT_METHOD_MAX`, `THALOVANT_INTENT_SESSION_ID_MAX`,
  `THALOVANT_INTENT_SAMPLE_MAX`, `THALOVANT_INTENT_ERROR_MAX`,
  `THALOVANT_POLICY_CODE_MAX`, `THALOVANT_POLICY_REASON_MAX`. A field over
  its limit is refused with `THALOVANT_ERR_NOMEM`, never truncated.

## 0.1.3 - 2026-08-31

- Classify the OVOS `ovos.intent.unmatched` bus event as an ask intent
  failure (`THALOVANT_ASK_INTENT_FAILURE`), matching the sibling SDKs. OVOS
  renamed Mycroft's `complete_intent_failure`; the legacy name is still
  accepted for older runtimes. Fixes an utterance that matches no intent
  waiting out the full ask timeout instead of surfacing the failure (#22).

## 0.1.2 - 2026-08-15

- Automated patch release of the unreleased changes on `main` since v0.1.1.

## Unreleased

- Harden `thalovant_mqtt_topics_derive` topic_prefix validation to match the
  Node/Go SDKs: after the surrounding slashes are trimmed the prefix is also
  whitespace-trimmed, an empty result returns `THALOVANT_ERR_MISSING`, and a
  prefix carrying an MQTT wildcard (`#`/`+`) or a control character returns
  `THALOVANT_ERR_INVALID`.
- Add derived-topic boundary coverage: a max-length prefix derives without
  truncation, and a dedicated reduced-`THALOVANT_TOPIC_MAX` test build
  exercises the `THALOVANT_ERR_NOMEM` guard so a `<prefix>/status` that would
  overflow `THALOVANT_TOPIC_MAX` is rejected rather than silently truncated.

## 0.1.1 - 2026-08-15

- Automated patch release of the unreleased changes on `main` since v0.1.0.

## 0.1.0 - 2026-08-13

Initial release.

- Identity JSON parser (`thalovant_identity`) with the Node/Go SDK field
  aliases and the API `ClientIdentifyResource` shape, including MQTT broker
  credentials.
- MQTT topic derivation (`thalovant_topics`) matching the Node SDK's
  `mqttTopicsForIdentity` byte-for-byte, plus connection endpoint/port
  parsing and client-id derivation.
- Self-contained AES-128-GCM (`thalovant_aes_gcm`) supporting 16-byte
  HiveMind nonces and 12-byte legacy nonces, with constant-time tag
  comparison; validated against NIST vectors and Node-generated
  known-answer vectors.
- SHA-256 (for hashed topic satellite ids), hex, and Base64 codecs.
- HiveMessage wire envelope (`thalovant_wire`): frame serialize/parse with
  explicit nulls, `{ciphertext,tag,nonce}` JSON envelope with hex/Base64
  auto-detect, binary MQTT envelope, binary frame codec, WSS authorization
  builder, and preshared-key handshake/hello helpers.
- Ask helpers (`thalovant_ask`): `recognizer_loop:utterance` frame builders
  with request/session correlation and a reply-frame classifier.
- In-repo JSON tokenizer; no dynamic allocation in core paths; no external
  dependencies.
- Canonical library version: `THALOVANT_VERSION` in
  `include/thalovant/version.h`, mirrored by the root `VERSION` file and
  pinned by the test suite.
- Host-side offline test suite (`make test`) green under gcc and clang with
  `-Wall -Wextra -Werror`.
