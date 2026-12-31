#pragma once
#include <stdbool.h>
#include <stdint.h>
bool audio_player_init(uint8_t volume);
void audio_set_volume(uint8_t volume);
void audio_play(uint32_t id);
void audio_cancel(void);
bool audio_stop_wait(void);
