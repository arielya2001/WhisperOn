#include "i2s_audio.h"
#include "../config.h"
#include <driver/i2s.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/semphr.h>

// ─── Ring Buffer ─────────────────────────────────────────────────────────────

static int16_t        ring_buf[RING_BUF_SAMPLES];
static volatile size_t ring_head = 0;  // write index
static volatile size_t ring_tail = 0;  // read index
static SemaphoreHandle_t ring_mutex;

static void ring_write(int16_t sample) {
    size_t next = (ring_head + 1) % RING_BUF_SAMPLES;
    if (next == ring_tail) return;  // full — drop oldest implicitly by not writing
    ring_buf[ring_head] = sample;
    ring_head = next;
}

static bool ring_read_one(int16_t* out) {
    if (ring_tail == ring_head) return false;
    *out = ring_buf[ring_tail];
    ring_tail = (ring_tail + 1) % RING_BUF_SAMPLES;
    return true;
}

// ─── Capture Task ─────────────────────────────────────────────────────────────

static void audio_capture_task(void* param) {
    static int32_t raw[DMA_BUFFER_LEN];
    while (true) {
        size_t bytes_read = 0;
        i2s_read(I2S_NUM_0, raw, sizeof(raw), &bytes_read, portMAX_DELAY);
        size_t samples = bytes_read / sizeof(int32_t);

        xSemaphoreTake(ring_mutex, portMAX_DELAY);
        for (size_t i = 0; i < samples; i++) {
            // INMP441: 24-bit data in upper bits of 32-bit frame — shift down
            int16_t sample = (int16_t)(raw[i] >> 8);
            ring_write(sample);
        }
        xSemaphoreGive(ring_mutex);
    }
}

// ─── Public API ───────────────────────────────────────────────────────────────

void audio_init() {
    ring_mutex = xSemaphoreCreateMutex();

    i2s_config_t cfg = {
        .mode                 = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX),
        .sample_rate          = SAMPLE_RATE,
        .bits_per_sample      = I2S_BITS_PER_SAMPLE_32BIT,
        .channel_format       = I2S_CHANNEL_FMT_ONLY_LEFT,
        .communication_format = I2S_COMM_FORMAT_STAND_I2S,
        .intr_alloc_flags     = ESP_INTR_FLAG_LEVEL1,
        .dma_buf_count        = DMA_BUFFER_COUNT,
        .dma_buf_len          = DMA_BUFFER_LEN,
        .use_apll             = false,
        .tx_desc_auto_clear   = false,
        .fixed_mclk           = 0
    };

    i2s_pin_config_t pins = {
        .bck_io_num   = I2S_SCK_PIN,
        .ws_io_num    = I2S_WS_PIN,
        .data_out_num = I2S_PIN_NO_CHANGE,
        .data_in_num  = I2S_SD_PIN
    };

    i2s_driver_install(I2S_NUM_0, &cfg, 0, NULL);
    i2s_set_pin(I2S_NUM_0, &pins);
    i2s_zero_dma_buffer(I2S_NUM_0);

    Serial.println("[Audio] I2S initialized");
}

void audio_start_task() {
    xTaskCreatePinnedToCore(
        audio_capture_task,
        "audio_cap",
        4096,
        NULL,
        5,      // priority 5 — highest in our system
        NULL,
        0       // Core 0
    );
    Serial.println("[Audio] Capture task started on Core 0");
}

size_t audio_read(int16_t* dst, size_t num_samples) {
    size_t count = 0;
    xSemaphoreTake(ring_mutex, portMAX_DELAY);
    while (count < num_samples && ring_read_one(&dst[count])) {
        count++;
    }
    xSemaphoreGive(ring_mutex);
    return count;
}

size_t audio_available() {
    xSemaphoreTake(ring_mutex, portMAX_DELAY);
    size_t avail = (ring_head >= ring_tail)
        ? ring_head - ring_tail
        : RING_BUF_SAMPLES - ring_tail + ring_head;
    xSemaphoreGive(ring_mutex);
    return avail;
}
