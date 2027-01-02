# Maintenance Report

## 2027-01-02: 0.17.0, no address without TLS

Why: the other SDKs refuse `ws://` to another machine and MQTT without TLS. This library builds the same addresses, with the access key in them, and left the refusal to each device.

Changed: `thalovant_wire_ws_url()` (`src/wire.c`), `thalovant_mqtt_endpoint()` and the new `thalovant_host_is_loopback()` (`src/topics.c`), `THALOVANT_ERR_CLEARTEXT`, the opt-in `thalovant_wire_ws_url_allow_cleartext()`. Tests in `tests/test_wire.c` and `tests/test_topics.c`; the fuzzer calls both address functions. It replaces the advice added to `docs/linux-websocket.md` the day before.

Verification: the pull request's CI (gcc, clang, 32-bit, sanitizers, fuzzer). Nothing was built on the author's machine.

Transparency Report: AI model Claude Opus 5.6 (Claude Code). Actions: wrote the code, tests and documentation, at the owner's request. Oversight: reviewed through the pull request.

## 2027-01-02: a release waits for an approval

Why: in the other SDKs the registry step asks the owner first. Here the tag itself is the release, so any merge that touches the library published a version with nobody asked.

Changed: `.github/workflows/auto-release.yml`, job `release`, runs in the environment `release` (created the same day: approval by the owner, branch `main` only). The tests of that job run after the approval.

Not run: the next release is the first test.

Transparency Report: AI model Claude Opus 5.6 (Claude Code). Actions: changed the workflow, created the environment and wrote this entry, at the owner's request. Oversight: reviewed through the pull request.

## 2027-01-01: the Python reference that refuses `ws://` to another machine

Why: thalovant-python-sdk#144 no longer sends the access key over an unencrypted link, and its release waits until every SDK has recorded that reference (`9204bba5f275`).

Changed: `contracts/sdk-parity.json`; `docs/linux-websocket.md` says when the caller must refuse to dial.

Not changed: any C file. The library opens no connection, so `thalovant_wire_ws_url` still builds a `ws://` URL when asked.

Verification: the parity checker passes against that reference. No code changed, so nothing was built.

Transparency Report: AI model Claude Opus 5.6 (Claude Code). Actions: read the code for the same gap and wrote these notes, at the owner's request. Oversight: reviewed through the pull request.

## 2027-01-01: the version commit is pushed by an app; main takes pull requests only

Why: since 2027-01-01 every default branch of the organisation refuses a direct push (rule "pull request required", after the intruder's pushes of 2026-12-31). Auto Release pushed its version commit to `main` with the workflow token, so every release would have stopped at that push.

Changed: `.github/workflows/auto-release.yml`, job `plan`. The commit is made as before and pushed with a GitHub App token (`actions/create-github-app-token`, pinned to a commit). The app's client id and key are the variable `VERSION_COMMIT_APP_CLIENT_ID` and the secret `VERSION_COMMIT_APP_PRIVATE_KEY` of the new environment `release-commit`, which hands them to runs on `main` only. The token is made only when there is a commit to push and is limited to this repository. The commit message ends with `[skip ci]`: an app's push starts workflows, the workflow token's did not, and the `release` job already tests that commit. The checkout no longer keeps the workflow token.

Not changed: what is released and when.

Verification: the workflow parses and its plan script compiles (checked on a cluster pod). Not run: Actions is off in this repository since 2026-12-31, and the environment has no key yet. The first release after both is the real test.

Transparency Report: AI model Claude Fable 5.2 (Claude Code). Actions: rewrote the push, wrote this entry. Oversight: the owner's decision of 2027-01-01 on who pushes the version commit; pull request review.

## 2026-12-27: 0.16.0, reading a transcript

Why: `docs/noise-v3.md` explained how to send audio to be transcribed, and each device then wrote its own reader for the answer.

Changed: `include/thalovant/transcript.h`, `src/transcript.c` and `tests/test_transcript.c` (new), `src/bus_message.c` and `src/bus_message.h` (new, internal: a bus message's type and data without tokens), the fuzz target and a corpus file, `docs/noise-v3.md`, `docs/esp32-voice.md`, `FAQ.md`, `QUICK_FACTS.md`, `AUDIT.md`, `CHANGELOG.md`, the version files.

Verification: `make test CC=gcc` and `make test CC=clang`, 22323 checks, 0 failures each, plus 3 in the topics overflow binary; the same with `-fsanitize=address,undefined`; `make fuzz` for 60 s. No file bound in `contracts/sdk-parity.json` changed: `include/thalovant/thalovant.h` is one, so the new header is not in it. Not run on a device or against a live hub.

Transparency Report: AI model Claude Opus 5.6 (Claude Code). Actions: design, implementation, tests and these notes. Oversight: task set by the owner; no person reviewed the code.

## 2026-12-27: 0.15.0, the volume by voice

Why: every device with a speaker has to answer the same volume messages, and the library had nothing for them.

Changed: `include/thalovant/volume.h`, `src/volume.c` and `tests/test_volume.c` (new), `src/bus_message.c` and `src/bus_message.h` (new, internal: a bus message's type and data without tokens), `src/decimal.c` and `src/decimal.h` (new, internal: `decimal_of()` moved out of `src/wake_check.c`, unchanged), the fuzz target and a corpus file, `docs/esp32-voice.md`, `FAQ.md`, `QUICK_FACTS.md`, `AUDIT.md`, `CHANGELOG.md`, the version files.

Verification: `make test CC=gcc` and `make test CC=clang`, 22083 checks, 0 failures each, plus 3 in the topics overflow binary; the same with `-fsanitize=address,undefined`; `make fuzz` for 60 s. No file bound in `contracts/sdk-parity.json` changed: `include/thalovant/thalovant.h` is one, so the new header is not in it. Not run on a device or against a live hub.

Transparency Report: AI model Claude Opus 5.6 (Claude Code). Actions: design, implementation, tests and these notes. Oversight: task set by the owner; no person reviewed the code.

## 2026-12-27: 0.14.0, the hub's verdict on the device's key

Why: the guide showed a sample state machine for this, each device copied it, and the sample was wrong in one case.

Changed: `include/thalovant/key_verdict.h`, `src/key_verdict.c` and `tests/test_key_verdict.c` (new), the fuzz target, `docs/noise-v3.md` (the close codes, the sample now calls the library), `docs/linux-websocket.md`, `docs/esp32-voice.md`, `FAQ.md`, `QUICK_FACTS.md`, `AUDIT.md` (what the hub's code does with each close code), `CHANGELOG.md`, the version files.

Verification: `make test CC=gcc` and `make test CC=clang`, 21418 checks, 0 failures each, plus 3 in the topics overflow binary; the same with `-fsanitize=address,undefined`; `make fuzz` for 60 s. No file bound in `contracts/sdk-parity.json` changed: `include/thalovant/thalovant.h` is one, so the new header is not in it. Not run on a device or against a live hub.

Transparency Report: AI model Claude Opus 5.6 (Claude Code). Actions: read the hub's code, design, implementation, tests and these notes. Oversight: task set by the owner; no person reviewed the code.

## 2026-12-26: 0.13.0, the rest of the wake check

Why: a device that uses the wake check still had to read parts of the hub's two messages itself: the model's name, the exact score, the hub's times, and the header of a question sent before its verdict.

Changed: `include/thalovant/wake_check.h` and `src/wake_check.c` (`model`, `score_millionths`, `hub_ms`, `score_ms`, `thalovant_wake_question_header()`; the id is read before the answer), `include/thalovant/json.h` and `src/json.c` (`thalovant_json_mentions()`), `include/thalovant/resend.h` and `src/resend.c` (`thalovant_resend_words_lost()`), their tests, the fuzz target and two corpus files, `docs/esp32-voice.md`, `FAQ.md`, `QUICK_FACTS.md`, `AUDIT.md`, `CHANGELOG.md`, the version files.

Verification: `make test CC=gcc` and `make test CC=clang`, 20072 checks, 0 failures each, plus 3 in the topics overflow binary; the same with `-fsanitize=address,undefined`; `make fuzz` for 60 s. No file bound in `contracts/sdk-parity.json` changed. Not run on a device or against a live hub.

After the automated review of the pull request (five findings kept, one declined): a word or model name with a NUL inside is refused (`whole_text()` in `src/wake_check.c`); the score's exponent stays exact against a long mantissa (`decimal_of()`: 1 and a thousand zeros with `e-10000` is 0, it read as 1); the comments and the FAQ say that `thalovant_json_mentions()` compares raw bytes, so any JSON escape hides a text, and that the announcement and the verdict each need their own filter. 20089 checks, 0 failures with gcc and clang.

Transparency Report: AI models Claude Opus 5.6 and Claude Fable 5.2 (Claude Code). Actions: design, implementation, tests, the review's fixes and these notes. Oversight: task set by the owner; CI and an automated review on the PR; no person reviewed the code before merge.

## 2026-12-26: Python reference `ebc9e9832711` replaces `526244e701c4`, no change here

Changed: `contracts/sdk-parity.json`. The reviews of thalovant-python-sdk #139 changed its session code before the release, so `526244e701c4` never shipped and its line is replaced. The changes are about a kept session (a sleep while connecting, the wait for an old link to close, a failed reply during a question). This library keeps no session: the caller owns the socket and the loop, so there is still nothing to port.

Verification: `python3 scripts/check-sdk-parity.py --workspace .. --consumer thalovant-embedded-c`, run in the Python branch at 43f1f4c with the SDK checkouts beside it.

Transparency Report: AI model Claude Opus 5.6 (Claude Code). Actions: replaced the digest, ran the check, wrote this entry. Oversight: task set by the owner; CI; no line-by-line human review.

## 2026-12-26: Python reference `526244e701c4` recorded, no change here

Changed: `contracts/sdk-parity.json`. The reference's sessions now replace their link after a sleep or a change of network (thalovant-python-sdk `docs/follow-the-computer-porting.md`). This library keeps no session: the caller owns the socket and the loop, so there is nothing to port.

Verification: the parity check against the Python branch.

Transparency Report: AI model Claude Opus 5.6 (Claude Code). Actions: compared the rule with this repository, the record and this entry. Oversight: task set by the owner; CI; no line-by-line human review.

## 2026-12-25: 0.12.4, a blank port of any length

Changed: `src/json.c` (`skip_leading_space`, used by `thalovant_json_as_int`), `tests/test_identity.c`, `CHANGELOG.md`, `QUICK_FACTS.md`, the version files. Why: the automated review of #59 pointed out that a string port of 32 spaces was refused, though 0.12.3 says a blank port hides no other.

Verification: `make test CC=gcc` and `make test CC=clang`, 19898 checks, 0 failures each, plus 3 in the topics overflow binary. The new cases are 31 and 32 spaces, 32 spaces with the escapes `\t \n \r \f \u0020`, 32 spaces before a number, and two that must still be refused. A number followed by more than about 27 spaces is still refused. Not run on a device or against a live hub.

Transparency Report: AI model Claude Opus 5.6 (Claude Code). Actions: implementation, tests and these notes. Oversight: task set by the owner; CI on the PR; no line-by-line human review before merge.

## 2026-12-25: 0.12.3, the automated review comments still open on merged pull requests

Eight threads were left open on #46, #47, #49, #50, #54, #55 and #56. Each was checked against `main` (77b3568).

Changed: `FAQ.md` and the `identity` reason in `contracts/sdk-parity.json` (a user name or token without a password is userinfo too, #50), `docs/noise-v3.md` (the compressed bit is counted from the start-bit byte: a versioned frame is `0c 01 90 00`, with no `09` in it, #49), `tests/test_wake_check.c` (the three check headers captured from the hub's encoder, `hivemind_bus_client` 1.2.3a1 with bitstring 4.4.0, #54), `AUDIT.md`, `CHANGELOG.md`, `QUICK_FACTS.md`, the version files. Ported from thalovant-python-sdk #135: the port is the first spelling that is not blank (`thalovant_identity_parse()` in `src/identity.c`, `include/thalovant/identity.h`, `test_a_blank_port_hides_no_other` in `tests/test_identity.c`). Its other changes do not apply: there is no question queue, no session and no URL redaction here. The contract records its digest `6b71813d4c50`.

Not changed: the length check on a waiting notice's request id is already in #56 (`src/ask.c`, `tests/test_ask.c`); the two notes on #46 were fixed by #49; the digest question on #55 is over, since Python's main has moved past both digests; a reference fixture for the regional fields cannot be captured (AUDIT, Open).

Verification: `make test CC=gcc` and `make test CC=clang`, 19888 checks, 0 failures each, plus 3 in the topics overflow binary; four port checks fail with the old `src/identity.c`; one byte changed in the captured PCM16 header makes the header test fail. `check-sdk-parity.py --consumer thalovant-embedded-c` prints verified. Not run on a device or against a live hub.

Transparency Report: AI model Claude Opus 5.6 (Claude Code). Actions: judged each thread in the code, captured the headers, edited the test and the docs. Oversight: task set by the owner; CI on the PR; no line-by-line human review before merge.

## 2026-12-24: 0.12.2, the guides say when the hub has accepted the device

Why: the Python SDK reported a send as done on a connection the hub was refusing (thalovant-python-sdk #134). This library sends nothing itself, but its guides led a caller to write the same bug.

Changed: `docs/noise-v3.md` (step 6 and a new section), `docs/linux-websocket.md`, `docs/esp32-voice.md`, a comment in `include/thalovant/noise.h`, `FAQ.md`, `QUICK_FACTS.md`, `AUDIT.md`, `CHANGELOG.md`, the version files, and `contracts/sdk-parity.json` (Python reference `afabee10879a`).

Verification: `make test CC=gcc` and `make test CC=clang`, 19862 checks, 0 failures each, plus 3 in the topics overflow binary. The guide's state machine compiled with `-std=c99 -Wall -Wextra -Werror -pedantic` on both compilers and gave the documented verdict for closes 1000, 1005, 1006, 1008 and 1011, for a KK handshake, for a frame from the hub, for a timer before the handshake has ended, and across a clock wrap. Not run on a device or against a live hub.

Transparency Report: AI model Claude Opus 5.6 (Claude Code). Actions: read the library for any send path, wrote the guides and these notes. Oversight: task set by the owner; CI on the PR; no line-by-line human review before merge.

## 2026-12-17: records Python reference 3518b4993cd9

Changed: `contracts/sdk-parity.json` only. In the Python SDK a connection attempt no longer holds the session's lock (thalovant-python-sdk #131). This library has no session: the caller owns the connection and every dial, so there is nothing to change here.

Verification: `check-sdk-parity.py --workspace` with all eight consumers; CI.

Transparency Report: AI model Claude Sonnet 5.5 (Claude Code). Actions: read the reference change and this SDK's session, appended the digest, this entry. Oversight: task set by the owner; CI; no line-by-line human review.

## 2026-12-17: 0.12.0, resend, wake-check and upload-codec helpers

Why: a device built on this library had to rewrite what the Thalovant Mini's firmware already does: retry a question across a dropped link without running it twice, ask the hub to confirm a wake word, and compress an upload on weak Wi-Fi.

Changed: `resend.h`/`resend.c`, `wake_check.h`/`wake_check.c`, `audio_codec.h`/`audio_codec.c` with tests; `contracts/sdk-parity.json` records Python reference `74308d18b1bf` (thalovant-python-sdk #130: `ask` waits for a dropped link; `session` stays not applicable here, and `resend.h` gives callers the same rule).

Verification: `make test CC=gcc` and `make test CC=clang`, 19850 checks, 0 failures each. `tests/test_resend.c` cuts a modelled link before the first byte, mid-question and for longer than the window. `tests/fixtures/wake-codec-vectors.h` was produced by running the hub's `decode()` on these encoders' output. Not run on a device or against a live hub.

Transparency Report: AI model Claude Sonnet 5.5 (Claude Code). Actions: implementation, tests, vectors and these notes, after reading the firmware and the hub's wake-check code. Oversight: task delegated by the owner; CI on the PR; no line-by-line human review before merge.

## 2026-12-15: records Python reference 1d789d9a59ea

Changed: `contracts/sdk-parity.json` only. Python now also reads `defaultPort` (thalovant-python-sdk #129); this SDK already defaults to 5679 and reads every spelling, so its behavior is unchanged.

Verification: `check-sdk-parity.py --release` over all eight consumers.

Transparency Report: AI model Claude Sonnet 5.5 (Claude Code). Actions: read the port default and aliases in this SDK, appended the digest. Oversight: decision confirmed by the owner; PR review and CI.

## 2026-12-15: records Python reference 1e106dbdbdbb

Changed: `contracts/sdk-parity.json` only (reference digest appended). The Python SDK now removes the password from `https:user:pw@host` (thalovant-python-sdk #128); this SDK has no URL credential redaction (`src/identity.c` only checks the `mqtts://` prefix), so its behavior is unchanged.

Verification: `check-sdk-parity.py --consumer thalovant-embedded-c` verifies against the Python branch of #128.

Transparency Report: AI model Claude Sonnet 5.5 (Claude Code). Actions: appended the digest after reading the Python change. Oversight: PR review and CI.


## 2026-12-15 - Records Python reference 2638e2de626f

thalovant-python-sdk#127 fixed `repr(ThalovantIdentity)` printing `user:password@` from `default_master` and `_redact_credentials` missing `https:/user:pw@host` and `https:\\user:pw@host`. Re-reviewed here: not applicable: plain structs, no repr or printing of identity material. No code changed; `contracts/sdk-parity.json` records the new reference digest so Python's release gate can pass.

Verification: `check-sdk-parity.py --workspace . --release` over all eight local consumers: "SDK parity reference and all consumers acceptance records verified". Tests of this SDK were not run for this change (no code touched).

Transparency Report: AI model Claude Sonnet 5.5 (Claude Code). Actions: read this SDK's identity printing and URL redaction, recorded the digest. Oversight: none yet; PR review pending, not merged by the agent.

## 2026-12-14: acknowledge the Python reference 1c4d9d53a07d (0.14.2, #124, #126; no SDK impact)

**Why:** thalovant-python-sdk main (4c1bf61) moved its reference digest, and the 0.14.2 release, the infra `contracts` check and an API deploy wait for every consumer to acknowledge it. Python's `scripts/check-sdk-parity.py --consumer thalovant-embedded-c` printed "one reference behind; re-review and record 1c4d9d53a07d".

**What changed** (`contracts/sdk-parity.json` and docs, no code):
- `reference_digests` gains `1c4d9d53a07d...`.
- Reviewed the six items of Python's `docs/0.14.2-porting.md` against `src/` and `include/`; all six are not applicable here: (1) `detail` from `message`, (2) record `fields` and the re-vendored `api-error-vectors.json`, (4) no transport cause: `api-errors`, no HTTP client or error body; (3) intercom `input`/`ctx`: `intercom`; (5) native sign-in port: `browser-login`; (6) `as_dict` redaction: `identity`, only `thalovant_identity_parse()` exists. The four reasons now say so. `api-error-vectors.json` is not vendored, as for every not-applicable capability.
- `QUICK_FACTS.md`, `FAQ.md`, `CHANGELOG.md` (Unreleased), `AUDIT.md` updated. No version bump and no release, per `AGENTS.md` ("no SDK impact").

**Verification:** `python3 -I scripts/check-sdk-parity.py --reference <python main 4c1bf61> --workspace <dir holding this branch> --consumer thalovant-embedded-c` prints "verified". `make test -j4 CC=gcc`: 19688 checks, 0 failures; topics overflow 3 checks, 0 failures.

### Transparency Report

- **AI Model:** Claude Sonnet 5.5 (Claude Code).
- **Actions Taken:** recomputed the reference digest from Python main, read the porting note and `src/identity.c` / `include/thalovant/identity.h` to confirm the six items do not apply, edited the parity file and the five docs, ran the parity check and `make test`.
- **Oversight:** requested by the owner's chief of staff as a coordinated parity rollout; reviewed in the pull request, not merged by the agent.

## 2026-12-14: CodeRabbit threads left open on #46 and #47 (docs only)

A sweep of the CodeRabbit comments on this week's pull requests (2026-12-07 to 2026-12-14).

**What changed** (`docs/noise-v3.md`, no code):
- The compression-bit offsets ("second byte of an unversioned frame, third of a versioned one") are counted from the `09` byte (correction of 2026-12-25: from the byte that holds the start bit; a versioned frame starts with `0c` and has no `09`). `thalovant_wire_binary_payload_parse()` (`src/wire_binary_payload.c`) skips zero bits before the start bit, so leading zero bytes move both offsets; the text now says so and still points to `metadata_compressed` ([#46 thread](https://github.com/thalovant/thalovant-embedded-c/pull/46#discussion_r4858418079)).
- The chunked-audio example now ends with what to do when `thalovant_noise_encrypt()` fails: `fail()` in `src/noise.c` wipes the session and sets `failed`, so every later encrypt is refused and the hub may hold the first chunks of a message. Report it, close the transport, handshake again ([#46 thread](https://github.com/thalovant/thalovant-embedded-c/pull/46#discussion_r4858418092)).

**Not changed:**
- [#47 thread](https://github.com/thalovant/thalovant-embedded-c/pull/47#discussion_r4904286961) (reference-SDK fixtures for the regional frame): no reference SDK sends a region. `regional_hints()` in `tests/test_request_helpers.c` already compares the whole payload byte for byte, with and without hints, and the NULL-region case.
- [#48 outside-diff finding](https://github.com/thalovant/thalovant-embedded-c/pull/48#pullrequestreview-6321245563) (escaped raw NUL): already fixed in 0.11.0 (`string_end()` in `src/json.c`, `test_json_count` in `tests/test_json.c`).

**Verification:** `make test CC=gcc`, see the pull request. The edited example is documentation and is not compiled.

### Transparency Report

- **AI Model:** Claude Opus 5.5 (Claude Code).
- **Actions Taken:** read each open CodeRabbit thread against `main`, checked the parser and `fail()` in the source, and wrote the two doc corrections and this entry.
- **Oversight:** requested by the owner as a sweep of last week's CodeRabbit comments; review in the pull request, not merged by the agent.

## 2026-12-13: hub frames larger than 256 tokens (0.11.0)

**Why:** on the owner's Thalovant Mini, a weather question ended with no answer: "first sentence -1, first sound -1" about 0.45 s after the words came back. Reproduced off the device:
- Thalovant Weather 0.7.3 (the hub's version) answered the board's own frame.
- Its `ovos.utterance.speak`, which carries the forecast card (12 hours, 5 days), is 401 tokens (6.4 KB). `thalovant_ask_classify()` parsed it into a 256-token stack array and returned `THALOVANT_ERR_NOMEM`, and the firmware dropped it.
- The `ovos.utterance.handled` after it (123 tokens) closed the turn.

**What changed:**
- `thalovant_ask_use_tokens()` and `thalovant_ask_token_cap()` (`include/thalovant/ask.h`, `src/ask.c`): the event functions parse into a caller's pool when one is set, else into the old stack array (`THALOVANT_ASK_STACK_TOKENS`, default 256). Builders are not affected.
- `thalovant_json_count()` (`src/json.c`): the tokenizer runs without storing tokens, to size a pool or to log what a frame needed.

**Parity:** `contracts/sdk-parity.json` evidence hashes were refreshed for the changed files. The capabilities that cite them do not change: no reference SDK has a token limit.

**Verification:**
- `make test` (gcc) and `make test CC=clang`: 19688 checks, 0 failures.
- CodeRabbit found that the string validator took a backslash followed by a raw NUL for an escape (`strchr()` matches the terminator). Older than this release, and reachable through the new `thalovant_json_count()` too. Fixed in `string_end()` (`src/json.c`); the new checks in `test_json_count` failed before the fix (2 failures) and pass after.
- CodeQL flagged the first version of the new test (snprintf lengths added without a bound check, `tests/test_ask.c`); it now appends through `frame_append()`, which stops at the buffer's end and fails the test.
- New tests:
  - `test_classify_with_token_pool` (`tests/test_ask.c`): a 40-hour card is `ERR_NOMEM` on the stack, read with a pool, `ERR_NOMEM` with a pool one token short, read again with an exact pool, and back on the stack after `NULL`. `event_skill_id` is read through the pool.
  - `test_json_count` (`tests/test_json.c`).

### Transparency Report

- **AI Model:** Claude Opus 5.5 (Claude Code).
- **Actions Taken:** reproduced the silent turn off the device, wrote the pool, the counter, the tests, the version bump and these notes.
- **Oversight:** asked for by the coordinating session after the owner's report; review in the pull request.

## 2026-12-13: a device's units and clock in the ask (0.10.0)

**What changed:** `thalovant_ask_region` and two builders, `thalovant_ask_build_payload_with_region()` and `thalovant_ask_build_frame_with_region()` (`include/thalovant/ask.h`, `src/ask.c`), put `system_unit`, `temperature_unit`, `time_format` and `date_format` at the top of an ask's context. The Thalovant Mini (thalovant-esp32) sends what its owner chose in the dashboard (thalovant-api `GET /v1/clients/{id}/region`). A separate struct, not new fields in `thalovant_ask_hints`: positional initializers of the hints struct (this repository's own tests have them) would otherwise fail `-Wextra -Werror` with missing-field-initializers. The `*_with_hints` builders now call the new ones with a NULL region; their output is unchanged, which `regional_hints()` in `tests/test_request_helpers.c` checks byte for byte.

**Parity:** `contracts/sdk-parity.json` evidence hashes for `include/thalovant/ask.h`, `src/ask.c` and `tests/test_request_helpers.c` were refreshed after review: the two capabilities that cite them (session conversation, not applicable; refusals) do not change. `check-sdk-parity.py --consumer thalovant-embedded-c` passes.

**Verification:** `make test` (gcc): 19658 checks, 0 failures; the same with clang under AddressSanitizer and UBSan; `make vectors-strict` matches. The 32-bit build was not run here (no multilib on this machine); CI runs it.

### Transparency Report

- **AI Model:** Claude Opus 5.5 (Claude Code).
- **Actions Taken:** wrote the struct, the builders, the tests, the version bump and these notes.
- **Oversight:** asked for by the coordinating session for the owner (the Mini's units and clock); review in the pull request.

## 2026-12-08: canonical JSON and BINARY audio messages (0.9.0)

**What changed:** two helpers a new ESP32 firmware carried as private copies (`thalovant-esp32/main/frames.c`) now live here, rewritten for this library's rules: caller-provided buffers and tokens, no static state, reentrant.

| Addition | Files | Tests |
| --- | --- | --- |
| `thalovant_json_canonicalize()` | `include/thalovant/json.h`, `src/json_canonical.c` | `tests/test_json_canonical.c` |
| `thalovant_wire_binary_payload_header()`, `thalovant_wire_binary_payload_parse()`, `THALOVANT_HM_BIN_*` | `include/thalovant/wire.h`, `src/wire_binary_payload.c` | `tests/test_binary_payload.c` |
| `binary-frames.json` vendored from thalovant-python-sdk v0.13.0 | `tests/fixtures/binary-frames.json`, `tools/generate-binary-frames-vectors.mjs`, `tests/binary_frames_vectors.h` | checked by `make vectors` |
| HELLO, offer and all four prologues in the Noise fixture header | `tools/noise-fixture-header.py`, `tests/fixtures/noise-node.h` | prologue test |

Docs: `docs/noise-v3.md` (step 3, and a new section on binary messages over Noise and push-to-talk). Version 0.9.0 in every place `AGENTS.md` lists. `src/wire.c` and every other file `contracts/sdk-parity.json` hashes are unchanged; only the `binary` reason text there was updated.

**Why:** step 3 of `docs/noise-v3.md` told callers to canonicalize but the library offered nothing, and sending audio needed a header no function wrote.

**Findings:**
- The firmware's private copy allowed metadata up to 2047 bytes. The WIRE-1 length field is 8 bits: `hivemind_bus_client` 1.3.1a1 raises `MetadataTooLarge` above 255, and longer metadata would overwrite the compressed bit and the type code. The library caps it at 255.
- `thalovant_wire_encode_binary()` writes frames current hubs refuse for `bin` and unknown types. Recorded in `AUDIT.md`, not changed here.

**Verification:**
- `make test CC=gcc` and `make test CC=clang`: 19644 checks, 0 failures each (18386 on `main` before), plus the 3 topic-overflow checks; warning-free under `-std=c99 -pedantic -Wall -Wextra -Werror`.
- The whole suite under clang ASan and UBSan: 0 failures.
- `make fuzz FUZZ_SECONDS=90`, with the harness extended to both new functions (canonical output is a fixed point; header round trip): 3.16 million runs, no crash.
- Canonicalizer against CPython `json.dumps(sort_keys=True, separators=(',',':'), ensure_ascii=False)`: 6000 random documents (astral characters, controls, `\u2028`, big integers, escaped and literal input), 0 differences.
- An unversioned frame with zlib-compressed metadata, written by `hivemind_bus_client` 1.3.1a1 `get_bitstring(compressed=True)` and read back by its `decode_bitstring()` (second byte `0x93`), is in `tests/test_binary_payload.c`: the parser reports it compressed, writes no metadata text, and returns type 4 and the clip.
- Header encoder against `hivemind_bus_client` 1.3.1a1 `decode_bitstring()` (bitstring 4.4.0): 4 metadata shapes x types 0-6 decode as BINARY with the right type, metadata and payload. The two given vectors (`09 80 04`, the `{"lang":"fr-fr"}` header) match `get_bitstring()` byte for byte.
- The `docs/noise-v3.md` snippets compile; the chunking loop, run with a recording stub for `thalovant_noise_encrypt`, reassembles to the original clip for 0 to 200000 bytes of PCM, with markers 1, or 3 (4...) 5.
- `check-sdk-parity.py --workspace <checkouts> --consumer thalovant-embedded-c` against thalovant-python-sdk `main` (e023b3a): verified.

**Not verified:** the exact `hivemind_bus_client` version on production hubs (hivemind-core 5.3.10a1 allows `>=1.1.0a1,<2`); zero-length metadata decodes as `{}` only from 1.2.0a1, so the docs say to send `{}`. No push-to-talk round trip against a live hub.

**Review (2026-12-09):** CodeRabbit's one finding holds: the CHANGELOG and `docs/noise-v3.md` put the compressed flag (`0x10`) in the second byte, which is true of an unversioned frame only; a versioned frame's 8-bit version comes first, so it is in the third (`src/wire_binary_payload.c`, `thalovant_wire_binary_payload_parse`). Both now say so and point to `metadata_compressed`. No code changed: `test_reference_frames` already parses the versioned compressed vectors.

### Transparency Report

- **AI Model:** Claude Opus 5.5 (claude-opus-5-5), as a Claude Code agent.
- **Actions Taken:** wrote the two helpers, their tests, the vector generator and the doc sections; extended the fuzz harness and the Noise fixture generator; bumped the version; verified the hub behaviour with the downloaded `hivemind_bus_client`, `hivemind-core` and `hivemind-audio-binary-protocol` packages; wrote this entry and the AUDIT, SUGGESTIONS, QUICK_FACTS and FAQ updates.
- **Oversight:** none yet; the pull request is left for human review and CI.

## 2026-11-12: Python reference digests acknowledged on the intercom branch

`contracts/sdk-parity.json` lists three reference digests that thalovant-python-sdk `feature/intercom-v1` (PR 114) published while it moved (this library recorded the `intercom` capability as `not-applicable` when the second of the Python revisions below was current, so it holds three of the five). Each is the digest of the `reference` object of that repository's `contracts/sdk-parity.json` (`scripts/check-sdk-parity.py`, `digest(reference)`), and each was reviewed by reading the Python diff of the `intercom` capability for impact on this library, then confirmed with `check-sdk-parity.py --workspace <checkouts> --consumer thalovant-embedded-c`. Embedded C is a caller-buffer wire library without a control-plane HTTP client, so the capability stays `not-applicable` (the reason is in the file) and every acknowledgement is a review, not a port:

| Digest | Python commit | What moved in the Python reference | Review here |
|---|---|---|---|
| `a82b669bc2cb` | `375b822` | amendment 2: `cancel_announcement`, safe ids, the announce timeout, key replay docs | read; none; no file here changed |
| `69badc4fb072` | `577cb4b` | the final API: `intercom:urgent`, speaker `kind`, `can_play`, `policy_synced`, typed problem codes, one text rule | read; none; no file here changed |
| `a0722fec2c54` | `cc33f67` | review round 2: a requests-style session read off the event loop, the urgent-scope code before the generic scope refusal, nested problem members, docs aligned with the API | read; none; no file here changed |

No source, test or version file changed, so no release is made from this change.

Transparency Report: AI model Claude Sonnet 5.5; actions: added the digest `a0722fec2c54` to `contracts/sdk-parity.json` and recorded the revision and review of every added digest in this report; oversight: none yet, review pending.

## 2026-11-03 — Chat apps parity acknowledgment

**What changed:** `contracts/sdk-parity.json` records the Python reference digest `1e56099da5db` (thalovant-python-sdk#108) and answers its new `chat-apps` capability as not applicable, with the reason the reference gives:

> Embedded C is a caller-buffer wire library without a control-plane HTTP client; the caller owns every request it would make.

No source, test or version file changes, so `auto-release.yml` publishes nothing.

**Why:** the reference's release gate refuses to publish while any consumer has not answered a capability. Chat apps (the `/v1/bridges` owner routes) ship in the Python, Node, Go and Rust SDKs and the MCP server.

**Verification:** `check-sdk-parity.py --workspace <checkouts> --consumer thalovant-embedded-c` verifies this acceptance against the reference branch, and against `main` (where the new digest is only a candidate). The language suite runs in hosted CI on this PR.

### Transparency Report

- **AI Model:** Claude Opus 5.5 (claude-opus-5-5), as a Claude Code agent.
- **Actions Taken:** added the digest and the `chat-apps` entry; wrote this entry and the quick facts, FAQ and suggestions files.
- **Oversight:** hosted CI and the CodeRabbit review gate the merge; the platform owner's coordinating agent merges.

## 2026-11-03 — CodeRabbit follow-ups (#24, #26)

Two review threads left unresolved on merged pull requests still applied to `main` (8167740). Both are in the test harness; the library itself is unchanged.

| Old PR | Finding | Change |
| --- | --- | --- |
| #26 | The refusal-vector generator passed every number through `JSON.parse`/`JSON.stringify`, so a frame carried a double's spelling rather than the shared file's. | `tools/generate-refusal-vectors.mjs` keeps each number's lexeme from `tests/fixtures/refusal-vectors.json`. The case "a number no policy could have meant is not a count" now sends `"used":1e+20`, as the shared vectors do, instead of `100000000000000000000`; `tests/refusal_vectors.h` is regenerated. |
| #24 | `tests/test_ask.c` held the first-seen skill ids in a fixed `seen[8]`, and read `v->skills[count]` after a failed `CHECK(count < v->count)`. | `seen` takes the generated `skills[]` width, and the loop stops at the first id past `v->count`. |

Verification:

- `make test` (gcc) and `make test CC=clang CFLAGS="-O1 -g -fsanitize=address,undefined ..."`: 18364 checks, 0 failures; `make vectors-strict` passes.
- Reverting the generator makes `node tools/generate-refusal-vectors.mjs --check` fail ("out of date with the shared vectors"). Reverting it and regenerating the header makes `make test` fail at the new `test_the_frames_spell_numbers_as_the_shared_file_does` in `tests/test_refusal.c` (`"used":1e+20` is missing from the frame). That check was added at CodeRabbit's suggestion on #36, together with checking the generator's marker guard against the decoded fixture values rather than the raw text.
- With a temporary vector naming nine skills, the old `tests/test_ask.c` fails (`count == 8, expected 9`) and the new one passes. With a temporary vector whose frames name one skill more than it expects, the old test reads past `skills[]` (AddressSanitizer: global-buffer-overflow) and the new one reports the failed check and stops. Neither temporary vector is committed.
- `check-sdk-parity.py --consumer thalovant-embedded-c` verifies after refreshing the three evidence hashes in `contracts/sdk-parity.json`.

## Transparency Report

- **AI Model**: Claude Opus 5.5.
- **Actions Taken**: Verified each unresolved CodeRabbit thread against current `main`; rewrote the number handling in `tools/generate-refusal-vectors.mjs`; regenerated `tests/refusal_vectors.h`; changed the skill-id loop in `tests/test_ask.c`; refreshed parity evidence hashes; ran the suites above, including the revert and mutation checks.
- **Oversight**: Changes go through pull-request CI (gcc, clang, sanitizer, fuzz, 32-bit, parity). No human reviewed this change before the pull request was opened.

**Managed hub recovery.** Keep the deadline and correlation cases in tests/test_ask.c alongside the shared vectors.
