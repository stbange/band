#undef NDEBUG
#include "band_ui.h"
#include "engine/engine.h"
#include <SDL3/SDL.h>

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *K_WHITE_PNG_B64 =
    "iVBORw0KGgoAAAANSUhEUgAAAAMAAAADCAYAAABWKLW/AAAAFUlEQVR4nGM8MS3lPwMUMDEgARQOAGTnAsdwLK33AAAAAElFTkSuQmCC";

static bool ui_mock_http(const band_http_req_t *req, band_http_resp_t *out, void *ud) {
    (void)req; (void)ud;
    memset(out, 0, sizeof(*out));
    out->ok = true;
    out->status_code = 200;
    char buf[256];
    snprintf(buf, sizeof(buf), "{\"data\":[{\"b64_json\":\"%s\"}]}", K_WHITE_PNG_B64);
    out->body_len = strlen(buf);
    out->body = (char *)malloc(out->body_len + 1u);
    memcpy(out->body, buf, out->body_len + 1u);
    return true;
}

int main(void) {
    eng_gl_init_software_mock();

    eng_runtime_cfg_t rcfg = eng_runtime_default_cfg();
    rcfg.repo_root = BAND_SOURCE_DIR "/engine";
    rcfg.game_dir = BAND_SOURCE_DIR "/game";
    rcfg.headless = true;
    eng_runtime_t *rt = eng_runtime_create(&rcfg);
    assert(rt != NULL);
    assert(eng_runtime_boot_game(rt, NULL, 0));

    eng_ui_t *eui = eng_ui_create();
    band_bridge_t *b = band_bridge_create(BAND_SOURCE_DIR "/game/data/providers.json");
    band_ui_t *ui = band_ui_create();
    eng_input_t *inp = eng_input_create();
    assert(eui && b && ui && inp);

    /* Render one frame before loading presets to cover fallback portrait path */
    eng_ui_begin_frame(eui, 1280, 720, 0.0f, 0.0f, false, 0.0f);
    band_ui_draw(ui, eui, b, inp, 0.016f);
    eng_ui_render(eui);

    band_ui_load_presets(ui, eng_runtime_vfs(rt), eng_runtime_assets(rt));

    /* Resolve UV across preset, static custom, 6x5 custom, animated custom, dead/KO conditions */
    uint32_t tex = 0u; int tw = 0, th = 0; float rc[4] = {0};
    assert(band_ui_resolve_portrait_uv(ui, &b->roster.members[0], 0.0f, &tex, &tw, &th, rc));
    assert(tex != 0u && rc[2] == 96.0f && rc[3] == 96.0f);

    uint8_t stat_px[8 * 8 * 4];
    memset(stat_px, 0xCC, sizeof(stat_px));
    assert(band_ui_upload_custom_rgba(ui, b->roster.members[1].uid, stat_px, 8, 8, false));
    assert(band_ui_upload_custom_rgba(ui, b->roster.members[1].uid, stat_px, 8, 8, false));
    assert(band_ui_resolve_portrait_uv(ui, &b->roster.members[1], 0.0f, &tex, &tw, &th, rc));
    assert(rc[2] == 8.0f && rc[3] == 8.0f);

    int aw = BAND_ATLAS_COLS * BAND_ANIM_FRAMES * BAND_PORTRAIT_CELL;
    int ah = BAND_ATLAS_ROWS * BAND_PORTRAIT_CELL;
    uint8_t *anim_px = (uint8_t *)calloc((size_t)(aw * ah), 4u);
    assert(band_ui_upload_custom_rgba(ui, b->roster.members[2].uid, anim_px, aw, ah, true));
    b->roster.members[2].emotion = BAND_EMO_JOY;
    assert(band_ui_resolve_portrait_uv(ui, &b->roster.members[2], 0.5f, &tex, &tw, &th, rc));
    free(anim_px);

    int qw = BAND_ATLAS_COLS * BAND_PORTRAIT_CELL, qh = BAND_ATLAS_ROWS * BAND_PORTRAIT_CELL;
    uint8_t *qpx = (uint8_t *)calloc((size_t)(qw * qh), 4u);
    assert(band_ui_upload_custom_rgba(ui, b->roster.members[3].uid, qpx, qw, qh, false));
    assert(band_ui_resolve_portrait_uv(ui, &b->roster.members[3], 0.0f, &tex, &tw, &th, rc));
    free(qpx);

    /* Render frames across NONE, CAMP, CREATOR, SETTINGS + narrow touch viewport + combat */
    band_ui_set_touch_mode(ui, true);
    band_ui_inject_text(ui, "Hi!");
    band_ui_inject_key(ui, BAND_KEY_BACKSPACE);
    band_ui_inject_key(ui, BAND_KEY_ENTER);
    band_ui_inject_key(ui, BAND_KEY_DEL);

    b->roster.members[1].conditions |= BAND_COND_UNCONSCIOUS;
    b->roster.members[2].conditions |= BAND_COND_DEAD;

    static const band_modal_t MODALS[] = { BAND_MODAL_NONE, BAND_MODAL_CAMP, BAND_MODAL_CREATOR, BAND_MODAL_SETTINGS };
    for (int i = 0; i < 4; i++) {
        band_ui_open_modal(ui, MODALS[i]);
        assert(band_ui_active_modal(ui) == MODALS[i]);
        int ww = (i == 0) ? 500 : 1280;
        eng_ui_begin_frame(eui, ww, 720, 120.0f, 120.0f, false, 0.0f);
        eng_ui_set_fb_size(eui, ww, 720);
        band_ui_draw(ui, eui, b, inp, 0.016f);
        eng_ui_render(eui);
    }
    b->roster.members[1].conditions = 0u;
    b->roster.members[2].conditions = 0u;

    /* Shared UI action helpers + Combat mode UI frame & button helpers */
    band_ui_start_skirmish(ui, b);
    band_ui_camp_equip_member(ui, b, 0);
    band_ui_camp_assign_next(ui, b, 1);
    assert(!band_ui_camp_chat(ui, b, 1, NULL));
    band_ui_inject_text(ui, "Hold!");

    assert(band_bridge_process_cmd_json(b, "{\"cmd\":\"start_combat\",\"seed\":1,\"enemies\":[{\"name\":\"Bat\",\"hp\":90,\"attack\":1,\"speed\":1}]}", NULL, 0));
    b->headless_fast = true;
    while (b->in_combat && band_combat_current_actor(&b->combat) != 0) band_bridge_step(b, NULL, 0.05f);
    eng_ui_begin_frame(eui, 1280, 720, 0.0f, 0.0f, false, 0.0f);
    band_ui_draw(ui, eui, b, inp, 0.016f);
    eng_ui_render(eui);
    assert(b->in_combat && band_combat_current_actor(&b->combat) == 0);
    assert(band_ui_combat_btn(ui, b, BAND_ACT_CAST_SPELL, 5));
    while (b->in_combat && band_combat_current_actor(&b->combat) != 0) band_bridge_step(b, NULL, 0.05f);
    if (b->in_combat && band_combat_current_actor(&b->combat) == 0) {
        assert(band_ui_combat_btn(ui, b, BAND_ACT_ATTACK_MELEE, 0));
    }

    /* Camp helpers, Creator stat tuning, 3-tier portrait generation + auto-upload, recruit, drop & export */
    assert(band_ui_camp_swap(ui, b, 4, 1));
    assert(band_ui_camp_chat(ui, b, 1, "Watch flanks"));
    assert(band_ui_creator_adjust_stat(ui, 0, -1));
    assert(band_ui_creator_adjust_stat(ui, 0, 1));
    assert(!band_ui_creator_adjust_stat(ui, 0, 1)); /* budget = 80 cap */
    assert(!band_ui_creator_adjust_stat(ui, 99, 1));

    band_ui_select_provider(ui, b, 1); /* OpenAI */
    band_provider_cfg_t *p = band_ai_registry_find(&b->ai_reg, "openai");
    assert(p != NULL);
    snprintf(p->api_key, sizeof(p->api_key), "sk-test");
    snprintf(b->ai_cfg.image_provider, sizeof(b->ai_cfg.image_provider), "openai");
    band_http_set_mock(b->http, ui_mock_http, NULL);

    assert(band_ui_creator_set_tier(ui, BAND_PTIER_VARIANTS_27));
    b->ai_cfg.image_provider[0] = '\0';
    assert(!band_ui_creator_confirm_portrait_job(ui, b));
    snprintf(b->ai_cfg.image_provider, sizeof(b->ai_cfg.image_provider), "openai");

    assert(band_ui_creator_set_tier(ui, BAND_PTIER_STATIC));
    assert(band_ui_creator_confirm_portrait_job(ui, b));
    assert(band_ui_creator_set_tier(ui, BAND_PTIER_VARIANTS_27));
    assert(band_ui_creator_confirm_portrait_job(ui, b));
    for (int i = 0; i < 500 && b->portrait_job.active; i++) {
        SDL_Delay(1);
        band_bridge_step(b, NULL, 0.05f);
    }
    assert(b->portrait_job.done && b->portrait_job.ok);
    eng_ui_begin_frame(eui, 1280, 720, 0.0f, 0.0f, false, 0.0f);
    band_ui_draw(ui, eui, b, inp, 0.016f);
    eng_ui_render(eui);

    assert(band_ui_creator_recruit(ui, b));
    assert(!band_ui_handle_drop_file(ui, b, "/nonexistent/nope.png"));
    const char *preset_png = BAND_SOURCE_DIR "/game/assets/portraits/presets/brawler/portrait.png";
    assert(band_ui_handle_drop_file(ui, b, preset_png));
    assert(band_ui_creator_recruit(ui, b));

    /* Save a card with an embedded custom atlas PNG and import via handle_drop_file */
    FILE *pfp = fopen(preset_png, "rb");
    assert(pfp != NULL);
    fseek(pfp, 0, SEEK_END);
    size_t psz = (size_t)ftell(pfp);
    fseek(pfp, 0, SEEK_SET);
    uint8_t *pbytes = (uint8_t *)malloc(psz);
    assert(pbytes && fread(pbytes, 1, psz, pfp) == psz);
    fclose(pfp);

    const char *card_png = BAND_BINARY_DIR "/band_ui_test.band.png";
    const char *card_emb = BAND_BINARY_DIR "/band_ui_emb.band.png";
    const char *card_json = BAND_BINARY_DIR "/band_ui_test.bandchar.json";
    assert(band_char_save_card_file(card_emb, &b->roster.members[0], pbytes, psz, pbytes, psz, NULL, 0u, NULL, 0));
    free(pbytes);
    assert(band_ui_creator_export_card(ui, b, 0, card_png));
    assert(band_ui_creator_export_card(ui, b, 0, card_json));
    assert(band_ui_handle_drop_file(ui, b, card_emb));
    assert(band_ui_handle_drop_file(ui, b, card_png));
    assert(band_ui_handle_drop_file(ui, b, card_json));
    remove(card_emb);
    remove(card_png);
    remove(card_json);

    assert(!band_ui_is_editing(ui));

    eng_input_destroy(inp);
    band_ui_destroy(ui);
    band_bridge_destroy(b);
    eng_ui_destroy(eui);
    eng_runtime_destroy(rt);
    printf("[PASS] test_ui\n");
    return 0;
}
