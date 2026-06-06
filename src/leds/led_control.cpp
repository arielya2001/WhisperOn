#include "led_control.h"
#include "../config.h"

void leds_init() {
    pinMode(LED_WAKE_PIN, OUTPUT);
    pinMode(LED_REC_PIN,  OUTPUT);
    pinMode(LED_OK_PIN,   OUTPUT);
    leds_all_off();
}

void led_on(uint8_t pin) {
    digitalWrite(pin, HIGH);
}

void led_off(uint8_t pin) {
    digitalWrite(pin, LOW);
}

void leds_all_off() {
    digitalWrite(LED_WAKE_PIN, LOW);
    digitalWrite(LED_REC_PIN,  LOW);
    digitalWrite(LED_OK_PIN,   LOW);
}

void leds_blink(uint8_t pin, int times, int period_ms) {
    for (int i = 0; i < times; i++) {
        digitalWrite(pin, HIGH);
        delay(period_ms);
        digitalWrite(pin, LOW);
        delay(period_ms);
    }
}

void leds_blink_all(int times, int period_ms) {
    for (int i = 0; i < times; i++) {
        digitalWrite(LED_WAKE_PIN, HIGH);
        digitalWrite(LED_REC_PIN,  HIGH);
        digitalWrite(LED_OK_PIN,   HIGH);
        delay(period_ms);
        leds_all_off();
        delay(period_ms);
    }
}
