/* CW2017 access adapted from FoloToy BSP. See LICENSE-FoloToy.txt.
 * Never replace a cell profile without identifying the installed cell. */
#include "bsp_battery.h"
#include "bsp_i2c.h"
#include "bsp_pins.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

static const char *TAG = "bsp_batt";

static i2c_master_dev_handle_t gauge;
static esp_err_t read_reg(uint8_t reg, uint8_t *out, size_t n) {
    if (!gauge) return ESP_ERR_INVALID_STATE;
    return i2c_master_transmit_receive(gauge, &reg, 1, out, n, 100);
}
static esp_err_t write_config(uint8_t value) {
    uint8_t data[] = { 0x08, value };
    if (!gauge) return ESP_ERR_INVALID_STATE;
    return i2c_master_transmit(gauge, data, sizeof(data), 100);
}
esp_err_t bsp_battery_init(void) {
    esp_err_t err = bsp_i2c_init();
    if (err != ESP_OK) return err;
    i2c_device_config_t config = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = BSP_I2C_CW2017_ADDR, .scl_speed_hz = 100000
    };
    if (!gauge) {
        err = i2c_master_bus_add_device(bsp_i2c_bus(), &config, &gauge);
        if (err != ESP_OK) return err;
    }
    uint8_t value;
    err = read_reg(0x00, &value, 1);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Gauge not responding: %s", esp_err_to_name(err));
        i2c_master_bus_rm_device(gauge); gauge = NULL;
        return err;
    }
    /* Wake a gauge put to sleep by this application. Preserve its profile. */
    err = read_reg(0x08, &value, 1);
    if (err != ESP_OK) return err;
    if (value != 0) {
        err = write_config(0x30);
        if (err == ESP_OK) { vTaskDelay(pdMS_TO_TICKS(20)); err = write_config(0x00); }
        if (err == ESP_OK) vTaskDelay(pdMS_TO_TICKS(20));
    }
    return err;
}
int bsp_battery_soc(void) {
    uint8_t v[2], config;
    return read_reg(0x08, &config, 1) == ESP_OK && config == 0 &&
           read_reg(0x04, v, 2) == ESP_OK && v[0] <= 100 ? v[0] : -1;
}
int bsp_battery_mv(void) {
    uint8_t v[2];
    if (read_reg(0x02, v, 2) != ESP_OK) return -1;
    uint32_t raw = (((uint32_t)v[0] << 8) | v[1]) & 0x3fff;
    return (int)(raw * 3125 / 10000);
}
esp_err_t bsp_battery_diagnostics(bsp_battery_diagnostics_t *out) {
    if (!out) return ESP_ERR_INVALID_ARG;
    uint8_t regs[12];
    esp_err_t err = read_reg(0x00, regs, sizeof(regs));
    if (err != ESP_OK) return err;
    uint32_t raw = (((uint32_t)regs[2] << 8) | regs[3]) & 0x3fff;
    *out = (bsp_battery_diagnostics_t){ .version = regs[0], .config = regs[8],
        .profile_flag = (regs[11] & 0x80) != 0, .soc = regs[4],
        .millivolts = (int)(raw * 3125 / 10000) };
    return ESP_OK;
}
esp_err_t bsp_battery_sleep(void) {
    if (!gauge) return ESP_OK;
    for (unsigned i = 0; i < 2; ++i) {
        uint8_t v = 0;
        if (write_config(0xf0) == ESP_OK) {
            vTaskDelay(pdMS_TO_TICKS(5));
            if (read_reg(0x08, &v, 1) == ESP_OK && v == 0xf0) return ESP_OK;
        }
    }
    return ESP_FAIL;
}
