#include "power_manager.h"
#include "audio_player.h"
#include "bsp_audio.h"
#include "bsp_battery.h"
#include "bsp_button.h"
#include "bsp_display.h"
#include "bsp_pins.h"
#include "bsp_i2c.h"
#include "settings_store.h"
#include "driver/gpio.h"
#include "esp_sleep.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_system.h"

static const char *TAG = "power";

bool power_dim_and_wait(uint32_t remaining_ms) {
    if (!audio_stop_wait()) return false;
    settings_poll((uint32_t)(esp_timer_get_time()/1000), true);
    if (bsp_audio_sleep() != ESP_OK) {
        ESP_LOGW(TAG, "Codec suspend failed");
        (void)bsp_audio_wake();
        return false;
    }
    bsp_display_backlight(1);
    if (bsp_display_backlight_sleep_mode(true) != ESP_OK) goto restore_audio;
    int level = 0;
    if (bsp_button_prepare_deep_sleep(&level) != ESP_OK) goto restore_light;
    if (level == 0) goto restore_keys;
    gpio_num_t pin = (gpio_num_t)BSP_BTN_GPIO;
    if (gpio_wakeup_enable(pin, GPIO_INTR_LOW_LEVEL) != ESP_OK ||
        esp_sleep_enable_gpio_wakeup() != ESP_OK ||
        (remaining_ms && esp_sleep_enable_timer_wakeup((uint64_t)remaining_ms * 1000) != ESP_OK))
        goto restore_keys;
    if (!remaining_ms) ESP_LOGI(TAG, "Manual sleep: waiting for button wake");
    esp_err_t err = esp_light_sleep_start();
    esp_sleep_wakeup_cause_t cause = esp_sleep_get_wakeup_cause();
    gpio_wakeup_disable(pin);
    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
    if (remaining_ms && err == ESP_OK && cause == ESP_SLEEP_WAKEUP_TIMER && gpio_get_level(pin) != 0) {
        ESP_LOGI(TAG, "180s inactivity: entering deep sleep; no power-cut interface");
        (void)bsp_battery_sleep();
        (void)bsp_audio_prepare_deep_sleep();
        (void)bsp_display_prepare_deep_sleep();
        (void)bsp_i2c_prepare_deep_sleep();
        if (esp_deep_sleep_enable_gpio_wakeup(1ULL << BSP_BTN_GPIO, ESP_GPIO_WAKEUP_GPIO_LOW) == ESP_OK)
            esp_deep_sleep_start();
        ESP_LOGE(TAG, "Deep wake configuration failed; restoring peripherals");
        esp_restart();
    }
restore_keys:
    gpio_wakeup_disable((gpio_num_t)BSP_BTN_GPIO);
    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
    /* The BSP releases ADC and changes GPIO direction before sleep. */
    (void)bsp_display_backlight_sleep_mode(false);
    bsp_display_backlight(70);
    return bsp_audio_wake() == ESP_OK;
restore_light:
    (void)bsp_display_backlight_sleep_mode(false);
restore_audio:
    bsp_display_backlight(70);
    (void)bsp_audio_wake();
    return false;
}
