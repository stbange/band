#include "band_char_io.h"

#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(void) {
    char err[128] = {0};
    band_char_spec_t sp;
    memset(&sp, 0, sizeof(sp));
    snprintf(sp.name, sizeof(sp.name), "Vespera \"V\"");
    snprintf(sp.description, sizeof(sp.description), "Arcane scholar\nfrom Xeen");
    snprintf(sp.personality, sizeof(sp.personality), "Witty and guarded");
    snprintf(sp.voice_style, sizeof(sp.voice_style), "Crisp");
    sp.archetype = BAND_ARCH_SORCERER;
    sp.level = 1;
    int st[7] = { 8, 18, 11, 10, 11, 12, 10 };
    memcpy(sp.stats, st, sizeof(st));
    sp.portrait_mode = BAND_PORTRAIT_CUSTOM_VARIANTS;
    snprintf(sp.preset_id, sizeof(sp.preset_id), "sorceress");

    band_char_t c;
    assert(band_rules_create_char(&sp, &c, err, sizeof(err)));
    c.emotion = BAND_EMO_AWE;
    band_roster_add_memory(&c, "Entered the emerald spire.");
    band_item_t pot = { 77, "Elixir", BAND_ITEM_POTION_HP, 25, 0, 30, 0.2f, BAND_CHAN_DIVINE, {0}, 0u };
    assert(band_roster_add_item(&c, &pot));

    /* JSON round-trip */
    char *json = band_char_to_json(&c);
    assert(json != NULL);
    assert(strstr(json, "api_key") == NULL);
    assert(strstr(json, "proxy_url") == NULL);

    band_char_t c2;
    assert(band_char_from_json(json, &c2, err, sizeof(err)));
    assert(strcmp(c2.name, c.name) == 0);
    assert(c2.emotion == BAND_EMO_AWE);
    assert(c2.memory_count == 1 && c2.bag_count == 1);
    free(json);

    /* Reject tampered JSON exceeding point-buy cap */
    const char *cheated =
        "{\"name\":\"Cheater\",\"archetype\":\"Knight\",\"level\":1,\"stats\":[20,20,20,20,20,20,20]}";
    assert(!band_char_from_json(cheated, &c2, err, sizeof(err)));
    assert(!band_char_from_json("{\"name\":\"X\",\"archetype\":\"Alien\",\"stats\":[10,10,10,10,10,10,10]}", &c2, err, sizeof(err)));
    assert(!band_char_from_json("{bad", &c2, err, sizeof(err)));

    /* PNG Card export/import with fallback base image + baEm + baAn chunks */
    const uint8_t fake_emo[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };
    const uint8_t fake_anim[6] = { 9, 8, 7, 6, 5, 4 };
    uint8_t *card_png = NULL;
    size_t card_len = 0u;
    assert(band_char_export_png(&c, NULL, 0u, fake_emo, sizeof(fake_emo),
                                fake_anim, sizeof(fake_anim), &card_png, &card_len, err, sizeof(err)));

    band_char_card_t card;
    assert(band_char_import_png(card_png, card_len, &card, err, sizeof(err)));
    assert(strcmp(card.ch.name, c.name) == 0);
    assert(card.emo_atlas_len == sizeof(fake_emo) && memcmp(card.emo_atlas_png, fake_emo, sizeof(fake_emo)) == 0);
    assert(card.anim_atlas_len == sizeof(fake_anim) && memcmp(card.anim_atlas_png, fake_anim, sizeof(fake_anim)) == 0);
    band_char_card_free(&card);

    /* Re-exporting an existing card strips old chunks cleanly */
    uint8_t *card_png2 = NULL;
    size_t card_len2 = 0u;
    assert(band_char_export_png(&c, card_png, card_len, NULL, 0u, NULL, 0u,
                                &card_png2, &card_len2, err, sizeof(err)));
    assert(band_char_import_png(card_png2, card_len2, &card, err, sizeof(err)));
    assert(card.emo_atlas_png == NULL && card.anim_atlas_png == NULL);
    band_char_card_free(&card);
    free(card_png2);

    /* Corrupted CRC32 rejected */
    uint8_t *bad_png = (uint8_t *)malloc(card_len);
    memcpy(bad_png, card_png, card_len);
    bad_png[card_len - 18u] ^= 0x55u;
    assert(!band_char_import_png(bad_png, card_len, &card, err, sizeof(err)));
    /* Truncated PNG */
    assert(!band_char_import_png(bad_png, 24u, &card, err, sizeof(err)));
    /* Valid base PNG without band_char metadata chunk */
    uint8_t *plain_png = NULL;
    size_t plain_len = 0u;
    assert(band_char_export_png(&c, NULL, 0u, NULL, 0u, NULL, 0u, &plain_png, &plain_len, err, sizeof(err)));
    assert(!band_char_export_png(&c, (const uint8_t *)"\x89PNG\r\n\x1a\n\x00\x00\x00\x0dIHDR", 20u,
                                 NULL, 0u, NULL, 0u, &card_png2, &card_len2, err, sizeof(err)));
    free(plain_png);
    free(bad_png);
    assert(!band_char_import_png((const uint8_t *)"notpng", 6u, &card, err, sizeof(err)));
    assert(!band_char_export_png(&c, (const uint8_t *)"12345678901234567890", 20u,
                                 NULL, 0u, NULL, 0u, &card_png2, &card_len2, err, sizeof(err)));
    free(card_png);

    /* File save/load round-trip + invalid paths */
    char card_path[512], json_path[512];
    snprintf(card_path, sizeof(card_path), "%s/vespera.band.png", BAND_BINARY_DIR);
    snprintf(json_path, sizeof(json_path), "%s/vespera.bandchar.json", BAND_BINARY_DIR);
    assert(band_char_save_card_file(card_path, &c, NULL, 0u, fake_emo, sizeof(fake_emo),
                                    NULL, 0u, err, sizeof(err)));
    assert(band_char_load_card_file(card_path, &card, err, sizeof(err)));
    assert(strcmp(card.ch.name, c.name) == 0);
    band_char_card_free(&card);

    assert(band_char_save_json_file(json_path, &c, err, sizeof(err)));
    assert(band_char_load_json_file(json_path, &c2, err, sizeof(err)));
    assert(strcmp(c2.name, c.name) == 0);
    assert(!band_char_save_card_file("/nonexistent_dir_band/card.band.png", &c, NULL, 0u,
                                     NULL, 0u, NULL, 0u, err, sizeof(err)));
    assert(!band_char_load_card_file("/nonexistent/card.band.png", &card, err, sizeof(err)));
    assert(!band_char_load_json_file("/nonexistent/card.json", &c2, err, sizeof(err)));
    assert(!band_char_from_json("{\"name\":\"A\",\"archetype\":\"Knight\",\"stats\":[10,10,10]}", &c2, err, sizeof(err)));
    assert(!band_char_from_json("{\"name\":\"A\",\"archetype\":\"Knight\",\"stats\":[\"x\",10,10,10,10,10,10]}", &c2, err, sizeof(err)));
    remove(card_path);
    remove(json_path);

    printf("test_char_io passed (PNG card, CRC32 tamper check, JSON card verified)\n");
    return 0;
}
