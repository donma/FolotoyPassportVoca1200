#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef enum { KEY_UP, KEY_DOWN, KEY_OK, KEY_COUNT } voca_key_t;
typedef enum { ACTION_NONE, ACTION_UP, ACTION_DOWN, ACTION_VOLUME_NEXT,
               ACTION_REPLAY, ACTION_RANDOM, ACTION_SLEEP } action_t;
typedef struct {
    uint8_t held;
    bool consumed;
    uint32_t pressed_ms;
} input_fsm_t;
/* Edges are already debounced by the board. All elapsed times are wrap safe. */
action_t input_edge(input_fsm_t *s, voca_key_t key, bool down, uint32_t now);
action_t input_tick(input_fsm_t *s, uint32_t now);
bool action_plays_audio(action_t action);
void input_suppress_until_release(input_fsm_t *s, uint8_t held);
uint32_t word_step(uint32_t index, uint32_t count, int delta);
uint32_t word_random_other(uint32_t index, uint32_t count, uint32_t random);
bool volume_valid(uint8_t volume);
uint8_t volume_next(uint8_t volume);
