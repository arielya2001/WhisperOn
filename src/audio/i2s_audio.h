#pragma once
#include <Arduino.h>
#include <stddef.h>

void    audio_init();
void    audio_start_task();
size_t  audio_read(int16_t* dst, size_t num_samples);
size_t  audio_available();
