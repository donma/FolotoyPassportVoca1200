#include "input_fsm.h"
#include "word_store.h"
#include "audio_player.h"
#include "ui_renderer.h"
#include "settings_store.h"
#include "battery_status.h"
#include "power_manager.h"
#include "bsp_button.h"
#include "bsp_battery.h"
#include "bsp_display.h"
#include "bsp_pins.h"
#include "nvs_flash.h"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include <stdlib.h>

typedef struct { bsp_btn_t key; bool down; uint32_t ms; } edge_t;
static QueueHandle_t edges;
static volatile unsigned lost_edges;
static const char *TAG = "voca";
static uint8_t volume;
static bool volume_visible, sleep_requested;
static uint32_t volume_until;
static int battery_percent = -1;
static battery_filter_t battery_filter = { .candidate = -1 };
static uint32_t now_ms(void) { return (uint32_t)(esp_timer_get_time() / 1000); }

static void reset_battery_display(void) {
    battery_percent = -1;
    battery_filter = (battery_filter_t){ .candidate = -1 };
}

static void update_battery_display(void) {
    int measured = bsp_battery_soc();
    if (measured < 0 && bsp_battery_init() == ESP_OK) measured = bsp_battery_soc();
    int stable = battery_filter_sample(&battery_filter, measured);
    if (measured < 0 || measured > 100) battery_percent = -1;
    else if (stable >= 0) battery_percent = stable;
}

static void log_battery(void) {
    bsp_battery_diagnostics_t d;
    esp_err_t err = bsp_battery_diagnostics(&d);
    if (err == ESP_OK)
        ESP_LOGI(TAG, "battery gauge version=0x%02x config=0x%02x profile_flag=%d soc=%d%% voltage=%dmV",
                 d.version, d.config, d.profile_flag, d.soc, d.millivolts);
    else ESP_LOGW(TAG, "Battery gauge read failed: %s", esp_err_to_name(err));
}

static void on_button(bsp_btn_t key, bsp_btn_ev_t event, void *user) {
    if (event != BSP_BTN_PRESS && event != BSP_BTN_RELEASE) return;
    edge_t e = { key, event == BSP_BTN_PRESS, now_ms() };
    if (xQueueSend(edges, &e, 0) != pdTRUE) __atomic_add_fetch(&lost_edges, 1, __ATOMIC_RELAXED);
}

static void act(action_t action, uint32_t *index, uint32_t count, bool sound) {
    if (action == ACTION_NONE) return;
    if (action == ACTION_VOLUME_NEXT) {
        if (sound) audio_cancel();
        volume = volume_next(volume);
        settings_volume_changed(volume);
        if (sound) audio_set_volume(volume);
        ui_show_volume(volume, battery_percent, *index, count);
        volume_visible = true;
        volume_until = now_ms() + 1800;
        ESP_LOGI(TAG, "volume=%u%%", volume);
        return;
    }
    if (action == ACTION_SLEEP) {
        if (sound) audio_cancel();
        sleep_requested = true;
        bsp_display_backlight(1);
        return;
    }
    if (!count) return;
    uint32_t next = *index;
    switch (action) {
    case ACTION_UP: next = word_step(*index, count, -1); break;
    case ACTION_DOWN: next = word_step(*index, count, 1); break;
    case ACTION_RANDOM: next = word_random_other(*index, count, esp_random()); break;
    case ACTION_REPLAY: break;
    default: return;
    }
    word_entry_t w;
    if (!word_get(next, &w)) return;
    if (sound) {
        if (action_plays_audio(action)) audio_play(w.audio_id);
        else audio_cancel();
    }
    if (next != *index) {
        volume_visible = false;
        *index = next;
        settings_changed(next);
        int64_t started = esp_timer_get_time();
        ui_show(next, count, battery_percent);
        ESP_LOGI(TAG, "screen=%lld ms, free=%u, minimum_free=%u", 
                 (long long)((esp_timer_get_time() - started) / 1000),
                 (unsigned)heap_caps_get_free_size(MALLOC_CAP_8BIT),
                 (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_8BIT));
    }
}

static void sleep_and_restore(uint32_t remaining_ms, uint32_t index, uint32_t count,
                              bool *waking, uint32_t *released_since, uint32_t *last) {
    volume_visible = false;
    (void)power_dim_and_wait(remaining_ms);
    bsp_display_backlight(70);
    xQueueReset(edges);
    if (bsp_button_init(on_button, NULL) != ESP_OK) ESP_LOGE(TAG, "Button restore failed");
    *waking = true; *released_since = 0; *last = now_ms();
    reset_battery_display();
    ui_show(index, count, battery_percent);
}

void app_main(void) {
    edges = xQueueCreate(32, sizeof(edge_t));
    if (!edges || !ui_init()) { ESP_LOGE(TAG, "Display or queue initialization failed"); return; }
    bsp_display_backlight(70);
    if (nvs_flash_init() != ESP_OK) ESP_LOGW(TAG, "NVS unavailable; not erasing existing data");
    (void)word_store_init();
    uint32_t count = word_count(), index = 0;
    if (!settings_init(count, &index)) ESP_LOGW(TAG, "Settings unavailable");
    (void)bsp_battery_init();
    reset_battery_display();
    log_battery();
    volume = settings_volume();
    ESP_LOGI(TAG, "restored word=%lu/%lu volume=%u%%", (unsigned long)(count ? index+1 : 0),
             (unsigned long)count, volume);
    bool sound = audio_player_init(volume);
    if (bsp_button_init(on_button, NULL) != ESP_OK) ESP_LOGE(TAG, "Buttons unavailable");
    ui_show(index, count, battery_percent);
    input_fsm_t fsm = {0};
    uint32_t last = now_ms();
    uint32_t next_adc_log = last;
    uint32_t next_battery_check = last + 500;
    uint32_t next_battery_log = last + 15000;
    int last_adc_mv = -1;
    bool waking = false;
    uint32_t released_since = 0;
    for (;;) {
        if (__atomic_exchange_n(&lost_edges, 0, __ATOMIC_RELAXED)) {
            ESP_LOGW(TAG, "Input queue overflow; resynchronizing");
            xQueueReset(edges);
            input_suppress_until_release(&fsm, 0);
            waking = true; released_since = 0;
        }
        edge_t e;
        if (xQueueReceive(edges, &e, pdMS_TO_TICKS(20)) == pdTRUE) {
            ESP_LOGI(TAG, "button key=%d %s", (int)e.key, e.down ? "down" : "up");
            if (!waking) {
                if (e.down) last = e.ms;
                action_t a = input_edge(&fsm, (voca_key_t)e.key, e.down, e.ms);
                if (a != ACTION_NONE) {
                    ESP_LOGI(TAG, "button action=%d", (int)a);
                    last = now_ms(); act(a, &index, count, sound);
                }
            }
        }
        uint32_t now = now_ms();
        /* Capture ladder voltages during initial device acceptance. */
        if (now < 120000 && (int32_t)(now - next_adc_log) >= 0) {
            int mv = bsp_button_read_mv();
            if (mv >= 0 && (last_adc_mv < 0 || abs(mv - last_adc_mv) >= 100)) {
                ESP_LOGI(TAG, "button ADC=%d mV", mv);
                last_adc_mv = mv;
            }
            next_adc_log = now + 100;
        }
        if (waking) {
            int mv = bsp_button_read_mv();
            if (mv >= BSP_BTN_MV_RELEASED_MIN) {
                if (!released_since) released_since = now;
                if ((uint32_t)(now - released_since) >= 180) {
                    xQueueReset(edges);
                    input_suppress_until_release(&fsm, 0);
                    waking = false; released_since = 0; last = now;
                }
            } else released_since = 0;
            continue;
        }
        action_t a = input_tick(&fsm, now);
        if (a != ACTION_NONE) {
            ESP_LOGI(TAG, "button action=%d", (int)a);
            last = now; act(a, &index, count, sound);
        }
        settings_poll(now, false);
        if (volume_visible && (int32_t)(now - volume_until) >= 0) {
            volume_visible = false;
            ui_show_header(index, count, battery_percent);
        }
        if ((int32_t)(now - next_battery_check) >= 0) {
            int previous = battery_percent;
            update_battery_display();
            if (previous != battery_percent) {
                if (volume_visible) ui_show_volume(volume, battery_percent, index, count);
                else ui_show_header(index, count, battery_percent);
            }
            next_battery_check = now + (battery_percent < 0 || battery_filter.consecutive < 2 ? 500 : 5000);
        }
        if ((int32_t)(now - next_battery_log) >= 0) {
            log_battery();
            next_battery_log = now + 15000;
        }
        /* The wake GPIO must be released before entering sleep. */
        if (sleep_requested && !fsm.held) {
            sleep_requested = false;
            sleep_and_restore(0, index, count, &waking, &released_since, &last);
            next_battery_check = now_ms() + 500;
            continue;
        }
        uint32_t idle = now - last;
        if (!fsm.held && idle >= 30000) {
            sleep_and_restore(idle < 180000 ? 180000 - idle : 1, index, count,
                              &waking, &released_since, &last);
            next_battery_check = now_ms() + 500;
        }
    }
}
