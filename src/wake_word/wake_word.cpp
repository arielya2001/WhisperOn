#include "wake_word.h"
#include "../config.h"

// ─── STUB ─────────────────────────────────────────────────────────────────────
// Type 'w' or 'W' in Serial Monitor to simulate a wake word detection.
//
// When your Edge Impulse model is ready:
//   1. Export as "Arduino library" from Edge Impulse and place in lib/ei_esp32/
//   2. Add  #include <esp32_voice_assistant_inferencing.h>  at the top
//   3. Replace the body of wake_word_detect() with the block below:
//
//   signal_t signal;
//   numpy::signal_from_buffer((float*)audio_window, num_samples, &signal);
//   ei_impulse_result_t result = { 0 };
//   run_classifier(&signal, &result, false);
//   for (size_t i = 0; i < EI_CLASSIFIER_LABEL_COUNT; i++) {
//       if (strcmp(result.classification[i].label, WAKE_WORD_LABEL) == 0) {
//           return result.classification[i].value >= WAKE_THRESHOLD;
//       }
//   }
//   return false;
// ─────────────────────────────────────────────────────────────────────────────

void wake_word_init() {
    Serial.println("[WakeWord] Stub mode — type 'w' in Serial Monitor to trigger");
}

bool wake_word_detect(const int16_t* audio_window, size_t num_samples) {
    if (Serial.available()) {
        char c = Serial.read();
        if (c == 'w' || c == 'W') {
            Serial.println("[WakeWord] Triggered via Serial");
            return true;
        }
    }
    return false;
}
