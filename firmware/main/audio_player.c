#include "audio_player.h"
#include "word_store.h"
#include "bsp_audio.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/event_groups.h"
#include "opus.h"
#include <stdlib.h>
#include <string.h>

static const char *TAG = "audio";
static QueueHandle_t requests;
static EventGroupHandle_t state;
static volatile uint32_t generation;
static OpusDecoder *decoder;
static opus_int16 pcm[640];
static const int16_t silence[256] = {0};
static uint8_t input[1275];
#define IDLE_BIT 1u
typedef struct { uint32_t id, gen; int64_t started_us; } request_t;

static bool current(uint32_t gen) {
    return __atomic_load_n(&generation, __ATOMIC_ACQUIRE) == gen;
}

/* Leading and trailing pauses are generated here to save flash space. */
static bool pause_audio(uint32_t gen, unsigned rate, unsigned ms) {
    unsigned samples = rate * ms / 1000;
    while (samples && current(gen)) {
        unsigned n = samples < 256 ? samples : 256;
        if (bsp_audio_write(silence, n * sizeof(silence[0])) != ESP_OK) return false;
        samples -= n;
    }
    return samples == 0;
}

static void play(request_t r) {
    const asset_pack_t *p = audio_pack();
    asset_entry_t e;
    if (!decoder || !asset_find(p, r.id, &e) || e.format != 2 ||
        !asset_check(p, e.offset, e.length, e.crc)) {
        ESP_LOGW(TAG, "Missing or corrupt audio %lu", (unsigned long)r.id);
        return;
    }
    uint8_t header[12];
    if (e.length < sizeof(header) || !asset_read(p, e.offset, header, sizeof(header)) ||
        memcmp(header, "OPR1", 4) != 0 || opus_decoder_ctl(decoder, OPUS_RESET_STATE) != OPUS_OK) return;
    uint32_t remaining = (uint32_t)header[4] | (uint32_t)header[5] << 8 |
                         (uint32_t)header[6] << 16 | (uint32_t)header[7] << 24;
    unsigned skip = header[8] | (unsigned)header[9] << 8;
    unsigned packets = header[10] | (unsigned)header[11] << 8;
    uint32_t pos = sizeof(header);
    const int rate = 16000;
    bool started = false;
    if (bsp_audio_set_format(rate, 16, 1) != ESP_OK) return;
    while (packets-- && remaining && current(r.gen)) {
        uint8_t size_bytes[2];
        if (pos > e.length || e.length - pos < 2 ||
            !asset_read(p, e.offset + pos, size_bytes, 2)) break;
        pos += 2;
        unsigned size = size_bytes[0] | (unsigned)size_bytes[1] << 8;
        if (!size || size > sizeof(input) || size > e.length - pos ||
            !asset_read(p, e.offset + pos, input, size)) break;
        pos += size;
        int samples = opus_decode(decoder, input, size, pcm, 640, 0);
        if (samples < 0) { ESP_LOGE(TAG, "Opus decode failed: %d", samples); break; }
        unsigned offset = skip < (unsigned)samples ? skip : (unsigned)samples;
        skip -= offset;
        unsigned n = (unsigned)samples - offset;
        if (n > remaining) n = remaining;
        if (!n) continue;
        if (!started && !pause_audio(r.gen, rate, 250)) break;
        if (!current(r.gen) || bsp_audio_write(pcm + offset, n * sizeof(pcm[0])) != ESP_OK) break;
        remaining -= n;
        if (!started) {
            ESP_LOGI(TAG, "audio_start=%lld ms", (long long)((esp_timer_get_time() - r.started_us) / 1000));
            started = true;
        }
        taskYIELD();
    }
    if (started && current(r.gen)) (void)pause_audio(r.gen, rate, 400);
}

static void worker(void *unused) {
    request_t r;
    for (;;) {
        if (xQueueReceive(requests, &r, portMAX_DELAY) != pdTRUE) continue;
        xEventGroupClearBits(state, IDLE_BIT);
        if (r.id && current(r.gen)) play(r);
        xEventGroupSetBits(state, IDLE_BIT);
    }
}

void audio_set_volume(uint8_t volume) {
    bsp_audio_set_volume(volume);
}

bool audio_player_init(uint8_t volume) {
    if (bsp_audio_init() != ESP_OK) return false;
    int error;
    decoder = opus_decoder_create(16000, 1, &error);
    if (!decoder || error != OPUS_OK) {
        ESP_LOGE(TAG, "Opus initialization failed: %d", error);
        return false;
    }
    audio_set_volume(volume);
    requests = xQueueCreate(1, sizeof(request_t));
    state = xEventGroupCreate();
    if (!requests || !state) return false;
    xEventGroupSetBits(state, IDLE_BIT);
    return xTaskCreate(worker, "voca_audio", 20480, NULL, 6, NULL) == pdPASS;
}

void audio_play(uint32_t id) {
    if (!requests || !state) return;
    request_t r = { id, __atomic_add_fetch(&generation, 1, __ATOMIC_ACQ_REL), esp_timer_get_time() };
    xEventGroupClearBits(state, IDLE_BIT);
    xQueueOverwrite(requests, &r);
}

void audio_cancel(void) {
    audio_play(0);
}

bool audio_stop_wait(void) {
    if (!requests || !state) return true;
    audio_cancel();
    return (xEventGroupWaitBits(state, IDLE_BIT, pdFALSE, pdTRUE, pdMS_TO_TICKS(1500)) & IDLE_BIT) != 0;
}
