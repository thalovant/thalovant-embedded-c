# FAQ: thalovant-embedded-c

**Can I manage chat apps (Telegram, Discord, Matrix, Mattermost, Twitch bridges) with this SDK?**
No. Chat apps are managed from the console, the Python, Node, Go and Rust SDKs, or the MCP server. `contracts/sdk-parity.json` records the `chat-apps` capability as not applicable here.

**The hub finished my ask and spoke nothing. Is that a timeout error?**
The library returns no error for it, nor for a timeout: it has no ask loop and no deadline. `thalovant_ask_classify()` reports `THALOVANT_ASK_HANDLED` when the hub says the turn is over, as it does for "stop". If your loop saw that and no speech or failure, the hub had nothing to say; if your deadline passed with no speech, no recorded failure and without it, the ask timed out. See [When nothing was said](docs/esp32-mqtt.md#when-nothing-was-said).

**Why does this repository change when the Python SDK adds a feature?**
The Python SDK is the parity reference. Each consumer records the reference digest it has reviewed, and answers every capability, in `contracts/sdk-parity.json`; the reference cannot release until every consumer has.
