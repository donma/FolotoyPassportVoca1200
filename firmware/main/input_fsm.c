#include "input_fsm.h"

static action_t action(uint8_t mask, bool long_press) {
    if (mask == (1u << KEY_UP)) return long_press ? ACTION_VOLUME_NEXT : ACTION_UP;
    if (mask == (1u << KEY_DOWN)) return long_press ? ACTION_RANDOM : ACTION_DOWN;
    if (mask == (1u << KEY_OK)) return long_press ? ACTION_SLEEP : ACTION_REPLAY;
    return ACTION_NONE;
}

static const uint8_t volumes[] = {10, 25, 50, 85, 99};

bool volume_valid(uint8_t volume) {
    for (unsigned i = 0; i < sizeof(volumes); ++i)
        if (volumes[i] == volume) return true;
    return false;
}

uint8_t volume_next(uint8_t volume) {
    for (unsigned i = 0; i < sizeof(volumes); ++i)
        if (volumes[i] == volume) return volumes[(i + 1) % sizeof(volumes)];
    return volumes[0];
}

bool action_plays_audio(action_t action) {
    return action == ACTION_REPLAY;
}

action_t input_edge(input_fsm_t *s, voca_key_t key, bool down, uint32_t now) {
    if ((unsigned)key >= KEY_COUNT) return ACTION_NONE;
    uint8_t bit = (uint8_t)(1u << key);
    if (down) {
        if (s->held & bit) return ACTION_NONE;
        if (!s->held) { s->pressed_ms = now; s->consumed = false; }
        else s->consumed = true;
        s->held |= bit;
        return ACTION_NONE;
    }
    if (!(s->held & bit)) return ACTION_NONE;
    action_t out = ACTION_NONE;
    if (!s->consumed && s->held == bit) out = action(bit, (uint32_t)(now - s->pressed_ms) >= 700);
    s->held &= (uint8_t)~bit;
    if (!s->held) s->consumed = false;
    return out;
}

action_t input_tick(input_fsm_t *s, uint32_t now) {
    if (!s->held || s->consumed || (uint32_t)(now - s->pressed_ms) < 700) return ACTION_NONE;
    s->consumed = true;
    return action(s->held, true);
}

void input_suppress_until_release(input_fsm_t *s, uint8_t held) {
    s->held = held;
    s->consumed = held != 0;
    s->pressed_ms = 0;
}

uint32_t word_step(uint32_t index, uint32_t count, int delta) {
    if (!count) return 0;
    int64_t n = ((int64_t)(index % count) + delta) % (int64_t)count;
    return (uint32_t)(n < 0 ? n + count : n);
}

uint32_t word_random_other(uint32_t index, uint32_t count, uint32_t random) {
    if (count < 2) return 0;
    uint32_t n = random % (count - 1);
    return n >= index ? n + 1 : n;
}
