#include "word_store.h"

static asset_pack_t words, images, audio;
_Static_assert(sizeof(word_entry_t) == 40, "word layout");

bool word_store_init(void) {
    bool ok = asset_mount(&words, "vwords", "VWRD", sizeof(word_entry_t), true);
    (void)asset_mount(&images, "vimages", "VIMG", sizeof(asset_entry_t), false);
    (void)asset_mount(&audio, "vaudio", "VAUD", sizeof(asset_entry_t), false);
    return ok;
}
uint32_t word_count(void) { return words.head.count; }
bool word_get(uint32_t index, word_entry_t *e) {
    if (!asset_index(&words, index, e, sizeof(*e)) || e->id != index + 1) return false;
    return e->raster_offset <= words.head.data_bytes &&
           e->raster_length <= words.head.data_bytes - e->raster_offset;
}
const asset_pack_t *word_pack(void) { return &words; }
const asset_pack_t *image_pack(void) { return &images; }
const asset_pack_t *audio_pack(void) { return &audio; }
