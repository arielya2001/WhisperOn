#pragma once
#include <Arduino.h>

void leds_init();
void led_on(uint8_t pin);
void led_off(uint8_t pin);
void leds_all_off();
void leds_blink(uint8_t pin, int times, int period_ms);
void leds_blink_all(int times, int period_ms);
