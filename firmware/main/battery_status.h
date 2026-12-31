#pragma once

typedef enum {
    BATTERY_UNKNOWN,
    BATTERY_LOW,
    BATTERY_MEDIUM,
    BATTERY_HIGH
} battery_band_t;

static inline battery_band_t battery_band(int percent) {
    if (percent < 0 || percent > 100) return BATTERY_UNKNOWN;
    if (percent < 20) return BATTERY_LOW;
    if (percent <= 50) return BATTERY_MEDIUM;
    return BATTERY_HIGH;
}

/* The gauge can briefly report zero while its SOC estimate settles. */
typedef struct {
    int candidate;
    unsigned consecutive;
} battery_filter_t;

static inline int battery_filter_sample(battery_filter_t *filter, int sample) {
    if (sample < 0 || sample > 100) {
        filter->candidate = -1;
        filter->consecutive = 0;
        return -1;
    }
    if (sample != filter->candidate) {
        filter->candidate = sample;
        filter->consecutive = 0;
    }
    if (filter->consecutive < 20) ++filter->consecutive;
    /* A real empty battery can still be displayed after sustained readings. */
    return filter->consecutive >= (sample == 0 ? 20u : 2u) ? sample : -1;
}
