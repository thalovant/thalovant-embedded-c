# A voice device on an ESP32: what bites

Traps found while building the Thalovant Mini (an ESP32-S3 with ESP-IDF, `esp_websocket_client` and this library) and
what the firmware does about each. Each one looks like a slow hub or a bad network from the outside and is neither.

The numbers were measured on that board, at home, in December 2026. They are a starting point for yours.

## A reply's audio freezes for 10 to 30 s in the middle of a sentence

**Symptom.** A spoken answer stops part-way through a WebSocket message, nothing is readable on the socket, and it
resumes 9 to 29 s later. Short answers are fine; about every second long one is not.

**Cause.** With a large TCP window, lwIP keeps the packets that arrive behind a lost one, and by default each of them
stays in one of the Wi-Fi driver's receive buffers. They hold all the buffers, so the retransmission of the lost packet
cannot land until lwIP's out-of-order queue times out.

**Fix**, in `sdkconfig.defaults`:

```
CONFIG_LWIP_L2_TO_L3_COPY=y
CONFIG_LWIP_TCP_SACK_OUT=y
```

The first copies a received packet out of the driver's buffer at once; the second has the server resend only what was
lost. The firmware runs them with `CONFIG_LWIP_TCP_WND_DEFAULT=32768` and `CONFIG_LWIP_TCP_RECVMBOX_SIZE=32`. They were
measured together, not each alone: after both, 17 turns had no gap over 0.62 s.

`sdkconfig.defaults` is only read when there is no `sdkconfig`. A build directory that already has one needs both lines
there too, or nothing changes. Check the generated file, or assert it in CI.

## A send hangs instead of failing

**Symptom.** An answer takes 20 s to start. The log shows single `esp_websocket_client_send_bin()` calls of 2 to 15 s
while the question's audio was going up.

**Cause.** On a weak uplink the socket's send buffer fills and the send waits for room. The connection is not closed,
so no disconnect event comes.

**Fix.**

- Give every send a timeout, and a shorter one to a question's audio. The firmware waits 10 s for a frame in general
  and 6 s for a piece of a question's audio: a piece that has not left in 6 s is on a dead uplink.
- When a send fails or times out, drop the connection. On a Noise session the cipher state has advanced for a frame the
  hub may never read, so the session cannot be used for another one.
- Then decide whether the question goes again with `thalovant/resend.h`. Audio sent to be transcribed
  (`THALOVANT_HM_BIN_STT_AUDIO_TRANSCRIBE`) may be sent again once: the hub only answers with words. An utterance, or
  `THALOVANT_HM_BIN_STT_AUDIO_HANDLE` audio, of which any byte may have left may not: the hub would run it twice.
- Words that have not come back when their connection is gone will never come. Send the recording again on the new
  connection, once, within a few seconds; keep it in PSRAM until the words are back.

## "Sent", and the hub never got it

**Symptom.** The device says the question or the event went out. The hub has no trace of it. The connection drops a
moment later, and again after every reconnect.

**Cause.** The hub refused the device's key, usually because the key was erased or replaced since the device was paired.
It can only do that after the last handshake message, which the device writes, so the refusal is a close that arrives
after the first frames have gone out.

**Fix.** After an XX handshake, wait for the hub's verdict before reporting anything as sent or showing "connected". The
rule is in [noise-v3.md](noise-v3.md#the-last-message-you-write-is-not-acceptance), and `thalovant/key_verdict.h` keeps
the verdict. When `thalovant_key_refused_after()` says true, ask for the device to be paired again, and retry a minute
apart. Take the message away when a connection is accepted, not when the function says false: a connection lost before
the hub's verdict says false too.

## The device joins the far access point, and stays there

**Symptom.** Hung sends and dropped questions on some boots and not others, in a house with a mesh. On the Mini it was
7 boots out of 12.

**Cause.** Two defaults. The station joins the first access point it hears with the right name, not the strongest; and
when the first handshake with an access point fails (a mesh refuses it on purpose, to steer clients), the driver moves
straight on to another one and never comes back.

**Fix**, in the `wifi_config_t` of the station:

```c
cfg.sta.scan_method = WIFI_ALL_CHANNEL_SCAN;
cfg.sta.sort_method = WIFI_CONNECT_AP_BY_SIGNAL;
cfg.sta.failure_retry_cnt = 3;
```

`failure_retry_cnt` only applies with `WIFI_ALL_CHANNEL_SCAN`. A boot that has to retry takes a few seconds longer
(9 s instead of 5). After the change the Mini came up on the near access point 10 boots out of 12. It also looks, while
idle, for an access point of the same network that is 8 dB stronger and moves to it, which covers the other two.

## The wake word is confirmed, and the question waits for it

**Symptom.** With the hub confirming the wake word, every question starts later by the time the check takes.

**Fix.** Do these in order; each works without the next.

- Compress the check. A hub that lists `adpcm` takes a quarter of the bytes (`thalovant/audio_codec.h`).
- Open the turn at once when the device's own model is as sure as it would need to be without a hub.
- When the hub says `after_check`, start sending the question while the verdict is awaited, with the header of
  `thalovant_wake_question_header()`. The hub drops it unless the check was the word. If the device keeps the turn on
  its own, without the hub's yes, send the question again as an ordinary one.
- Log `hub_ms` and `score_ms` of each verdict next to your own times. They tell a slow hub from a slow network.

`thalovant_wake_wait_sent()` starts the clock for the hub's answer. Writing the last byte to the socket does not mean
that the hub has it: on a weak uplink it can wait in the send buffer for a second. A WebSocket ping sent after the last
piece, and its pong, is the better moment to call it.

## "Set the volume to 40" changes nothing

**Symptom.** The person asks for another volume. The hub answers that it cannot tell the level, or says a new one that
the device does not take.

**Cause.** The volume is the device's own. The hub's volume skill asks the device for it and sends it what to do, as bus
messages; a device that does not answer them has no volume by voice.

**Fix.** Read them with `thalovant/volume.h`:

- `thalovant_volume_parse()` says what is asked: the level, a new level, louder, softer, mute, unmute, toggle.
- Answer `THALOVANT_VOLUME_GET` with a bus message of type `THALOVANT_VOLUME_ANSWER_TYPE`, with the data of
  `thalovant_volume_answer()` and the session the device asks with, at once: the person is waiting.
- Do them in the order they came, on one task: after "mute" the skill may ask for the level again.
- The lowest level that can still be heard, and the step when none is named (`percent` is -1), are the device's.

## See also

- [noise-v3.md](noise-v3.md): the session, the handshake and sending audio.
- `include/thalovant/key_verdict.h`: whether the hub took the device's key, and when to say that it did not.
- `include/thalovant/resend.h`: when a question may be resent.
- `include/thalovant/volume.h`: the volume by voice.
- `include/thalovant/transcript.h`: the words the hub heard.
- `include/thalovant/json.h`: `thalovant_json_mentions()`, to parse only the frames that matter.
- `include/thalovant/wake_check.h`: having the hub confirm the wake word, and how long to wait for it.
- `include/thalovant/audio_codec.h`: compressing an upload for a weak uplink.
