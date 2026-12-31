#pragma once
#include <stdbool.h>
#include <stdint.h>
bool ui_init(void);
void ui_show(uint32_t index, uint32_t count, int battery);
void ui_show_volume(uint8_t volume, int battery, uint32_t index, uint32_t count);
void ui_show_header(uint32_t index, uint32_t count, int battery);
