#include <Arduino.h>
#include <WiFi.h>
#include "config.h"
#include "leds/led_control.h"
#include "audio/i2s_audio.h"
#include "wake_word/wake_word.h"
#include "cloud/wit_client.h"

// ─── State Machine ───────────────────────────────────────────────────────────

enum AppState {
    STATE_IDLE,
    STATE_WAKE,
    STATE_RECORDING,
    STATE_PROCESSING,
    STATE_ACTION
};

static AppState  state        = STATE_IDLE;
static WitIntent last_intent  = INTENT_NONE;
static size_t    window_pos   = 0;

// ─── Buffers ─────────────────────────────────────────────────────────────────

static int16_t* wake_window   = nullptr;
static int16_t* record_buffer = nullptr;

// ─── Wi-Fi ───────────────────────────────────────────────────────────────────

static void wifi_connect() {
    Serial.printf("[WiFi] Connecting to %s", WIFI_SSID);
    WiFi.begin(WIFI_SSID, WIFI_PASS);

    unsigned long start = millis();
    while (WiFi.status() != WL_CONNECTED) {
        if (millis() - start > WIFI_TIMEOUT_MS) {
            Serial.println("\n[WiFi] Connection failed — continuing without network");
            leds_blink(LED_WAKE_PIN, 3, 150);
            return;
        }
        delay(250);
        Serial.print(".");
    }
    Serial.printf("\n[WiFi] Connected. IP: %s\n", WiFi.localIP().toString().c_str());
}

// ─── Setup ───────────────────────────────────────────────────────────────────

void setup() {
    Serial.begin(115200);
    delay(500);
    Serial.println("\n=== ESP Voice Assistant ===");

    leds_init();
    leds_blink_all(1, 200);  // startup blink — confirms LEDs work

    wake_window   = (int16_t*)malloc(WAKE_WINDOW_SAMPLES * sizeof(int16_t));
    record_buffer = (int16_t*)malloc(RECORD_SAMPLES      * sizeof(int16_t));
    if (!wake_window || !record_buffer) {
        Serial.println("[Main] FATAL: not enough heap for audio buffers");
        while (true) delay(1000);
    }

    wifi_connect();
    audio_init();
    audio_start_task();
    wake_word_init();

    Serial.println("[Main] System ready. Type 'w' in Serial Monitor to trigger.");
    Serial.printf("[Main] Free heap: %u bytes\n", ESP.getFreeHeap());
}

// ─── Loop — State Machine ─────────────────────────────────────────────────────

void loop() {
    switch (state) {

    // ── IDLE: fill 1-second window, check for wake word ──────────────────────
    case STATE_IDLE: {
        size_t got = audio_read(wake_window + window_pos,
                                WAKE_WINDOW_SAMPLES - window_pos);
        window_pos += got;

        if (window_pos >= WAKE_WINDOW_SAMPLES) {
            window_pos = 0;
            if (wake_word_detect(wake_window, WAKE_WINDOW_SAMPLES)) {
                state = STATE_WAKE;
            }
        }
        break;
    }

    // ── WAKE: red LED on, move to recording ──────────────────────────────────
    case STATE_WAKE: {
        Serial.println("[Main] Wake word detected!");
        leds_all_off();
        led_on(LED_WAKE_PIN);   // red
        state = STATE_RECORDING;
        break;
    }

    // ── RECORDING: capture audio into record_buffer ───────────────────────────
    case STATE_RECORDING: {
        led_on(LED_REC_PIN);    // blue
        Serial.printf("[Main] Recording for %d ms...\n", RECORD_MS);

        size_t recorded  = 0;
        unsigned long end = millis() + RECORD_MS;

        while (millis() < end && recorded < RECORD_SAMPLES) {
            recorded += audio_read(record_buffer + recorded,
                                   RECORD_SAMPLES - recorded);
            delay(1);
        }

        Serial.printf("[Main] Captured %u / %u samples\n",
                      (unsigned)recorded, (unsigned)RECORD_SAMPLES);
        state = STATE_PROCESSING;
        break;
    }

    // ── PROCESSING: send audio to Wit.ai ─────────────────────────────────────
    case STATE_PROCESSING: {
        led_on(LED_OK_PIN);     // green
        Serial.println("[Main] Sending to Wit.ai...");
        last_intent = wit_send_audio(record_buffer, RECORD_SAMPLES);
        state = STATE_ACTION;
        break;
    }

    // ── ACTION: execute intent, then return to IDLE ───────────────────────────
    case STATE_ACTION: {
        switch (last_intent) {
            case INTENT_LIGHTS_ON:
                Serial.println("[Action] Lights ON");
                leds_all_off();
                led_on(LED_OK_PIN);
                delay(2000);
                break;

            case INTENT_LIGHTS_OFF:
                Serial.println("[Action] Lights OFF");
                leds_all_off();
                delay(500);
                break;

            case INTENT_STATUS:
                Serial.println("[Action] Status blink");
                leds_all_off();
                leds_blink_all(3, 200);
                break;

            case INTENT_ERROR:
                Serial.println("[Action] Error — check Wi-Fi / Wit.ai token");
                leds_all_off();
                leds_blink(LED_WAKE_PIN, 2, 300);
                break;

            case INTENT_NONE:
            default:
                Serial.println("[Action] No intent recognised");
                break;
        }

        leds_all_off();
        state = STATE_IDLE;
        Serial.println("[Main] Back to IDLE.\n");
        break;
    }
    }
}
