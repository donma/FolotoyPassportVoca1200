#pragma once
#include <stdbool.h>
#include <stdint.h>
/* Called after 30 seconds of inactivity with no key held. Returns after wake.
 * Deep sleep does not return. No board power-cut API is known. */
/* A zero timeout waits for a button without entering deep sleep. */
bool power_dim_and_wait(uint32_t remaining_ms);
