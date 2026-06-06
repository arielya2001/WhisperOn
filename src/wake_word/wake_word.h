#pragma once
#include <Arduino.h>
#include <stddef.h>

void wake_word_init();

// Returns true when the wake word is detected in the given audio window.
// STUB: triggered by typing 'w' in Serial Monitor.
// SWAP-IN: replace body with Edge Impulse run_classifier() when model is ready.
bool wake_word_detect(const int16_t* audio_window, size_t num_samples);
