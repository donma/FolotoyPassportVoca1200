#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "esp_partition.h"

typedef struct __attribute__((packed)) {
    char magic[4];
    uint16_t version, entry_size;
    uint32_t count, index_bytes, data_bytes, crc;
} asset_header_t;
typedef struct __attribute__((packed)) {
    uint32_t id, offset, length, format, crc;
} asset_entry_t;
typedef struct {
    const esp_partition_t *part;
    asset_header_t head;
    uint32_t data_start;
} asset_pack_t;
bool asset_mount(asset_pack_t *p, const char *label, const char magic[4], uint16_t entry_size, bool check_crc);
bool asset_read(const asset_pack_t *p, uint32_t offset, void *dst, size_t length);
bool asset_index(const asset_pack_t *p, uint32_t index, void *dst, size_t size);
bool asset_find(const asset_pack_t *p, uint32_t id, asset_entry_t *entry);
bool asset_check(const asset_pack_t *p, uint32_t offset, uint32_t length, uint32_t crc);
