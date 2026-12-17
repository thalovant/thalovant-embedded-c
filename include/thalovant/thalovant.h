/* Umbrella header for the Thalovant embedded C client library. */
#ifndef THALOVANT_THALOVANT_H
#define THALOVANT_THALOVANT_H


#include "thalovant/noise.h"
#include "thalovant/aes_gcm.h"
#include "thalovant/ask.h"
#include "thalovant/audio_codec.h"
#include "thalovant/request_helpers.h"
#include "thalovant/resend.h"
#include "thalovant/codec.h"
#include "thalovant/config.h"
#include "thalovant/error.h"
#include "thalovant/identity.h"
#include "thalovant/intents.h"
#include "thalovant/json.h"
#include "thalovant/sha256.h"
#include "thalovant/topics.h"
#include "thalovant/version.h"
#include "thalovant/wake_check.h"
#include "thalovant/wire.h"

/* Compatibility alias for the canonical THALOVANT_VERSION define. */
#define THALOVANT_EMBEDDED_C_VERSION THALOVANT_VERSION

#endif /* THALOVANT_THALOVANT_H */
