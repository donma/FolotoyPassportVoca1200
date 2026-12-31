#include "settings_store.h"
#include "input_fsm.h"
#include "nvs.h"
#include "esp_log.h"

typedef struct { uint32_t version, index; } saved_t;
static nvs_handle_t handle;
static bool ready, dirty;
static bool volume_dirty;
static uint8_t volume = 85;
static uint32_t volume_changed_at;
static saved_t saved = { 1, 0 };
static uint32_t changed_at;
static const char *TAG = "settings";
static uint32_t last_now;

bool settings_init(uint32_t count, uint32_t *index) {
    *index = 0;
    if (nvs_open("voca1200", NVS_READWRITE, &handle) != ESP_OK) return false;
    ready = true;
    uint8_t stored_volume;
    if (nvs_get_u8(handle, "volume", &stored_volume) == ESP_OK && volume_valid(stored_volume))
        volume = stored_volume;
    saved_t s; size_t size = sizeof(s);
    if (nvs_get_blob(handle, "progress", &s, &size) == ESP_OK &&
        size == sizeof(s) && s.version == 1 && s.index < count) {
        saved = s; *index = s.index;
    }
    return true;
}
uint8_t settings_volume(void) { return volume; }
void settings_volume_changed(uint8_t next) {
    if (!volume_valid(next) || next == volume) return;
    volume = next; volume_dirty = true; volume_changed_at = last_now;
    settings_poll(last_now, true);
}
void settings_changed(uint32_t index) {
    if (saved.index == index) return;
    saved.index = index; dirty = true; changed_at = last_now;
    settings_poll(last_now, true);
}
void settings_poll(uint32_t now, bool flush) {
    last_now = now;
    if (!ready) return;
    bool save_progress = dirty && (flush || (uint32_t)(now - changed_at) >= 2000);
    bool save_volume = volume_dirty && (flush || (uint32_t)(now - volume_changed_at) >= 2000);
    if (!save_progress && !save_volume) return;
    bool ok = (!save_progress || nvs_set_blob(handle, "progress", &saved, sizeof(saved)) == ESP_OK) &&
              (!save_volume || nvs_set_u8(handle, "volume", volume) == ESP_OK) &&
              nvs_commit(handle) == ESP_OK;
    if (ok) {
        if (save_progress) dirty = false;
        if (save_volume) volume_dirty = false;
    } else {
        ESP_LOGW(TAG, "Settings save failed");
        if (save_progress) changed_at = now;
        if (save_volume) volume_changed_at = now;
    }
}
