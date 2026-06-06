#pragma once
#include <Arduino.h>
#include <stddef.h>

enum WitIntent {
    INTENT_NONE = 0,
    INTENT_LIGHTS_ON,
    INTENT_LIGHTS_OFF,
    INTENT_STATUS,
    INTENT_ERROR
};

// Send raw PCM audio to Wit.ai and return the detected intent.
// buf: array of int16_t samples, num_samples: number of samples (not bytes)
WitIntent wit_send_audio(const int16_t* buf, size_t num_samples);
