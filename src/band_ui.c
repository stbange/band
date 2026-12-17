#include "band_ui.h"

#define NK_INCLUDE_FIXED_TYPES
#define NK_INCLUDE_STANDARD_IO
#define NK_INCLUDE_STANDARD_VARARGS
#define NK_INCLUDE_DEFAULT_ALLOCATOR
#define NK_INCLUDE_VERTEX_BUFFER_OUTPUT
#define NK_INCLUDE_FONT_BAKING
#define NK_INCLUDE_DEFAULT_FONT
#include "nuklear.h"
#include "stb_image.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BAND_PRESET_COUNT  6
#define BAND_MAX_CUSTOM_TX 16
#define BAND_PENDING_KEYS  16

static const char *K_PRESET_IDS[BAND_PRESET_COUNT] = {
    "brawler", "cleric", "knight", "ranger", "rogue", "sorceress"
};

static const char *K_ARCH_LABELS[BAND_ARCH_COUNT] = {
    "Knight", "Paladin", "Archer", "Cleric", "Sorcerer", "Rogue"
};

static const char *K_FACINGS[4] = { "N", "E", "S", "W" };

typedef struct {
    GLuint tex_id;
    int w;
    int h;
} band_tex_slot_t;

typedef struct {
    uint32_t uid;
    GLuint tex_id;
    int w;
    int h;
    bool animated;
} band_custom_tex_t;

struct band_ui_s {
    band_modal_t modal;
    bool touch_forced;
    bool editing_text;
    float anim_time;

    band_tex_slot_t presets[BAND_PRESET_COUNT];
    band_custom_tex_t custom[BAND_MAX_CUSTOM_TX];
    int custom_count;

    int selected_target;
    int selected_member;
    int selected_slot;
    char chat_buf[192];
    char status_msg[160];

    /* Creator form */
    char cr_name[48];
    char cr_desc[192];
    char cr_pers[96];
    char cr_voice[64];
    int cr_arch;
    int cr_preset;
    int cr_stats[BAND_STAT_COUNT];
    band_portrait_tier_t cr_tier;
    char cr_upload_path[256];
    char cr_card_path[256];
    uint8_t *cr_pending_rgba;
    int cr_pending_w;
    int cr_pending_h;
    bool cr_pending_anim;

    /* Settings */
    int selected_prov;

    /* Queued text/keys drained inside band_ui_draw */
    char pending_text[128];
    int pending_text_len;
    int pending_keys[BAND_PENDING_KEYS];
    int pending_key_count;
};

static GLuint upload_gl_rgba(const uint8_t *rgba, int w, int h) {
    const eng_gl_api_t *gl = eng_gl();
    if (!gl || !rgba || w <= 0 || h <= 0) return 0u;
    GLuint tex = 0u;
    gl->GenTextures(1, &tex);
    if (tex == 0u) tex = 1u;
    gl->BindTexture(ENG_GL_TEXTURE_2D, tex);
    gl->TexParameteri(ENG_GL_TEXTURE_2D, ENG_GL_TEXTURE_MIN_FILTER, (GLint)ENG_GL_LINEAR);
    gl->TexParameteri(ENG_GL_TEXTURE_2D, ENG_GL_TEXTURE_MAG_FILTER, (GLint)ENG_GL_LINEAR);
    gl->TexParameteri(ENG_GL_TEXTURE_2D, ENG_GL_TEXTURE_WRAP_S, (GLint)ENG_GL_CLAMP_TO_EDGE);
    gl->TexParameteri(ENG_GL_TEXTURE_2D, ENG_GL_TEXTURE_WRAP_T, (GLint)ENG_GL_CLAMP_TO_EDGE);
    gl->TexImage2D(ENG_GL_TEXTURE_2D, 0, (GLint)ENG_GL_RGBA8, w, h, 0, ENG_GL_RGBA, ENG_GL_UNSIGNED_BYTE, rgba);
    return tex;
}

static void free_pending_upload(band_ui_t *ui) {
    free(ui->cr_pending_rgba);
    ui->cr_pending_rgba = NULL;
    ui->cr_pending_w = 0;
    ui->cr_pending_h = 0;
    ui->cr_pending_anim = false;
}

static void reset_creator_defaults(band_ui_t *ui) {
    static const int DEF[BAND_STAT_COUNT] = { 12, 11, 11, 12, 12, 12, 10 };
    snprintf(ui->cr_name, sizeof(ui->cr_name), "Lyra");
    snprintf(ui->cr_desc, sizeof(ui->cr_desc), "Wandering blade-mage from the border keeps");
    snprintf(ui->cr_pers, sizeof(ui->cr_pers), "Inquisitive & resolute");
    snprintf(ui->cr_voice, sizeof(ui->cr_voice), "Crisp cadence");
    ui->cr_arch = BAND_ARCH_KNIGHT;
    ui->cr_preset = 2;
    memcpy(ui->cr_stats, DEF, sizeof(DEF));
    ui->cr_tier = BAND_PTIER_STATIC;
    ui->cr_upload_path[0] = '\0';
#ifdef __EMSCRIPTEN__
    snprintf(ui->cr_card_path, sizeof(ui->cr_card_path), "/saves/band_card.band.png");
#else
    snprintf(ui->cr_card_path, sizeof(ui->cr_card_path), "band_card.band.png");
#endif
    free_pending_upload(ui);
}

band_ui_t *band_ui_create(void) {
    band_ui_t *ui = (band_ui_t *)calloc(1, sizeof(band_ui_t));
    if (!ui) return NULL;
    ui->selected_member = 1;
    ui->selected_slot = 1;
    reset_creator_defaults(ui);
    return ui;
}

void band_ui_destroy(band_ui_t *ui) {
    if (!ui) return;
    const eng_gl_api_t *gl = eng_gl();
    if (gl && gl->DeleteTextures) {
        for (int i = 0; i < ui->custom_count; i++) {
            if (ui->custom[i].tex_id) gl->DeleteTextures(1, &ui->custom[i].tex_id);
        }
    }
    free_pending_upload(ui);
    free(ui);
}

void band_ui_load_presets(band_ui_t *ui, eng_vfs_t *vfs, eng_asset_cache_t *assets) {
    if (!ui || !vfs || !assets) return;
    for (int i = 0; i < BAND_PRESET_COUNT; i++) {
        char vp[128];
        snprintf(vp, sizeof(vp), "assets/portraits/presets/%s/emotions_atlas.png", K_PRESET_IDS[i]);
        if (!eng_vfs_exists(vfs, vp)) continue;
        uint32_t id = eng_asset_load_texture(assets, vp, false);
        const eng_gpu_tex_t *gt = eng_asset_get_texture(assets, id);
        if (gt && gt->valid) {
            ui->presets[i].tex_id = gt->tex_id;
            ui->presets[i].w = gt->width;
            ui->presets[i].h = gt->height;
        }
    }
}

bool band_ui_upload_custom_rgba(band_ui_t *ui, uint32_t char_uid, const uint8_t *rgba,
                                int w, int h, bool animated) {
    if (!ui || !rgba || w <= 0 || h <= 0) return false;
    GLuint tid = upload_gl_rgba(rgba, w, h);
    if (tid == 0u) return false;

    for (int i = 0; i < ui->custom_count; i++) {
        if (ui->custom[i].uid == char_uid) {
            const eng_gl_api_t *gl = eng_gl();
            if (gl && gl->DeleteTextures && ui->custom[i].tex_id) gl->DeleteTextures(1, &ui->custom[i].tex_id);
            ui->custom[i].tex_id = tid;
            ui->custom[i].w = w;
            ui->custom[i].h = h;
            ui->custom[i].animated = animated;
            return true;
        }
    }
    int dst = (ui->custom_count < BAND_MAX_CUSTOM_TX) ? ui->custom_count++ : 0;
    ui->custom[dst] = (band_custom_tex_t){ char_uid, tid, w, h, animated };
    return true;
}

bool band_ui_resolve_portrait_uv(const band_ui_t *ui, const band_char_t *c, float anim_time,
                                 uint32_t *out_tex, int *out_w, int *out_h, float out_rect[4]) {
    if (!ui || !c) return false;
    int slot = band_emotion_atlas_slot(c->emotion, c->conditions);
    int col = slot % BAND_ATLAS_COLS;
    int row = slot / BAND_ATLAS_COLS;

    for (int i = 0; i < ui->custom_count; i++) {
        if (ui->custom[i].uid == c->uid && ui->custom[i].tex_id != 0u) {
            int w = ui->custom[i].w, h = ui->custom[i].h;
            *out_tex = ui->custom[i].tex_id;
            *out_w = w;
            *out_h = h;
            if (ui->custom[i].animated && w >= BAND_ATLAS_COLS * BAND_ANIM_FRAMES * BAND_PORTRAIT_CELL) {
                int fr = ((int)(anim_time * 4.0f)) % BAND_ANIM_FRAMES;
                if (fr < 0) fr = 0;
                out_rect[0] = (float)((col * BAND_ANIM_FRAMES + fr) * BAND_PORTRAIT_CELL);
                out_rect[1] = (float)(row * BAND_PORTRAIT_CELL);
                out_rect[2] = (float)BAND_PORTRAIT_CELL;
                out_rect[3] = (float)BAND_PORTRAIT_CELL;
            } else if (w >= BAND_ATLAS_COLS * BAND_PORTRAIT_CELL && h >= BAND_ATLAS_ROWS * BAND_PORTRAIT_CELL) {
                out_rect[0] = (float)(col * BAND_PORTRAIT_CELL);
                out_rect[1] = (float)(row * BAND_PORTRAIT_CELL);
                out_rect[2] = (float)BAND_PORTRAIT_CELL;
                out_rect[3] = (float)BAND_PORTRAIT_CELL;
            } else {
                out_rect[0] = 0.0f; out_rect[1] = 0.0f;
                out_rect[2] = (float)w; out_rect[3] = (float)h;
            }
            return true;
        }
    }

    int pidx = 0;
    for (int i = 0; i < BAND_PRESET_COUNT; i++) {
        if (strcmp(c->preset_id, K_PRESET_IDS[i]) == 0) { pidx = i; break; }
    }
    if (ui->presets[pidx].tex_id == 0u) return false;
    int cw = ui->presets[pidx].w / BAND_ATLAS_COLS;
    int ch = ui->presets[pidx].h / BAND_ATLAS_ROWS;
    *out_tex = ui->presets[pidx].tex_id;
    *out_w = ui->presets[pidx].w;
    *out_h = ui->presets[pidx].h;
    out_rect[0] = (float)(col * cw);
    out_rect[1] = (float)(row * ch);
    out_rect[2] = (float)cw;
    out_rect[3] = (float)ch;
    return true;
}

void band_ui_open_modal(band_ui_t *ui, band_modal_t m) { if (ui) ui->modal = m; }
band_modal_t band_ui_active_modal(const band_ui_t *ui) { return ui ? ui->modal : BAND_MODAL_NONE; }
void band_ui_set_touch_mode(band_ui_t *ui, bool enabled) { if (ui) ui->touch_forced = enabled; }
bool band_ui_is_editing(const band_ui_t *ui) { return ui ? ui->editing_text : false; }

void band_ui_inject_text(band_ui_t *ui, const char *utf8) {
    if (!ui || !utf8) return;
    for (size_t i = 0; utf8[i] && ui->pending_text_len < (int)sizeof(ui->pending_text) - 1; i++) {
        unsigned char ch = (unsigned char)utf8[i];
        if (ch >= 0x20u && ch < 0x7Fu) ui->pending_text[ui->pending_text_len++] = (char)ch;
    }
}

void band_ui_inject_key(band_ui_t *ui, int nk_key) {
    if (ui && ui->pending_key_count < BAND_PENDING_KEYS) {
        ui->pending_keys[ui->pending_key_count++] = nk_key;
    }
}

static bool has_suffix(const char *s, const char *suf) {
    size_t ls = strlen(s), lf = strlen(suf);
    return ls >= lf && strcmp(s + ls - lf, suf) == 0;
}

static uint8_t *read_file_bytes(const char *path, size_t *out_len) {
    FILE *fp = fopen(path, "rb");
    if (!fp) return NULL;
    fseek(fp, 0, SEEK_END);
    long sz = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    if (sz <= 0 || sz > 32 * 1024 * 1024) { fclose(fp); return NULL; }
    uint8_t *buf = (uint8_t *)malloc((size_t)sz);
    if (!buf || fread(buf, 1, (size_t)sz, fp) != (size_t)sz) { free(buf); fclose(fp); return NULL; }
    fclose(fp);
    *out_len = (size_t)sz;
    return buf;
}

bool band_ui_handle_drop_file(band_ui_t *ui, band_bridge_t *b, const char *path) {
    if (!ui || !b || !path || !path[0]) return false;
    char err[160] = {0};
    if (has_suffix(path, ".band.png") || has_suffix(path, ".bandchar.json")) {
        band_char_card_t card;
        memset(&card, 0, sizeof(card));
        bool ok = has_suffix(path, ".band.png")
                      ? band_char_load_card_file(path, &card, err, sizeof(err))
                      : band_char_load_json_file(path, &card.ch, err, sizeof(err));
        if (!ok) { snprintf(ui->status_msg, sizeof(ui->status_msg), "%s", err[0] ? err : "Import failed"); return false; }
        card.ch.is_player = false;
        int idx = band_roster_add(&b->roster, &card.ch, err, sizeof(err));
        if (idx >= 0) {
            const uint8_t *png = card.anim_atlas_png ? card.anim_atlas_png : card.emo_atlas_png;
            size_t plen = card.anim_atlas_png ? card.anim_atlas_len : card.emo_atlas_len;
            if (png && plen > 0) {
                int w = 0, h = 0, ch = 0;
                uint8_t *px = stbi_load_from_memory(png, (int)plen, &w, &h, &ch, 4);
                if (px) {
                    band_ui_upload_custom_rgba(ui, b->roster.members[idx].uid, px, w, h, card.anim_atlas_png != NULL);
                    stbi_image_free(px);
                }
            }
            snprintf(ui->status_msg, sizeof(ui->status_msg), "Imported %s", b->roster.members[idx].name);
            band_char_card_free(&card);
            return true;
        }
        band_char_card_free(&card);
        return false;
    }

    size_t len = 0;
    uint8_t *raw = read_file_bytes(path, &len);
    if (!raw) return false;
    int w = 0, h = 0, ch = 0;
    uint8_t *px = stbi_load_from_memory(raw, (int)len, &w, &h, &ch, 4);
    free(raw);
    if (!px) return false;
    free_pending_upload(ui);
    ui->cr_pending_rgba = px;
    ui->cr_pending_w = w;
    ui->cr_pending_h = h;
    ui->cr_pending_anim = false;
    snprintf(ui->cr_upload_path, sizeof(ui->cr_upload_path), "%s", path);
    ui->modal = BAND_MODAL_CREATOR;
    snprintf(ui->status_msg, sizeof(ui->status_msg), "Loaded custom portrait (%dx%d)", w, h);
    return true;
}

bool band_ui_combat_btn(band_ui_t *ui, band_bridge_t *b, band_action_kind_t kind, uint16_t spell_id) {
    if (!ui || !b) return false;
    band_action_t act = { kind, ui->selected_target, spell_id, 0 };
    if (kind == BAND_ACT_CAST_SPELL) {
        const band_spell_t *sp = band_rules_spell_by_id(spell_id);
        if (sp && (sp->is_heal || sp->is_cure)) act.target_idx = 0;
    }
    return band_bridge_submit_player_action(b, &act, ui->status_msg, sizeof(ui->status_msg));
}

bool band_ui_camp_swap(band_ui_t *ui, band_bridge_t *b, int slot_idx, int member_idx) {
    if (!ui || !b) return false;
    bool ok = band_roster_set_active_slot(&b->roster, slot_idx, member_idx, ui->status_msg, sizeof(ui->status_msg));
    if (ok) snprintf(ui->status_msg, sizeof(ui->status_msg), "Assigned member #%d to slot %d", member_idx, slot_idx);
    return ok;
}

bool band_ui_camp_chat(band_ui_t *ui, band_bridge_t *b, int member_idx, const char *msg) {
    if (!ui || !b) return false;
    const char *txt = msg ? msg : ui->chat_buf;
    if (!txt[0]) return false;
    bool ok = band_bridge_trigger_companion_speech(b, member_idx, BAND_EMO_EVT_CAMP_REST, BAND_COMPLY_HEED, txt);
    if (!msg) ui->chat_buf[0] = '\0';
    return ok;
}

bool band_ui_creator_adjust_stat(band_ui_t *ui, int stat_idx, int delta) {
    if (!ui || stat_idx < 0 || stat_idx >= BAND_STAT_COUNT) return false;
    int nv = ui->cr_stats[stat_idx] + delta;
    if (nv < BAND_STAT_MIN || nv > BAND_STAT_MAX_CREATE) return false;
    int sum = delta;
    for (int i = 0; i < BAND_STAT_COUNT; i++) sum += ui->cr_stats[i];
    if (delta > 0 && sum > BAND_POINT_BUY_BUDGET) return false;
    ui->cr_stats[stat_idx] = nv;
    return true;
}

bool band_ui_creator_set_tier(band_ui_t *ui, band_portrait_tier_t tier) {
    if (!ui) return false;
    ui->cr_tier = tier;
    return true;
}

bool band_ui_creator_confirm_portrait_job(band_ui_t *ui, band_bridge_t *b) {
    if (!ui || !b) return false;
    if (ui->cr_tier == BAND_PTIER_STATIC) {
        snprintf(ui->status_msg, sizeof(ui->status_msg), "Keeping static image (0 tokens)");
        return true;
    }
    const band_provider_cfg_t *prov = band_ai_registry_find_const(&b->ai_reg, b->ai_cfg.image_provider);
    if (!prov || !b->http) {
        snprintf(ui->status_msg, sizeof(ui->status_msg), "No image provider configured");
        return false;
    }
    band_portrait_job_free(&b->portrait_job);
    bool ok = band_portrait_job_start(&b->portrait_job, b->http, prov, b->ai_cfg.image_model, ui->cr_tier, ui->cr_desc);
    snprintf(ui->status_msg, sizeof(ui->status_msg), "%.159s", ok ? "Portrait generation started" : b->portrait_job.error);
    return ok;
}

bool band_ui_creator_recruit(band_ui_t *ui, band_bridge_t *b) {
    if (!ui || !b) return false;
    band_char_spec_t sp;
    memset(&sp, 0, sizeof(sp));
    snprintf(sp.name, sizeof(sp.name), "%s", ui->cr_name);
    snprintf(sp.description, sizeof(sp.description), "%s", ui->cr_desc);
    snprintf(sp.personality, sizeof(sp.personality), "%s", ui->cr_pers);
    snprintf(sp.voice_style, sizeof(sp.voice_style), "%s", ui->cr_voice);
    sp.archetype = (band_archetype_t)ui->cr_arch;
    sp.level = 1;
    memcpy(sp.stats, ui->cr_stats, sizeof(sp.stats));
    sp.courage = 0.6f; sp.altruism = 0.6f; sp.discipline = 0.65f; sp.daily_wage = 6;
    if (ui->cr_pending_rgba) {
        sp.portrait_mode = (ui->cr_tier == BAND_PTIER_STATIC) ? BAND_PORTRAIT_CUSTOM_STATIC
                           : ((ui->cr_tier == BAND_PTIER_VARIANTS_27) ? BAND_PORTRAIT_CUSTOM_VARIANTS : BAND_PORTRAIT_CUSTOM_ANIM);
    } else {
        sp.portrait_mode = BAND_PORTRAIT_PRESET;
        snprintf(sp.preset_id, sizeof(sp.preset_id), "%s", K_PRESET_IDS[ui->cr_preset % BAND_PRESET_COUNT]);
    }
    band_char_t nc;
    if (!band_rules_create_char(&sp, &nc, ui->status_msg, sizeof(ui->status_msg))) return false;
    int idx = band_roster_add(&b->roster, &nc, ui->status_msg, sizeof(ui->status_msg));
    if (idx < 0) return false;
    if (ui->cr_pending_rgba) {
        band_ui_upload_custom_rgba(ui, b->roster.members[idx].uid,
                                   ui->cr_pending_rgba, ui->cr_pending_w, ui->cr_pending_h, ui->cr_pending_anim);
    }
    for (int s = 1; s < BAND_ACTIVE_SLOTS; s++) {
        if (b->roster.active_slots[s] < 0) { band_roster_set_active_slot(&b->roster, s, idx, NULL, 0); break; }
    }
    snprintf(ui->status_msg, sizeof(ui->status_msg), "Recruited %s (#%d)", b->roster.members[idx].name, idx);
    band_bridge_push_log(b, b->roster.members[idx].name, BAND_EMO_JOY, "", "Ready to march with the Band.", false);
    return true;
}

bool band_ui_creator_export_card(band_ui_t *ui, band_bridge_t *b, int member_idx, const char *path) {
    if (!ui || !b || member_idx < 0 || (size_t)member_idx >= b->roster.count || !path || !path[0]) return false;
    const band_char_t *c = &b->roster.members[member_idx];
    bool ok = has_suffix(path, ".json")
                  ? band_char_save_json_file(path, c, ui->status_msg, sizeof(ui->status_msg))
                  : band_char_save_card_file(path, c, NULL, 0u, NULL, 0u, NULL, 0u, ui->status_msg, sizeof(ui->status_msg));
    if (ok) snprintf(ui->status_msg, sizeof(ui->status_msg), "Saved card: %s", path);
    return ok;
}

void band_ui_select_provider(band_ui_t *ui, band_bridge_t *b, int provider_idx) {
    if (!ui || !b || provider_idx < 0 || provider_idx >= b->ai_reg.count) return;
    ui->selected_prov = provider_idx;
    const band_provider_cfg_t *p = &b->ai_reg.providers[provider_idx];
    snprintf(b->ai_cfg.language_provider, sizeof(b->ai_cfg.language_provider), "%s", p->id);
    snprintf(b->ai_cfg.language_model, sizeof(b->ai_cfg.language_model), "%s", p->default_language_model);
    snprintf(b->ai_cfg.decision_provider, sizeof(b->ai_cfg.decision_provider), "%s", p->id);
    snprintf(b->ai_cfg.decision_model, sizeof(b->ai_cfg.decision_model), "%s", p->default_decision_model);
    if (p->supports_image) {
        snprintf(b->ai_cfg.image_provider, sizeof(b->ai_cfg.image_provider), "%s", p->id);
        snprintf(b->ai_cfg.image_model, sizeof(b->ai_cfg.image_model), "%s", p->default_image_model);
    }
}

static void draw_top_bar(band_ui_t *ui, struct nk_context *ctx, band_bridge_t *b, float ww) {
    if (nk_begin(ctx, "BandTopBar", nk_rect(0.0f, 0.0f, ww, 38.0f), NK_WINDOW_NO_SCROLLBAR | NK_WINDOW_BORDER)) {
        char hdr[192];
        snprintf(hdr, sizeof(hdr), "%s | %s (%s %d,%d) | Day %d | Gold %d | Rations %d | Band %d/%zu",
                 b->world_name, b->zone, K_FACINGS[b->facing & 3], b->tile_x, b->tile_z,
                 b->roster.day, b->roster.gold, b->roster.rations,
                 band_roster_active_count(&b->roster), b->roster.count);
        nk_layout_row_begin(ctx, NK_STATIC, 26.0f, 5);
        nk_layout_row_push(ctx, ww > 900.0f ? ww - 310.0f : ww - 220.0f);
        nk_label(ctx, hdr, NK_TEXT_LEFT);
        nk_layout_row_push(ctx, 64.0f);
        if (nk_button_label(ctx, "Camp")) ui->modal = (ui->modal == BAND_MODAL_CAMP) ? BAND_MODAL_NONE : BAND_MODAL_CAMP;
        nk_layout_row_push(ctx, 72.0f);
        if (nk_button_label(ctx, "Creator")) ui->modal = (ui->modal == BAND_MODAL_CREATOR) ? BAND_MODAL_NONE : BAND_MODAL_CREATOR;
        nk_layout_row_push(ctx, 48.0f);
        if (nk_button_label(ctx, "AI")) ui->modal = (ui->modal == BAND_MODAL_SETTINGS) ? BAND_MODAL_NONE : BAND_MODAL_SETTINGS;
        nk_layout_row_push(ctx, 56.0f);
        if (nk_button_label(ctx, "Rest")) band_bridge_process_cmd_json(b, "{\"cmd\":\"camp_rest\"}", ui->status_msg, sizeof(ui->status_msg));
        nk_layout_row_end(ctx);
    }
    nk_end(ctx);
}

void band_ui_start_skirmish(band_ui_t *ui, band_bridge_t *b) {
    if (!ui || !b) return;
    band_bridge_process_cmd_json(b, "{\"cmd\":\"start_combat\",\"enemies\":[{\"name\":\"Ash Scout\",\"hp\":18,\"attack\":5}]}", ui->status_msg, sizeof(ui->status_msg));
}

void band_ui_camp_assign_next(band_ui_t *ui, band_bridge_t *b, int member_idx) {
    if (!ui || !b) return;
    band_ui_camp_swap(ui, b, ui->selected_slot, member_idx);
    ui->selected_slot = (ui->selected_slot % (BAND_ACTIVE_SLOTS - 1)) + 1;
}

void band_ui_camp_equip_member(band_ui_t *ui, band_bridge_t *b, int member_idx) {
    if (!ui || !b) return;
    char cmd[64];
    snprintf(cmd, sizeof(cmd), "{\"cmd\":\"equip_best\",\"member_idx\":%d}", member_idx);
    band_bridge_process_cmd_json(b, cmd, ui->status_msg, sizeof(ui->status_msg));
}

static void draw_right_panel(band_ui_t *ui, struct nk_context *ctx, band_bridge_t *b,
                             eng_input_t *inp, float ww, float wh, bool touch) {
    float pw = ww < 760.0f ? ww * 0.44f : 292.0f;
    float ph = wh - 210.0f;
    if (ph < 180.0f) ph = 180.0f;
    if (nk_begin(ctx, "BandSidebar", nk_rect(ww - pw - 4.0f, 42.0f, pw, ph), NK_WINDOW_BORDER | NK_WINDOW_TITLE)) {
        nk_layout_row_dynamic(ctx, 20.0f, 1);
        nk_labelf(ctx, NK_TEXT_LEFT, "Act %d: %s", b->quest_act, b->quest_title);

        if (b->in_combat) {
            nk_layout_row_dynamic(ctx, 18.0f, 1);
            nk_label_colored(ctx, "-- FOES --", NK_TEXT_LEFT, nk_rgb(245, 160, 120));
            for (int i = 0; i < b->combat.enemy_count && i < 4; i++) {
                const band_enemy_t *e = &b->combat.enemies[i];
                if (!e->alive) continue;
                nk_bool sel = (ui->selected_target == i);
                char line[72];
                snprintf(line, sizeof(line), "%s (%d/%d)", e->name, e->hp, e->max_hp);
                if (nk_selectable_label(ctx, line, NK_TEXT_LEFT, &sel)) ui->selected_target = i;
            }
            nk_layout_row_dynamic(ctx, 24.0f, 3);
            if (nk_button_label(ctx, "Melee")) band_ui_combat_btn(ui, b, BAND_ACT_ATTACK_MELEE, 0);
            if (nk_button_label(ctx, "Ranged")) band_ui_combat_btn(ui, b, BAND_ACT_ATTACK_RANGED, 0);
            if (nk_button_label(ctx, "Fire")) band_ui_combat_btn(ui, b, BAND_ACT_CAST_SPELL, 1);
            nk_layout_row_dynamic(ctx, 24.0f, 4);
            if (nk_button_label(ctx, "Heal")) band_ui_combat_btn(ui, b, BAND_ACT_CAST_SPELL, 5);
            if (nk_button_label(ctx, "Pot")) band_ui_combat_btn(ui, b, BAND_ACT_USE_POTION, 0);
            if (nk_button_label(ctx, "Guard")) band_ui_combat_btn(ui, b, BAND_ACT_GUARD, 0);
            if (nk_button_label(ctx, "Flee")) band_ui_combat_btn(ui, b, BAND_ACT_FLEE, 0);
        } else {
            nk_layout_row_dynamic(ctx, 24.0f, 2);
            if (nk_button_label(ctx, "Skirmish")) band_ui_start_skirmish(ui, b);
            if (nk_button_label(ctx, "Step Fwd") && inp) eng_input_inject_action(inp, "up", true);
        }

        nk_layout_row_dynamic(ctx, 20.0f, 3);
        if (nk_button_label(ctx, "Aggr")) band_bridge_process_cmd_json(b, "{\"cmd\":\"set_suggestion\",\"kind\":\"aggressive\"}", NULL, 0);
        if (nk_button_label(ctx, "Def")) band_bridge_process_cmd_json(b, "{\"cmd\":\"set_suggestion\",\"kind\":\"defensive\"}", NULL, 0);
        if (nk_button_label(ctx, "Heal")) band_bridge_process_cmd_json(b, "{\"cmd\":\"set_suggestion\",\"kind\":\"heal\"}", NULL, 0);

        nk_layout_row_dynamic(ctx, 18.0f, 1);
        nk_label(ctx, "-- Band Log --", NK_TEXT_LEFT);
        int start = b->log_count > 4 ? b->log_count - 4 : 0;
        for (int i = start; i < b->log_count; i++) {
            const band_log_entry_t *lg = &b->logs[i];
            char logline[320];
            snprintf(logline, sizeof(logline), "%s [%s]: %s", lg->speaker, band_emotion_label(lg->emotion), lg->speech);
            nk_layout_row_dynamic(ctx, 32.0f, 1);
            nk_label_colored_wrap(ctx, logline, lg->is_system ? nk_rgb(200, 210, 235) : nk_rgb(245, 225, 160));
        }

        nk_layout_row_begin(ctx, NK_STATIC, 24.0f, 2);
        nk_layout_row_push(ctx, pw - 82.0f);
        nk_flags fl = nk_edit_string_zero_terminated(ctx, NK_EDIT_FIELD, ui->chat_buf, (int)sizeof(ui->chat_buf), nk_filter_default);
        if (fl & NK_EDIT_ACTIVE) ui->editing_text = true;
        nk_layout_row_push(ctx, 56.0f);
        if (nk_button_label(ctx, "Say")) band_ui_camp_chat(ui, b, ui->selected_member, NULL);
        nk_layout_row_end(ctx);

        if (touch && inp) {
            nk_layout_row_dynamic(ctx, 26.0f, 4);
            if (nk_button_label(ctx, "<")) eng_input_inject_action(inp, "left", true);
            if (nk_button_label(ctx, "^")) eng_input_inject_action(inp, "up", true);
            if (nk_button_label(ctx, "v")) eng_input_inject_action(inp, "down", true);
            if (nk_button_label(ctx, ">")) eng_input_inject_action(inp, "right", true);
        }
    }
    nk_end(ctx);
}

static void draw_party_strip(band_ui_t *ui, struct nk_context *ctx, band_bridge_t *b, float ww, float wh) {
    float card_w = (ww - 24.0f) / (float)BAND_ACTIVE_SLOTS;
    int actor = b->in_combat ? band_combat_current_actor(&b->combat) : -1;
    for (int s = 0; s < BAND_ACTIVE_SLOTS; s++) {
        char wid[32];
        snprintf(wid, sizeof(wid), "BandSlot%d", s);
        const band_char_t *c = band_roster_active_char_const(&b->roster, s);
        if (nk_begin(ctx, wid, nk_rect(8.0f + s * (card_w + 2.0f), wh - 162.0f, card_w, 156.0f),
                     NK_WINDOW_NO_SCROLLBAR | NK_WINDOW_BORDER)) {
            if (c) {
                nk_layout_row_dynamic(ctx, 18.0f, 1);
                nk_labelf_colored(ctx, NK_TEXT_CENTERED,
                                  (actor == s) ? nk_rgb(255, 220, 90) : nk_rgb(225, 225, 230),
                                  "%s (%s)", c->name, K_ARCH_LABELS[c->archetype]);
                uint32_t tid = 0u; int tw = 0, th = 0; float rc[4] = {0};
                if (band_ui_resolve_portrait_uv(ui, c, ui->anim_time, &tid, &tw, &th, rc)) {
                    struct nk_image img = nk_subimage_id((int)tid, (nk_ushort)tw, (nk_ushort)th,
                                                         nk_rect(rc[0], rc[1], rc[2], rc[3]));
                    float pad = (card_w > 92.0f) ? (card_w - 88.0f) * 0.5f : 2.0f;
                    nk_layout_row_begin(ctx, NK_STATIC, 72.0f, 2);
                    nk_layout_row_push(ctx, pad);
                    nk_spacing(ctx, 1);
                    nk_layout_row_push(ctx, 72.0f);
                    nk_image(ctx, img);
                    nk_layout_row_end(ctx);
                } else {
                    nk_layout_row_dynamic(ctx, 72.0f, 1);
                    nk_label(ctx, "[Portrait]", NK_TEXT_CENTERED);
                }
                nk_layout_row_dynamic(ctx, 16.0f, 1);
                nk_labelf(ctx, NK_TEXT_CENTERED, "%s | HP %d/%d",
                          (c->conditions & BAND_COND_DEAD) ? "DEAD"
                          : ((c->conditions & BAND_COND_UNCONSCIOUS) ? "KO" : band_emotion_label(c->emotion)),
                          c->hp, c->max_hp);
                nk_layout_row_dynamic(ctx, 16.0f, 1);
                nk_labelf(ctx, NK_TEXT_CENTERED, "SP %d/%d | M:%d", c->sp, c->max_sp, c->morale);
            } else {
                nk_layout_row_dynamic(ctx, 120.0f, 1);
                nk_label(ctx, "[Empty Slot]", NK_TEXT_CENTERED);
            }
        }
        nk_end(ctx);
    }
}

static void draw_active_modal(band_ui_t *ui, struct nk_context *ctx, band_bridge_t *b, float ww, float wh) {
    if (ui->modal == BAND_MODAL_NONE) return;
    float mw = ww > 740.0f ? 620.0f : ww - 20.0f;
    float mh = wh > 500.0f ? 420.0f : wh - 80.0f;
    const char *title = (ui->modal == BAND_MODAL_CAMP) ? "Band Camp & Infinite Roster"
                        : ((ui->modal == BAND_MODAL_CREATOR) ? "Character & Portrait Studio" : "AI Providers & Keys");
    if (nk_begin(ctx, title, nk_rect((ww - mw) * 0.5f, 44.0f, mw, mh),
                 NK_WINDOW_BORDER | NK_WINDOW_TITLE | NK_WINDOW_MOVABLE)) {
        if (ui->modal == BAND_MODAL_CAMP) {
            int wages = 0;
            for (size_t i = 0; i < b->roster.count; i++) wages += b->roster.members[i].daily_wage;
            nk_layout_row_dynamic(ctx, 22.0f, 3);
            nk_labelf(ctx, NK_TEXT_LEFT, "Roster: %zu (Upkeep %dg/d)", b->roster.count, wages);
            if (nk_button_label(ctx, "Buy 10 Rations (15g)")) band_bridge_process_cmd_json(b, "{\"cmd\":\"buy_rations\",\"qty\":10}", ui->status_msg, sizeof(ui->status_msg));
            if (nk_button_label(ctx, "Camp Rest Day")) band_bridge_process_cmd_json(b, "{\"cmd\":\"camp_rest\"}", ui->status_msg, sizeof(ui->status_msg));

            for (size_t i = 0; i < b->roster.count && i < 12; i++) {
                const band_char_t *c = &b->roster.members[i];
                nk_layout_row_begin(ctx, NK_STATIC, 24.0f, 4);
                nk_layout_row_push(ctx, mw - 270.0f);
                nk_labelf(ctx, NK_TEXT_LEFT, "#%zu %s [%s] HP %d/%d W:%dg",
                          i, c->name, K_ARCH_LABELS[c->archetype], c->hp, c->max_hp, c->daily_wage);
                nk_layout_row_push(ctx, 64.0f);
                if (nk_button_label(ctx, "Equip")) band_ui_camp_equip_member(ui, b, (int)i);
                nk_layout_row_push(ctx, 64.0f);
                if (nk_button_label(ctx, "Chat")) ui->selected_member = (int)i;
                nk_layout_row_push(ctx, 100.0f);
                if (i > 0 && nk_button_label(ctx, "Assign Slot")) band_ui_camp_assign_next(ui, b, (int)i);
                nk_layout_row_end(ctx);
            }
        } else if (ui->modal == BAND_MODAL_CREATOR) {
            int used = 0;
            for (int i = 0; i < BAND_STAT_COUNT; i++) used += ui->cr_stats[i];
            nk_layout_row_dynamic(ctx, 24.0f, 2);
            nk_flags nf = nk_edit_string_zero_terminated(ctx, NK_EDIT_FIELD, ui->cr_name, (int)sizeof(ui->cr_name), nk_filter_default);
            nk_flags df = nk_edit_string_zero_terminated(ctx, NK_EDIT_FIELD, ui->cr_desc, (int)sizeof(ui->cr_desc), nk_filter_default);
            if ((nf | df) & NK_EDIT_ACTIVE) ui->editing_text = true;

            nk_layout_row_dynamic(ctx, 22.0f, 2);
            nk_labelf(ctx, NK_TEXT_LEFT, "Points: %d / %d", used, BAND_POINT_BUY_BUDGET);
            if (nk_button_label(ctx, K_ARCH_LABELS[ui->cr_arch])) ui->cr_arch = (ui->cr_arch + 1) % BAND_ARCH_COUNT;

            nk_layout_row_dynamic(ctx, 22.0f, 4);
            for (int i = 0; i < BAND_STAT_COUNT; i++) {
                nk_labelf(ctx, NK_TEXT_LEFT, "%s %d", band_stat_name((band_stat_t)i), ui->cr_stats[i]);
                if (nk_button_label(ctx, "-")) band_ui_creator_adjust_stat(ui, i, -1);
                if (nk_button_label(ctx, "+")) band_ui_creator_adjust_stat(ui, i, 1);
                nk_label(ctx, "", NK_TEXT_LEFT);
            }

            const band_provider_cfg_t *prov = band_ai_registry_find_const(&b->ai_reg, b->ai_cfg.image_provider);
            band_portrait_cost_t cost;
            band_ai_estimate_portrait_cost(ui->cr_tier, prov, &cost);
            nk_layout_row_dynamic(ctx, 22.0f, 3);
            if (nk_option_label(ctx, "(a) Static (0t)", ui->cr_tier == BAND_PTIER_STATIC)) ui->cr_tier = BAND_PTIER_STATIC;
            if (nk_option_label(ctx, "(b) 27 Variants", ui->cr_tier == BAND_PTIER_VARIANTS_27)) ui->cr_tier = BAND_PTIER_VARIANTS_27;
            if (nk_option_label(ctx, "(c) Animated", ui->cr_tier == BAND_PTIER_ANIMATED_27)) ui->cr_tier = BAND_PTIER_ANIMATED_27;

            nk_layout_row_dynamic(ctx, 22.0f, 2);
            nk_label(ctx, cost.summary, NK_TEXT_LEFT);
            if (b->portrait_job.active) {
                if (nk_button_label(ctx, "Cancel Portrait")) band_portrait_job_cancel(&b->portrait_job, b->http);
            } else if (nk_button_label(ctx, "Confirm Portrait")) {
                band_ui_creator_confirm_portrait_job(ui, b);
            }

            nk_layout_row_dynamic(ctx, 24.0f, 3);
            if (nk_button_label(ctx, "Recruit Companion")) band_ui_creator_recruit(ui, b);
            if (nk_button_label(ctx, "Export Card")) band_ui_creator_export_card(ui, b, 0, ui->cr_card_path);
            if (nk_button_label(ctx, "Import Card")) band_ui_handle_drop_file(ui, b, ui->cr_card_path);
        } else if (ui->modal == BAND_MODAL_SETTINGS) {
            nk_bool off = b->ai_cfg.offline_mode ? nk_true : nk_false;
            nk_bool dec = b->ai_cfg.use_decision_llm ? nk_true : nk_false;
            nk_bool ses = b->ai_cfg.session_only_keys ? nk_true : nk_false;
            nk_layout_row_dynamic(ctx, 22.0f, 3);
            if (nk_checkbox_label(ctx, "Offline Mode", &off)) b->ai_cfg.offline_mode = (off != 0);
            if (nk_checkbox_label(ctx, "Decision LLM", &dec)) b->ai_cfg.use_decision_llm = (dec != 0);
            if (nk_checkbox_label(ctx, "Session-Only Keys", &ses)) b->ai_cfg.session_only_keys = (ses != 0);

            nk_layout_row_dynamic(ctx, 22.0f, 2);
            for (int i = 0; i < b->ai_reg.count && i < 8; i++) {
                if (nk_option_label(ctx, b->ai_reg.providers[i].name, ui->selected_prov == i)) band_ui_select_provider(ui, b, i);
            }
            band_provider_cfg_t *p = &b->ai_reg.providers[ui->selected_prov];
            nk_layout_row_dynamic(ctx, 24.0f, 2);
            nk_label(ctx, "API Key:", NK_TEXT_LEFT);
            nk_flags kf = nk_edit_string_zero_terminated(ctx, NK_EDIT_FIELD, p->api_key, (int)sizeof(p->api_key), nk_filter_default);
            nk_label(ctx, "CORS Proxy URL:", NK_TEXT_LEFT);
            nk_flags pf = nk_edit_string_zero_terminated(ctx, NK_EDIT_FIELD, p->proxy_url, (int)sizeof(p->proxy_url), nk_filter_default);
            if ((kf | pf) & NK_EDIT_ACTIVE) ui->editing_text = true;
        }
        nk_layout_row_dynamic(ctx, 22.0f, 2);
        nk_label(ctx, ui->status_msg, NK_TEXT_LEFT);
        if (nk_button_label(ctx, "Close [ESC]")) ui->modal = BAND_MODAL_NONE;
    }
    nk_end(ctx);
}

void band_ui_draw(band_ui_t *ui, eng_ui_t *eui, band_bridge_t *b, eng_input_t *inp, float dt) {
    if (!ui || !eui || !b) return;
    struct nk_context *ctx = eng_ui_nk(eui);
    if (!ctx) return;

    ui->anim_time += dt;
    ui->editing_text = false;

    if (b->portrait_job.done && b->portrait_job.ok && b->portrait_job.atlas_rgba) {
        free_pending_upload(ui);
        ui->cr_pending_rgba = b->portrait_job.atlas_rgba;
        ui->cr_pending_w = b->portrait_job.atlas_w;
        ui->cr_pending_h = b->portrait_job.atlas_h;
        ui->cr_pending_anim = (b->portrait_job.tier == BAND_PTIER_ANIMATED_27);
        b->portrait_job.atlas_rgba = NULL;
        b->portrait_job.ok = false;
        snprintf(ui->status_msg, sizeof(ui->status_msg), "Generated 27-emotion atlas (%dx%d)", ui->cr_pending_w, ui->cr_pending_h);
    }

    for (int i = 0; i < ui->pending_text_len; i++) nk_input_char(ctx, ui->pending_text[i]);
    ui->pending_text_len = 0;
    for (int i = 0; i < ui->pending_key_count; i++) {
        int k = ui->pending_keys[i];
        enum nk_keys nk = (k == BAND_KEY_BACKSPACE) ? NK_KEY_BACKSPACE : ((k == BAND_KEY_ENTER) ? NK_KEY_ENTER : NK_KEY_DEL);
        nk_input_key(ctx, nk, nk_true);
    }
    ui->pending_key_count = 0;

    float ww = (float)eng_ui_width(eui);
    float wh = (float)eng_ui_height(eui);
    bool touch = ui->touch_forced || (inp && eng_input_is_touch_active(inp)) || (ww < 760.0f);

    draw_top_bar(ui, ctx, b, ww);
    draw_right_panel(ui, ctx, b, inp, ww, wh, touch);
    draw_party_strip(ui, ctx, b, ww, wh);
    draw_active_modal(ui, ctx, b, ww, wh);
}
