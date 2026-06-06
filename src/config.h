#pragma once

// ─── Wi-Fi ───────────────────────────────────────────────────────────────────
#define WIFI_SSID           "yaacobibezeq"
#define WIFI_PASS           "10203040"
#define WIFI_TIMEOUT_MS     10000

// ─── Wit.ai ───────────────────────────────────────────────────────────────────
// Create a free account at https://wit.ai, create an app, copy the Server Access Token
#define WIT_AI_TOKEN        "TXBSOPNUFKCV2OLMUDRZUNIXHQOLZUDN"
#define WIT_AI_URL          "https://api.wit.ai/speech?v=20230215"

// ─── I2S Pins (INMP441) ───────────────────────────────────────────────────────
#define I2S_SCK_PIN         26   // Serial Clock
#define I2S_WS_PIN          25   // Word Select (LRCK)
#define I2S_SD_PIN          34   // Serial Data — input-only GPIO, no pull-up needed

// ─── LED Pins ─────────────────────────────────────────────────────────────────
#define LED_WAKE_PIN        2    // Red   — wake word detected
#define LED_REC_PIN         4    // Blue  — recording in progress
#define LED_OK_PIN          5    // Green — processing / action done

// ─── Audio ────────────────────────────────────────────────────────────────────
#define SAMPLE_RATE         16000
#define DMA_BUFFER_COUNT    8
#define DMA_BUFFER_LEN      512  // samples per DMA buffer

// Ring buffer: holds ~0.5s of audio (enough for TinyML window + slack)
#define RING_BUF_SAMPLES    (DMA_BUFFER_COUNT * DMA_BUFFER_LEN * 2)

// Recording: WROOM has no PSRAM — capped at ~40KB in DRAM (~1.25 seconds)
#define RECORD_MS           1250
#define RECORD_SAMPLES      (RECORD_MS * SAMPLE_RATE / 1000)  // 20,000 samples
#define RECORD_BYTES        (RECORD_SAMPLES * 2)              // 40,000 bytes

// ─── Wake Word ────────────────────────────────────────────────────────────────
#define WAKE_THRESHOLD      0.75f
#define WAKE_WINDOW_MS      1000
#define WAKE_WINDOW_SAMPLES (WAKE_WINDOW_MS * SAMPLE_RATE / 1000)  // 16,000 samples
