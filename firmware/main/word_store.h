#pragma once
#include "asset_reader.h"
typedef struct __attribute__((packed)) {
    uint32_t id, word_offset, word_length, zh_offset, zh_length;
    uint32_t raster_offset, raster_length, image_id, audio_id, source_row;
} word_entry_t;
bool word_store_init(void);
uint32_t word_count(void);
bool word_get(uint32_t index, word_entry_t *entry);
const asset_pack_t *word_pack(void);
const asset_pack_t *image_pack(void);
const asset_pack_t *audio_pack(void);
