#ifndef BAND_CHAR_IO_H
#define BAND_CHAR_IO_H

#include "band_rules.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    band_char_t ch;
    uint8_t *emo_atlas_png;
    size_t emo_atlas_len;
    uint8_t *anim_atlas_png;
    size_t anim_atlas_len;
} band_char_card_t;

char *band_char_to_json(const band_char_t *c);
bool band_char_from_json(const char *json_str, band_char_t *out, char *err, size_t cap);

bool band_char_export_png(const band_char_t *c,
                          const uint8_t *base_png, size_t base_len,
                          const uint8_t *emo_atlas_png, size_t emo_len,
                          const uint8_t *anim_atlas_png, size_t anim_len,
                          uint8_t **out_png, size_t *out_len,
                          char *err, size_t cap);

bool band_char_import_png(const uint8_t *png_bytes, size_t png_len,
                          band_char_card_t *out_card,
                          char *err, size_t cap);

void band_char_card_free(band_char_card_t *card);

bool band_char_save_card_file(const char *path, const band_char_t *c,
                              const uint8_t *base_png, size_t base_len,
                              const uint8_t *emo_atlas_png, size_t emo_len,
                              const uint8_t *anim_atlas_png, size_t anim_len,
                              char *err, size_t cap);
bool band_char_load_card_file(const char *path, band_char_card_t *out_card, char *err, size_t cap);
bool band_char_save_json_file(const char *path, const band_char_t *c, char *err, size_t cap);
bool band_char_load_json_file(const char *path, band_char_t *out, char *err, size_t cap);

#ifdef __cplusplus
}
#endif

#endif /* BAND_CHAR_IO_H */
