#include "asset_reader.h"
#include <string.h>
#include "esp_crc.h"
#include "esp_log.h"

static const char *TAG = "assets";
_Static_assert(sizeof(asset_header_t) == 24, "header layout");
_Static_assert(sizeof(asset_entry_t) == 20, "asset layout");

bool asset_read(const asset_pack_t *p, uint32_t offset, void *dst, size_t length) {
    if (!p || !p->part || offset > p->head.data_bytes || length > p->head.data_bytes - offset) return false;
    return esp_partition_read(p->part, p->data_start + offset, dst, length) == ESP_OK;
}

bool asset_index(const asset_pack_t *p, uint32_t index, void *dst, size_t size) {
    if (!p || !p->part || index >= p->head.count || size != p->head.entry_size) return false;
    return esp_partition_read(p->part, sizeof(asset_header_t) + index * size, dst, size) == ESP_OK;
}

bool asset_check(const asset_pack_t *p, uint32_t offset, uint32_t length, uint32_t crc) {
    uint8_t buf[512];
    uint32_t actual = 0;
    while (length) {
        size_t n = length < sizeof(buf) ? length : sizeof(buf);
        if (!asset_read(p, offset, buf, n)) return false;
        actual = esp_crc32_le(actual, buf, n);
        offset += n;
        length -= n;
    }
    return actual == crc;
}

bool asset_mount(asset_pack_t *p, const char *label, const char magic[4], uint16_t size, bool check_crc) {
    memset(p, 0, sizeof(*p));
    const esp_partition_t *part = esp_partition_find_first(ESP_PARTITION_TYPE_DATA,
                                                           ESP_PARTITION_SUBTYPE_ANY, label);
    asset_header_t h;
    if (!part || !size || part->size < sizeof(h) || esp_partition_read(part, 0, &h, sizeof(h)) != ESP_OK ||
        memcmp(h.magic, magic, 4) || h.version != 1 || h.entry_size != size ||
        h.count > (part->size - sizeof(h)) / size ||
        h.index_bytes != h.count * size ||
        h.data_bytes > part->size - sizeof(h) - h.index_bytes) {
        ESP_LOGW(TAG, "%s missing or invalid", label);
        return false;
    }
    if (check_crc) {
        uint8_t buf[512];
        uint32_t crc = 0, pos = sizeof(h), left = h.index_bytes + h.data_bytes;
        while (left) {
            size_t n = left < sizeof(buf) ? left : sizeof(buf);
            if (esp_partition_read(part, pos, buf, n) != ESP_OK) return false;
            crc = esp_crc32_le(crc, buf, n);
            pos += n; left -= n;
        }
        if (crc != h.crc) { ESP_LOGE(TAG, "%s CRC mismatch", label); return false; }
    }
    p->part = part; p->head = h; p->data_start = sizeof(h) + h.index_bytes;
    return true;
}

bool asset_find(const asset_pack_t *p, uint32_t id, asset_entry_t *out) {
    uint32_t lo = 0, hi = p ? p->head.count : 0;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        asset_entry_t e;
        if (!asset_index(p, mid, &e, sizeof(e))) return false;
        if (e.id < id) lo = mid + 1;
        else if (e.id > id) hi = mid;
        else {
            if (e.offset > p->head.data_bytes || e.length > p->head.data_bytes - e.offset) return false;
            *out = e; return true;
        }
    }
    return false;
}
