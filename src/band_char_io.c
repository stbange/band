#include "band_char_io.h"
#include "engine/eng_mem.h"
#include "engine/eng_serde.h"
#include "stb_image_write.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const uint8_t K_PNG_SIG[8] = { 137u, 80u, 78u, 71u, 13u, 10u, 26u, 10u };

typedef struct {
    uint8_t *buf;
    size_t len;
    size_t cap;
} byte_buf_t;

static bool bb_append(byte_buf_t *b, const void *data, size_t n) {
    if (b->len + n + 1u > b->cap) {
        size_t nc = b->cap ? b->cap * 2u : 1024u;
        while (nc < b->len + n + 1u) nc *= 2u;
        uint8_t *nb = (uint8_t *)realloc(b->buf, nc);
        if (!nb) return false;
        b->buf = nb;
        b->cap = nc;
    }
    if (n > 0u) memcpy(b->buf + b->len, data, n);
    b->len += n;
    b->buf[b->len] = '\0';
    return true;
}

static bool bb_str(byte_buf_t *b, const char *s) {
    return bb_append(b, s, strlen(s));
}

static void bb_json_str(byte_buf_t *b, const char *s) {
    bb_append(b, "\"", 1);
    for (const unsigned char *p = (const unsigned char *)(s ? s : ""); *p; p++) {
        if (*p == '"') bb_append(b, "\\\"", 2);
        else if (*p == '\\') bb_append(b, "\\\\", 2);
        else if (*p == '\n') bb_append(b, "\\n", 2);
        else if (*p == '\r') bb_append(b, "\\r", 2);
        else if (*p == '\t') bb_append(b, "\\t", 2);
        else if (*p < 0x20u) {
            char esc[8];
            snprintf(esc, sizeof(esc), "\\u%04x", (unsigned)*p);
            bb_str(b, esc);
        } else {
            bb_append(b, p, 1);
        }
    }
    bb_append(b, "\"", 1);
}

static void append_item_json(byte_buf_t *b, const band_item_t *it) {
    char tmp[128];
    bb_str(b, "{\"id\":");
    snprintf(tmp, sizeof(tmp), "%u,\"kind\":%d,\"power\":%d,\"ac\":%d,\"value\":%d,\"weight\":%.2f,\"channel\":%d,\"arch_mask\":%u,\"name\":",
             (unsigned)it->id, (int)it->kind, it->power, it->ac_bonus, it->value,
             it->weight, (int)it->channel, (unsigned)it->allowed_arch_mask);
    bb_str(b, tmp);
    bb_json_str(b, it->name);
    bb_str(b, ",\"resist\":[");
    for (int i = 0; i < BAND_CHAN_COUNT; i++) {
        snprintf(tmp, sizeof(tmp), "%s%d", i ? "," : "", it->resist[i]);
        bb_str(b, tmp);
    }
    bb_str(b, "]}");
}

char *band_char_to_json(const band_char_t *c) {
    if (!c) return NULL;
    byte_buf_t b = {0};
    char tmp[256];

    bb_str(&b, "{\"format_version\":1");
    snprintf(tmp, sizeof(tmp), ",\"uid\":%u,\"level\":%d,\"xp\":%d,\"hp\":%d,\"sp\":%d",
             (unsigned)c->uid, c->level, c->xp, c->hp, c->sp);
    bb_str(&b, tmp);
    snprintf(tmp, sizeof(tmp), ",\"conditions\":%u,\"morale\":%d,\"trust\":%d,\"daily_wage\":%d",
             (unsigned)c->conditions, c->morale, c->trust, c->daily_wage);
    bb_str(&b, tmp);
    snprintf(tmp, sizeof(tmp), ",\"is_player\":%s,\"back_row\":%s,\"using_ranged\":%s",
             c->is_player ? "true" : "false",
             c->back_row ? "true" : "false",
             c->using_ranged ? "true" : "false");
    bb_str(&b, tmp);
    snprintf(tmp, sizeof(tmp), ",\"courage\":%.3f,\"greed\":%.3f,\"altruism\":%.3f,\"discipline\":%.3f,\"portrait_mode\":%d",
             c->courage, c->greed, c->altruism, c->discipline, (int)c->portrait_mode);
    bb_str(&b, tmp);

    bb_str(&b, ",\"name\":"); bb_json_str(&b, c->name);
    bb_str(&b, ",\"description\":"); bb_json_str(&b, c->description);
    bb_str(&b, ",\"personality\":"); bb_json_str(&b, c->personality);
    bb_str(&b, ",\"voice_style\":"); bb_json_str(&b, c->voice_style);
    bb_str(&b, ",\"archetype\":"); bb_json_str(&b, band_archetype_name(c->archetype));
    bb_str(&b, ",\"preset_id\":"); bb_json_str(&b, c->preset_id);
    bb_str(&b, ",\"emotion\":"); bb_json_str(&b, band_emotion_id(c->emotion));

    bb_str(&b, ",\"stats\":[");
    for (int i = 0; i < BAND_STAT_COUNT; i++) {
        snprintf(tmp, sizeof(tmp), "%s%d", i ? "," : "", c->stats[i]);
        bb_str(&b, tmp);
    }
    bb_str(&b, "],\"melee\":"); append_item_json(&b, &c->melee);
    bb_str(&b, ",\"ranged\":"); append_item_json(&b, &c->ranged);
    bb_str(&b, ",\"armor\":"); append_item_json(&b, &c->armor);

    bb_str(&b, ",\"bag\":[");
    for (int i = 0; i < c->bag_count && i < BAND_MAX_BAG; i++) {
        if (i) bb_str(&b, ",");
        append_item_json(&b, &c->bag[i]);
    }
    bb_str(&b, "],\"spells\":[");
    for (int i = 0; i < c->spell_count && i < BAND_MAX_SPELLS; i++) {
        snprintf(tmp, sizeof(tmp), "%s%u", i ? "," : "", (unsigned)c->spell_ids[i]);
        bb_str(&b, tmp);
    }
    bb_str(&b, "],\"memories\":[");
    for (int i = 0; i < c->memory_count && i < BAND_MAX_MEMORIES; i++) {
        if (i) bb_str(&b, ",");
        bb_json_str(&b, c->memories[i]);
    }
    bb_str(&b, "]}");
    return (char *)b.buf;
}

static void parse_item_json(const eng_json_val_t *obj, band_item_t *it) {
    memset(it, 0, sizeof(*it));
    if (!obj || obj->type != ENG_JSON_OBJ) return;
    it->id = (uint16_t)eng_json_get_num(obj, "id", 0.0);
    it->kind = (band_item_kind_t)(int)eng_json_get_num(obj, "kind", 0.0);
    it->power = (int)eng_json_get_num(obj, "power", 0.0);
    it->ac_bonus = (int)eng_json_get_num(obj, "ac", 0.0);
    it->value = (int)eng_json_get_num(obj, "value", 0.0);
    it->weight = (float)eng_json_get_num(obj, "weight", 0.0);
    it->channel = (band_channel_t)(int)eng_json_get_num(obj, "channel", 0.0);
    it->allowed_arch_mask = (uint32_t)eng_json_get_num(obj, "arch_mask", 0.0);
    snprintf(it->name, sizeof(it->name), "%s", eng_json_get_str(obj, "name", ""));
    const eng_json_val_t *res = eng_json_get(obj, "resist");
    if (res && res->type == ENG_JSON_ARR) {
        for (size_t i = 0; i < res->u.arr.len && i < BAND_CHAN_COUNT; i++) {
            if (res->u.arr.items[i] && res->u.arr.items[i]->type == ENG_JSON_NUM) {
                it->resist[i] = (int)res->u.arr.items[i]->u.nval;
            }
        }
    }
}

bool band_char_from_json(const char *json_str, band_char_t *out, char *err, size_t cap) {
    if (!json_str || !out) return false;
    eng_arena_t ar;
    if (!eng_arena_init(&ar, strlen(json_str) * 4u + 8192u)) return false;

    char jerr[128] = {0};
    eng_json_val_t *root = eng_json_parse(&ar, json_str, jerr, sizeof(jerr));
    if (!root || root->type != ENG_JSON_OBJ) {
        if (err && cap > 0) snprintf(err, cap, "Invalid character JSON: %s", jerr);
        eng_arena_destroy(&ar);
        return false;
    }

    band_char_t tmp;
    memset(&tmp, 0, sizeof(tmp));
    tmp.uid = (uint32_t)eng_json_get_num(root, "uid", 0.0);
    tmp.level = (int)eng_json_get_num(root, "level", 1.0);
    tmp.xp = (int)eng_json_get_num(root, "xp", 0.0);
    tmp.hp = (int)eng_json_get_num(root, "hp", 1.0);
    tmp.sp = (int)eng_json_get_num(root, "sp", 0.0);
    tmp.conditions = (uint32_t)eng_json_get_num(root, "conditions", 0.0);
    tmp.morale = (int)eng_json_get_num(root, "morale", 75.0);
    tmp.trust = (int)eng_json_get_num(root, "trust", 60.0);
    tmp.daily_wage = (int)eng_json_get_num(root, "daily_wage", 5.0);
    tmp.is_player = eng_json_get_bool(root, "is_player", false);
    tmp.back_row = eng_json_get_bool(root, "back_row", false);
    tmp.using_ranged = eng_json_get_bool(root, "using_ranged", false);
    tmp.courage = (float)eng_json_get_num(root, "courage", 0.6);
    tmp.greed = (float)eng_json_get_num(root, "greed", 0.35);
    tmp.altruism = (float)eng_json_get_num(root, "altruism", 0.5);
    tmp.discipline = (float)eng_json_get_num(root, "discipline", 0.65);
    tmp.portrait_mode = (band_portrait_mode_t)(int)eng_json_get_num(root, "portrait_mode", 0.0);

    snprintf(tmp.name, sizeof(tmp.name), "%s", eng_json_get_str(root, "name", ""));
    snprintf(tmp.description, sizeof(tmp.description), "%s", eng_json_get_str(root, "description", ""));
    snprintf(tmp.personality, sizeof(tmp.personality), "%s", eng_json_get_str(root, "personality", ""));
    snprintf(tmp.voice_style, sizeof(tmp.voice_style), "%s", eng_json_get_str(root, "voice_style", ""));
    snprintf(tmp.preset_id, sizeof(tmp.preset_id), "%s", eng_json_get_str(root, "preset_id", "knight"));
    band_emotion_from_str(eng_json_get_str(root, "emotion", "calmness"), &tmp.emotion);

    if (!band_archetype_from_str(eng_json_get_str(root, "archetype", ""), &tmp.archetype)) {
        if (err && cap > 0) snprintf(err, cap, "Unknown archetype in character card");
        eng_arena_destroy(&ar);
        return false;
    }

    const eng_json_val_t *st = eng_json_get(root, "stats");
    if (!st || st->type != ENG_JSON_ARR || st->u.arr.len != BAND_STAT_COUNT) {
        if (err && cap > 0) snprintf(err, cap, "Missing 7-stat array");
        eng_arena_destroy(&ar);
        return false;
    }
    for (int i = 0; i < BAND_STAT_COUNT; i++) {
        if (!st->u.arr.items[i] || st->u.arr.items[i]->type != ENG_JSON_NUM) {
            if (err && cap > 0) snprintf(err, cap, "Non-numeric stat entry");
            eng_arena_destroy(&ar);
            return false;
        }
        tmp.stats[i] = (int)st->u.arr.items[i]->u.nval;
    }

    parse_item_json(eng_json_get(root, "melee"), &tmp.melee);
    parse_item_json(eng_json_get(root, "ranged"), &tmp.ranged);
    parse_item_json(eng_json_get(root, "armor"), &tmp.armor);

    const eng_json_val_t *bag = eng_json_get(root, "bag");
    if (bag && bag->type == ENG_JSON_ARR) {
        for (size_t i = 0; i < bag->u.arr.len && tmp.bag_count < BAND_MAX_BAG; i++) {
            parse_item_json(bag->u.arr.items[i], &tmp.bag[tmp.bag_count++]);
        }
    }
    const eng_json_val_t *sp = eng_json_get(root, "spells");
    if (sp && sp->type == ENG_JSON_ARR) {
        for (size_t i = 0; i < sp->u.arr.len && tmp.spell_count < BAND_MAX_SPELLS; i++) {
            if (sp->u.arr.items[i] && sp->u.arr.items[i]->type == ENG_JSON_NUM) {
                tmp.spell_ids[tmp.spell_count++] = (uint16_t)sp->u.arr.items[i]->u.nval;
            }
        }
    }
    const eng_json_val_t *mem = eng_json_get(root, "memories");
    if (mem && mem->type == ENG_JSON_ARR) {
        for (size_t i = 0; i < mem->u.arr.len && tmp.memory_count < BAND_MAX_MEMORIES; i++) {
            if (mem->u.arr.items[i] && mem->u.arr.items[i]->type == ENG_JSON_STR) {
                snprintf(tmp.memories[tmp.memory_count++], sizeof(tmp.memories[0]), "%s",
                         mem->u.arr.items[i]->u.sval);
            }
        }
    }

    eng_arena_destroy(&ar);
    if (!band_rules_validate_char(&tmp, err, cap)) return false;
    band_rules_recompute_derived(&tmp);
    *out = tmp;
    return true;
}

static uint32_t read_be32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

static void write_be32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)((v >> 24) & 0xFFu);
    p[1] = (uint8_t)((v >> 16) & 0xFFu);
    p[2] = (uint8_t)((v >> 8) & 0xFFu);
    p[3] = (uint8_t)(v & 0xFFu);
}

static uint32_t crc32_update(uint32_t crc, const uint8_t *data, size_t len) {
    crc ^= 0xFFFFFFFFu;
    for (size_t i = 0; i < len; i++) {
        crc ^= (uint32_t)data[i];
        for (int k = 0; k < 8; k++) {
            crc = (crc & 1u) ? ((crc >> 1) ^ 0xEDB88320u) : (crc >> 1);
        }
    }
    return crc ^ 0xFFFFFFFFu;
}

static void append_png_chunk(byte_buf_t *out, const char type[4], const uint8_t *data, uint32_t len) {
    uint8_t hdr[8];
    write_be32(hdr, len);
    memcpy(hdr + 4, type, 4);
    bb_append(out, hdr, 8);
    if (len > 0u && data) bb_append(out, data, len);

    uint32_t crc = crc32_update(0u, (const uint8_t *)type, 4);
    if (len > 0u && data) crc = crc32_update(crc, data, len);
    uint8_t crc_b[4];
    write_be32(crc_b, crc);
    bb_append(out, crc_b, 4);
}

static void stb_write_cb(void *ctx, void *data, int size) {
    if (size > 0) bb_append((byte_buf_t *)ctx, data, (size_t)size);
}

bool band_char_export_png(const band_char_t *c,
                          const uint8_t *base_png, size_t base_len,
                          const uint8_t *emo_atlas_png, size_t emo_len,
                          const uint8_t *anim_atlas_png, size_t anim_len,
                          uint8_t **out_png, size_t *out_len,
                          char *err, size_t cap) {
    if (!c || !out_png || !out_len) return false;
    if (!band_rules_validate_char(c, err, cap)) return false;

    byte_buf_t fallback = {0};
    const uint8_t *src = base_png;
    size_t src_len = base_len;
    if (!src || src_len < 16u) {
        uint8_t px[4 * 4 * 4];
        for (int i = 0; i < 16; i++) {
            px[i * 4 + 0] = 64; px[i * 4 + 1] = 110; px[i * 4 + 2] = 148; px[i * 4 + 3] = 255;
        }
        stbi_write_png_to_func(stb_write_cb, &fallback, 4, 4, 4, px, 16);
        src = fallback.buf;
        src_len = fallback.len;
    }

    if (!src || src_len < 16u || memcmp(src, K_PNG_SIG, 8) != 0) {
        free(fallback.buf);
        if (err && cap > 0) snprintf(err, cap, "Base image is not a valid PNG");
        return false;
    }

    char *json = band_char_to_json(c);
    if (!json) { free(fallback.buf); return false; }

    byte_buf_t out = {0};
    bb_append(&out, K_PNG_SIG, 8);

    size_t pos = 8u;
    bool wrote_meta = false;
    while (pos + 12u <= src_len) {
        uint32_t clen = read_be32(src + pos);
        if (pos + 12u + (size_t)clen > src_len) {
            free(json); free(fallback.buf); free(out.buf);
            if (err && cap > 0) snprintf(err, cap, "Truncated base PNG chunk");
            return false;
        }
        const char *ctype = (const char *)(src + pos + 4u);
        const uint8_t *cdata = src + pos + 8u;
        uint32_t ccrc = read_be32(src + pos + 8u + clen);
        uint32_t calc = crc32_update(0u, (const uint8_t *)ctype, 4u);
        if (clen > 0u) calc = crc32_update(calc, cdata, clen);
        if (ccrc != calc) {
            free(json); free(fallback.buf); free(out.buf);
            if (err && cap > 0) snprintf(err, cap, "Corrupted base PNG CRC32");
            return false;
        }

        if (memcmp(ctype, "IEND", 4) == 0 && !wrote_meta) {
            /* iTXt: keyword "band_char" + NUL + 0(comp) + 0(meth) + "" + NUL + "" + NUL + UTF-8 JSON */
            static const char K_HDR[] = "band_char\0\0\0\0";
            size_t hdr_len = 14u;
            size_t jlen = strlen(json);
            uint8_t *itxt = (uint8_t *)malloc(hdr_len + jlen);
            memcpy(itxt, K_HDR, hdr_len);
            memcpy(itxt + hdr_len, json, jlen);
            append_png_chunk(&out, "iTXt", itxt, (uint32_t)(hdr_len + jlen));
            free(itxt);
            if (emo_atlas_png && emo_len > 0u) append_png_chunk(&out, "baEm", emo_atlas_png, (uint32_t)emo_len);
            if (anim_atlas_png && anim_len > 0u) append_png_chunk(&out, "baAn", anim_atlas_png, (uint32_t)anim_len);
            wrote_meta = true;
        }

        bool skip = (memcmp(ctype, "baEm", 4) == 0 || memcmp(ctype, "baAn", 4) == 0 ||
                     (memcmp(ctype, "iTXt", 4) == 0 && clen >= 10u && memcmp(cdata, "band_char\0", 10) == 0));
        if (!skip) append_png_chunk(&out, ctype, cdata, clen);
        pos += 12u + (size_t)clen;
        if (memcmp(ctype, "IEND", 4) == 0) break;
    }

    free(json);
    free(fallback.buf);
    *out_png = out.buf;
    *out_len = out.len;
    return true;
}

bool band_char_import_png(const uint8_t *png_bytes, size_t png_len,
                          band_char_card_t *out_card,
                          char *err, size_t cap) {
    if (!png_bytes || !out_card || png_len < 16u || memcmp(png_bytes, K_PNG_SIG, 8) != 0) {
        if (err && cap > 0) snprintf(err, cap, "Not a valid PNG character card");
        return false;
    }
    memset(out_card, 0, sizeof(*out_card));

    char *json_found = NULL;
    size_t pos = 8u;
    while (pos + 12u <= png_len) {
        uint32_t clen = read_be32(png_bytes + pos);
        if (pos + 12u + (size_t)clen > png_len) {
            free(json_found); band_char_card_free(out_card);
            if (err && cap > 0) snprintf(err, cap, "Truncated PNG chunk");
            return false;
        }
        const char *ctype = (const char *)(png_bytes + pos + 4u);
        const uint8_t *cdata = png_bytes + pos + 8u;
        uint32_t ccrc = read_be32(png_bytes + pos + 8u + clen);
        uint32_t calc = crc32_update(0u, (const uint8_t *)ctype, 4u);
        if (clen > 0u) calc = crc32_update(calc, cdata, clen);
        if (ccrc != calc) {
            free(json_found); band_char_card_free(out_card);
            if (err && cap > 0) snprintf(err, cap, "PNG chunk CRC32 mismatch");
            return false;
        }

        if (memcmp(ctype, "iTXt", 4) == 0 && clen > 14u && memcmp(cdata, "band_char\0", 10) == 0) {
            size_t off = 14u;
            free(json_found);
            json_found = (char *)malloc(clen - off + 1u);
            memcpy(json_found, cdata + off, clen - off);
            json_found[clen - off] = '\0';
        } else if (memcmp(ctype, "baEm", 4) == 0 && clen > 0u) {
            free(out_card->emo_atlas_png);
            out_card->emo_atlas_png = (uint8_t *)malloc(clen);
            memcpy(out_card->emo_atlas_png, cdata, clen);
            out_card->emo_atlas_len = clen;
        } else if (memcmp(ctype, "baAn", 4) == 0 && clen > 0u) {
            free(out_card->anim_atlas_png);
            out_card->anim_atlas_png = (uint8_t *)malloc(clen);
            memcpy(out_card->anim_atlas_png, cdata, clen);
            out_card->anim_atlas_len = clen;
        }
        pos += 12u + (size_t)clen;
        if (memcmp(ctype, "IEND", 4) == 0) break;
    }

    if (!json_found) {
        band_char_card_free(out_card);
        if (err && cap > 0) snprintf(err, cap, "PNG missing band_char metadata chunk");
        return false;
    }
    bool ok = band_char_from_json(json_found, &out_card->ch, err, cap);
    free(json_found);
    if (!ok) band_char_card_free(out_card);
    return ok;
}

void band_char_card_free(band_char_card_t *card) {
    if (!card) return;
    free(card->emo_atlas_png);
    free(card->anim_atlas_png);
    memset(card, 0, sizeof(*card));
}

static bool write_host_bytes(const char *path, const void *data, size_t len, char *err, size_t cap) {
    FILE *fp = fopen(path, "wb");
    if (!fp) {
        if (err && cap > 0) snprintf(err, cap, "Cannot write %s", path);
        return false;
    }
    bool ok = (fwrite(data, 1, len, fp) == len);
    fclose(fp);
    return ok;
}

static uint8_t *read_host_bytes(const char *path, size_t *out_len, char *err, size_t cap) {
    FILE *fp = fopen(path, "rb");
    if (!fp) {
        if (err && cap > 0) snprintf(err, cap, "Cannot read %s", path);
        return NULL;
    }
    fseek(fp, 0, SEEK_END);
    long sz = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    if (sz <= 0 || sz > 32 * 1024 * 1024) {
        fclose(fp);
        if (err && cap > 0) snprintf(err, cap, "Invalid file size: %s", path);
        return NULL;
    }
    uint8_t *buf = (uint8_t *)malloc((size_t)sz + 1u);
    size_t rd = fread(buf, 1, (size_t)sz, fp);
    fclose(fp);
    buf[rd] = '\0';
    if (out_len) *out_len = rd;
    return buf;
}

bool band_char_save_card_file(const char *path, const band_char_t *c,
                              const uint8_t *base_png, size_t base_len,
                              const uint8_t *emo_atlas_png, size_t emo_len,
                              const uint8_t *anim_atlas_png, size_t anim_len,
                              char *err, size_t cap) {
    uint8_t *png = NULL;
    size_t plen = 0u;
    if (!band_char_export_png(c, base_png, base_len, emo_atlas_png, emo_len,
                              anim_atlas_png, anim_len, &png, &plen, err, cap)) return false;
    bool ok = write_host_bytes(path, png, plen, err, cap);
    free(png);
    return ok;
}

bool band_char_load_card_file(const char *path, band_char_card_t *out_card, char *err, size_t cap) {
    size_t len = 0u;
    uint8_t *buf = read_host_bytes(path, &len, err, cap);
    if (!buf) return false;
    bool ok = band_char_import_png(buf, len, out_card, err, cap);
    free(buf);
    return ok;
}

bool band_char_save_json_file(const char *path, const band_char_t *c, char *err, size_t cap) {
    if (!c || !band_rules_validate_char(c, err, cap)) return false;
    char *json = band_char_to_json(c);
    if (!json) return false;
    bool ok = write_host_bytes(path, json, strlen(json), err, cap);
    free(json);
    return ok;
}

bool band_char_load_json_file(const char *path, band_char_t *out, char *err, size_t cap) {
    size_t len = 0u;
    uint8_t *buf = read_host_bytes(path, &len, err, cap);
    if (!buf) return false;
    bool ok = band_char_from_json((const char *)buf, out, err, cap);
    free(buf);
    return ok;
}
