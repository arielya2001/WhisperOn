# ESP-Voice Assistant — Detailed Requirements Document

## Overview

An ESP32 + INMP441 voice assistant system operating in a hybrid Offline/Online mode:
- **Offline**: Local wake word detection (TinyML) — no network required, no latency
- **Online**: Record audio → send to Cloud AI → detect intent → execute hardware action

Think of it like Alexa: the word "Alexa" is detected locally on the device, and only after that does anything go to the internet.

---

## System Flow

**Always running (even in IDLE):**
The INMP441 operates continuously and sends audio to the ESP32 via I2S/DMA — silence, noise, speech. There is no "off".

---

### Step 0 — IDLE (waiting for the wake word)

```
INMP441 records continuously
    ↓
DMA transfers data to memory (without involving the CPU)
    ↓
TinyML model analyzes a 1-second window
    ↓
Not detected? → discard, take the next second, start over
```

---

### Step 1 — WAKE ("Hey ESP" detected)

```
TinyML model: "That's Hey ESP, 95% confidence!" ← above 75%? proceed
    ↓
Red LED turns ON
    ↓
Move to the next step
```

---

### Step 2 — RECORDING (capturing the request)

```
INMP441 keeps sending audio (it always does)
    ↓
This time — we SAVE the data to memory (don't discard!)
    ↓
2.5 seconds → ~78KB of audio data saved
    ↓
Blue LED turns ON
```

---

### Step 3 — PROCESSING (sending to the cloud)

```
ESP32 sends the 78KB over Wi-Fi to Wit.ai
    ↓
Wit.ai: Speech-to-Text  → "turn on the lights"
        Intent detection → intent: "lights_on", confidence: 98%
    ↓
Returns JSON to the ESP32
    ↓
Green LED turns ON
```

---

### Step 4 — ACTION (execute)

```
ESP32 reads the JSON
    ↓
intent == "lights_on" → turn on green LED
    ↓
Return to Step 0 — IDLE
```

---

### Full diagram

```
[INMP441 running at all times]
         ↓
    ┌────────────┐
    │    IDLE    │ ← TinyML analyzes continuously, discards audio
    └─────┬──────┘
          │ "Hey ESP" detected
    ┌─────▼──────┐
    │    WAKE    │ ← Red LED ON
    └─────┬──────┘
          │
    ┌─────▼──────┐
    │ RECORDING  │ ← Blue LED ON, save 2.5 seconds of audio
    └─────┬──────┘
          │
    ┌─────▼──────┐
    │ PROCESSING │ ← Green LED ON, HTTP POST to Wit.ai
    └─────┬──────┘
          │
    ┌─────▼──────┐
    │   ACTION   │ ← LED reacts to the detected intent
    └─────┬──────┘
          │
          └──────────────────→ back to IDLE
```

> **Key distinction**: The only difference between IDLE and RECORDING is what we do with the audio data — in IDLE we discard it, in RECORDING we save it. The INMP441 itself has no idea which state we are in; it just sends audio unconditionally.

> **TinyML runs locally**: The wake word model runs entirely inside the ESP32 — no internet involved. The internet is only used in Step 3.

---

## 1. Hardware

### Required Components
| Component | Spec | Source |
|-----------|------|--------|
| ESP32 | Dual-core 240MHz, 520KB SRAM, Wi-Fi 802.11 b/g/n | Kit |
| Microphone | INMP441 — I2S MEMS, 24-bit, SNR 61dB, 3.3V | Purchase (~$4) |
| Red LED | State: Wake Word detected | Kit |
| Blue LED | State: Recording | Kit |
| Green LED | State: Processing / Action done | Kit |
| Resistors | 220Ω per LED | Kit |

### Pin Connections — INMP441 → ESP32
| INMP441 Pin | ESP32 Pin | Description |
|-------------|-----------|-------------|
| VDD | 3.3V | Power supply |
| GND | GND | Ground |
| SD (Serial Data) | GPIO 34 | Audio data (input-only GPIO) |
| SCK (Serial Clock) | GPIO 26 | I2S clock |
| WS (Word Select / LRCK) | GPIO 25 | Left/Right channel select |
| L/R | GND | Select left channel (0 = Left) |

### Pin Connections — LEDs → ESP32
| LED | GPIO | State meaning |
|-----|------|---------------|
| Red | GPIO 2 | Wake Word detected |
| Blue | GPIO 4 | Recording in progress |
| Green | GPIO 5 | Processing / action executed |

### LED State Summary
| System State | Red | Blue | Green |
|-------------|-----|------|-------|
| IDLE | OFF | OFF | OFF |
| WAKE | ON | OFF | OFF |
| RECORDING | ON | ON | OFF |
| PROCESSING | ON | ON | ON |
| ACTION done | OFF | OFF | ON (brief) |
| Wi-Fi error | fast blink | OFF | OFF |

---

## 2. Software Architecture

### System State Machine
```
IDLE → [Wake Word detected] → WAKE → [Red LED ON]
     → RECORDING → [Blue LED ON, 2.5s]
     → PROCESSING → [HTTP POST to Wit.ai, Green LED ON]
     → ACTION → [execute intent]
     → IDLE
```

### Software Stack
```
┌─────────────────────────────────────┐
│         Application Layer           │  ← State Machine, LED Control, Actions
├─────────────────────────────────────┤
│         Cloud API Layer             │  ← HTTP POST, JSON Parse, Wit.ai
├─────────────────────────────────────┤
│         TinyML Layer                │  ← Wake Word Model (Edge Impulse)
├─────────────────────────────────────┤
│         Audio Pipeline              │  ← I2S + DMA → Ring Buffer
└─────────────────────────────────────┘
```

---

## 3. Audio Pipeline — I2S + DMA

### What is I2S?
I2S (Inter-IC Sound) is a hardware protocol designed specifically for streaming digital audio. The INMP441 outputs audio samples continuously over I2S — the ESP32 reads them using DMA so the CPU is not blocked.

### What is DMA?
DMA (Direct Memory Access) is a hardware feature that transfers data from a peripheral (the microphone) directly into RAM, without the CPU doing anything. This frees the CPU to run Wi-Fi, TinyML, and LED control simultaneously.

### I2S Configuration
```c
#define SAMPLE_RATE       16000   // 16kHz — minimum for voice recognition
#define BITS_PER_SAMPLE   32      // INMP441 sends 24-bit inside a 32-bit frame
#define CHANNEL_FORMAT    MONO    // Left channel only (L/R pin tied to GND)
#define DMA_BUFFER_COUNT  8       // Number of buffers in the DMA chain
#define DMA_BUFFER_LEN    512     // Samples per buffer (512 × 32-bit = 2KB)
#define I2S_PORT          I2S_NUM_0
```

### Audio Read Flow
1. `i2s_driver_install()` — initialize I2S with DMA
2. `i2s_set_pin()` — assign pins (SCK, WS, SD)
3. Background loop (`xTaskCreatePinnedToCore` on Core 0):
   - `i2s_read()` → fill DMA buffer
   - Convert 32-bit to 16-bit (shift right 8 bits — INMP441 packs 24-bit audio in the upper bits of a 32-bit frame)
   - Write to shared Ring Buffer
4. Core 1 reads from Ring Buffer for TinyML inference and recording

### FreeRTOS Task Layout
| Task | Core | Priority | Role |
|------|------|----------|------|
| `audio_capture_task` | Core 0 | 5 (highest) | I2S DMA read loop |
| `wake_word_task` | Core 1 | 4 | Run TinyML classifier |
| `app_task` | Core 1 | 3 | State machine, HTTP, LEDs |

> Running I2S on Core 0 and Wi-Fi/HTTP on Core 1 prevents audio buffer overflow during network operations.

---

## 4. Wake Word Detection — TinyML

### What is TinyML?
A machine learning model that has been compressed small enough to run on a microcontroller. It lives in the ESP32's Flash (~50KB) and runs on the ESP32's CPU — no internet, no cloud, no latency.

### Model Details
- **Training tool**: [Edge Impulse](https://edgeimpulse.com) — free web platform
- **Wake word**: `"Hey ESP"` (easily changeable)
- **Model type**: 1D CNN trained on MFCC audio features
- **Target footprint**: < 50KB Flash, < 10KB RAM

### What are MFCCs?
MFCC (Mel-Frequency Cepstral Coefficients) are a compact mathematical representation of audio. Instead of sending raw sound samples to the model, we extract 13 numbers per time frame that capture the "shape" of the sound — this is what makes the model small and fast.

### Signal Processing Parameters
```
Window size:     1000ms  (1 second of audio per inference)
Window stride:   500ms   (slide the window every 500ms)
MFCC features:   13 coefficients
FFT length:      256
```

### Detection Threshold
```c
#define WAKE_WORD_THRESHOLD   0.75f   // >= 75% confidence required to trigger
#define WAKE_WORD_LABEL       "hey-esp"
```

### Code Integration
```
Edge Impulse → export "Arduino library" → place in lib/ei_esp32/
→ call: run_classifier(&signal, &result, false)
→ check: result.classification[WAKE_WORD_IDX].value >= WAKE_WORD_THRESHOLD
```

---

## 5. Recording Buffer

### Configuration
```c
#define RECORD_DURATION_MS    2500
#define RECORD_SAMPLE_RATE    16000
#define RECORD_BYTES          (RECORD_DURATION_MS * RECORD_SAMPLE_RATE * 2 / 1000)
// = 80,000 bytes ≈ 78KB
```

### Recording Flow
1. Wake Word detected → transition to RECORDING
2. Blue LED ON
3. Pull `RECORD_BYTES` from the Ring Buffer into `record_buffer[]`
4. Buffer full → transition to PROCESSING

### Memory Note
| ESP32 variant | PSRAM | Max recording |
|--------------|-------|---------------|
| WROVER | 4MB | 2.5 seconds (full) |
| WROOM | None | ~1.25 seconds (limited to ~40KB DRAM) |

Check at runtime: `ESP.getPsramSize()` — if 0, reduce `RECORD_DURATION_MS`.

---

## 6. Cloud API — Wit.ai

### What is Wit.ai?
A free NLP (Natural Language Processing) service by Meta. It receives raw audio, converts it to text (Speech-to-Text), and then determines the user's **intent** — what they actually want to do.

### HTTP Request
```
POST https://api.wit.ai/speech?v=20230215
Headers:
  Authorization: Bearer <WIT_AI_TOKEN>
  Content-Type: audio/raw;encoding=signed-integer;bits=16;rate=16000;endian=little
Body: raw PCM bytes (record_buffer) — no WAV header needed
```

### Expected JSON Response
```json
{
  "text": "turn on the lights",
  "intents": [
    { "name": "lights_on", "confidence": 0.98 }
  ],
  "entities": {}
}
```

### Parsing with ArduinoJson
```c
DynamicJsonDocument doc(1024);
deserializeJson(doc, http_response);
const char* intent = doc["intents"][0]["name"];
float confidence   = doc["intents"][0]["confidence"];
```

### Hardware Actions by Intent
| Intent | Action |
|--------|--------|
| `lights_on` | `digitalWrite(LED_OK_PIN, HIGH)` |
| `lights_off` | `digitalWrite(LED_OK_PIN, LOW)` |
| `status` | Blink all LEDs once |

> Easy to extend — each new intent is one additional `case` in a switch statement.

---

## 7. Wi-Fi and SSL

### Connection
```c
WiFi.begin(WIFI_SSID, WIFI_PASS);
// 10-second timeout — on failure: fast-blink red LED
```

### HTTPS
```c
WiFiClientSecure client;
client.setInsecure();   // Dev mode — skips CA certificate validation
// Production: client.setCACert(wit_ai_root_cert);
HTTPClient http;
http.begin(client, WIT_AI_URL);
http.addHeader("Authorization", "Bearer " + String(WIT_AI_TOKEN));
http.addHeader("Content-Type", "audio/raw;encoding=signed-integer;bits=16;rate=16000;endian=little");
int httpCode = http.POST(record_buffer, RECORD_BYTES);
```

---

## 8. PlatformIO Project Structure

```
EspProject/
├── platformio.ini
├── src/
│   ├── main.cpp              ← setup(), loop(), state machine
│   ├── config.h              ← all constants (pins, tokens, thresholds)
│   ├── audio/
│   │   ├── i2s_audio.cpp     ← I2S init, DMA capture task, ring buffer
│   │   └── i2s_audio.h
│   ├── wake_word/
│   │   ├── wake_word.cpp     ← Edge Impulse classifier wrapper
│   │   └── wake_word.h
│   ├── cloud/
│   │   ├── wit_client.cpp    ← HTTP POST, JSON parse, intent return
│   │   └── wit_client.h
│   └── leds/
│       ├── led_control.cpp   ← LED on/off/blink per state
│       └── led_control.h
├── lib/
│   └── ei_esp32/             ← Edge Impulse exported Arduino library
└── REQUIREMENTS.md
```

### platformio.ini
```ini
[env:esp32dev]
platform = espressif32
board = esp32dev
framework = arduino
monitor_speed = 115200
board_build.partitions = huge_app.csv
lib_deps =
    bblanchon/ArduinoJson @ ^6.21.3
build_flags =
    -DCORE_DEBUG_LEVEL=0
    -DBOARD_HAS_PSRAM
```

> Remove `-DBOARD_HAS_PSRAM` if your ESP32 is WROOM (no PSRAM).

---

## 9. config.h — Central Constants

```c
// Wi-Fi
#define WIFI_SSID           "YOUR_SSID"
#define WIFI_PASS           "YOUR_PASSWORD"

// Wit.ai
#define WIT_AI_TOKEN        "YOUR_TOKEN"
#define WIT_AI_URL          "https://api.wit.ai/speech?v=20230215"

// I2S Pins (INMP441)
#define I2S_SCK_PIN         26   // Serial Clock
#define I2S_WS_PIN          25   // Word Select (LRCK)
#define I2S_SD_PIN          34   // Serial Data (input only)

// LED Pins
#define LED_WAKE_PIN        2    // Red  — wake word detected
#define LED_REC_PIN         4    // Blue — recording
#define LED_OK_PIN          5    // Green — processing / action

// Audio
#define SAMPLE_RATE         16000
#define RECORD_MS           2500
#define DMA_BUFFER_COUNT    8
#define DMA_BUFFER_LEN      512

// Wake Word
#define WAKE_THRESHOLD      0.75f
```

---

## 10. Error Handling

| Error | Indicator | Recovery |
|-------|-----------|----------|
| Wi-Fi connection failed | Red LED fast blink (3×) | Retry after 5s |
| HTTP POST failed | Red LED slow blink (2×) | Return to IDLE |
| JSON parse error | All LEDs blink once | Return to IDLE |
| No intent returned | Green LED off, return to IDLE | — |
| Low confidence (< 75%) | No action | Return to IDLE silently |

---

## 11. Recommended Development Milestones

| Step | Goal | How to verify |
|------|------|---------------|
| 1 | I2S audio capture working | Print RMS level to Serial Monitor — should change when you speak |
| 2 | LED State Machine | Trigger state transitions manually via Serial commands |
| 3 | Wi-Fi connection + HTTP POST | Send a hardcoded audio file, check JSON response in Serial |
| 4 | JSON parsing + LED action | Green LED reacts to `lights_on` intent from API |
| 5 | Edge Impulse model training | Record 50+ samples, train, export, check accuracy on Serial |
| 6 | Full integration | Say "Hey ESP" → record → cloud → LED action end-to-end |

---

## 12. Libraries and Dependencies

| Library | Version | Purpose |
|---------|---------|---------|
| ArduinoJson | ^6.21 | Parse JSON response from Wit.ai |
| Edge Impulse ESP32 lib | latest | Wake word classifier (exported from Edge Impulse) |
| ESP32 Arduino Core | ^2.0 | I2S, DMA, WiFi, HTTPClient — all built-in |

---

## 13. Known Limitations and Notes

- **PSRAM**: Check your board — `WROVER` has PSRAM, `WROOM` does not. Affects max recording length.
- **SSL**: `setInsecure()` skips certificate validation — acceptable for development, not for production.
- **Wit.ai latency**: Expect 500ms–2s round-trip depending on network and audio length.
- **Wake word training**: Minimum ~50 samples per class (wake word + noise/silence) recommended in Edge Impulse for reliable detection.
- **Core affinity**: Always pin the I2S capture task to Core 0. Wi-Fi stack runs on Core 0 internally, but DMA operations are independent — keeping them on the same core avoids cross-core cache conflicts.
- **32-bit to 16-bit conversion**: The INMP441 outputs 24-bit audio in the upper 24 bits of a 32-bit I2S frame. Shift right by 8 bits to extract the sample, then cast to `int16_t` before storing or sending.
