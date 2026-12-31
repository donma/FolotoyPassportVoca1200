#pragma once
#include <stdbool.h>
#include <stdint.h>
bool settings_init(uint32_t count, uint32_t *index);
uint8_t settings_volume(void);
void settings_volume_changed(uint8_t volume);
void settings_changed(uint32_t index);
void settings_poll(uint32_t now, bool flush);
