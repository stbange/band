#undef NDEBUG
#include "band_bridge.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    int calls;
    bool fail_next;
    int mode; /* 0 = decision JSON, 1 = language JSON, 2 = 1x1 PNG b64 */
} bridge_mock_ctx_t;

/* Valid 3x3 RGBA PNG in base64 */
static const char *K_TINY_PNG_B64 =
    "iVBORw0KGgoAAAANSUhEUgAAAAMAAAADCAYAAABWKLW/AAAAFUlEQVR4nGM8MS3lPwMUMDEgARQOAGTnAsdwLK33AAAAAElFTkSuQmCC";

static bool bridge_http_mock(const band_http_req_t *req, band_http_resp_t *out, void *ud) {
    (void)req;
    bridge_mock_ctx_t *ctx = (bridge_mock_ctx_t *)ud;
    ctx->calls++;
    memset(out, 0, sizeof(*out));
    if (ctx->fail_next) {
        ctx->fail_next = false;
        out->ok = false;
        out->status_code = 503;
        snprintf(out->error, sizeof(out->error), "Mock busy");
        return true;
    }
    out->ok = true;
    out->status_code = 200;
    const char *payload = NULL;
    char buf[512];
    if (ctx->mode == 0) {
        payload = "{\"choices\":[{\"message\":{\"content\":\"{\\\"action_id\\\":0,\\\"reason\\\":\\\"strike\\\"}\"}}]}";
    } else if (ctx->mode == 1) {
        payload = "{\"choices\":[{\"message\":{\"content\":\"{\\\"emotion\\\":\\\"joy\\\",\\\"thought\\\":\\\"steady\\\",\\\"speech\\\":\\\"Onward!\\\",\\\"memory_note\\\":\\\"Fought well\\\",\\\"heeds_suggestion\\\":true}\"}}]}";
    } else {
        snprintf(buf, sizeof(buf), "{\"data\":[{\"b64_json\":\"%s\"}]}", K_TINY_PNG_B64);
        payload = buf;
    }
    out->body_len = strlen(payload);
    out->body = (char *)malloc(out->body_len + 1u);
    memcpy(out->body, payload, out->body_len + 1u);
    return true;
}

int main(void) {
    band_bridge_t *b = band_bridge_create(BAND_SOURCE_DIR "/game/data/providers.json");
    assert(b != NULL);
    assert(b->roster.count == 4);

    char reply[256] = {0};
    assert(!band_bridge_process_cmd_json(NULL, "{}", reply, sizeof(reply)));
    assert(!band_bridge_process_cmd_json(b, "not json", reply, sizeof(reply)));
    assert(!band_bridge_process_cmd_json(b, "{\"cmd\":\"bogus\"}", reply, sizeof(reply)));

    /* Log ring overflow beyond 32 entries */
    for (int i = 0; i < BAND_LOG_MAX + 5; i++) {
        band_bridge_push_log(b, "Scout", BAND_EMO_INTEREST, "h", "log", false);
    }
    assert(b->log_count == BAND_LOG_MAX);

    /* Boot headless engine runtime & preload scripts */
    eng_runtime_cfg_t rcfg = eng_runtime_default_cfg();
    rcfg.repo_root = BAND_SOURCE_DIR "/engine";
    rcfg.game_dir = BAND_SOURCE_DIR "/game";
    rcfg.headless = true;
    eng_runtime_t *rt = eng_runtime_create(&rcfg);
    assert(rt != NULL);
    assert(band_bridge_preload_audio(NULL, NULL) == 0);
    assert(band_bridge_preload_scripts(b, rt, reply, sizeof(reply)));
    for (int i = 0; i < BAND_SFX_COUNT; i++) {
        assert(b->sfx_clips[i] > 0u);
    }
    assert(eng_runtime_boot_game(rt, reply, sizeof(reply)));

    /* Party creation & infinite roster (>6) */
    assert(band_bridge_process_cmd_json(b, "{\"cmd\":\"new_party\",\"hero_name\":\"Caelum\"}", reply, sizeof(reply)));
    assert(strcmp(b->roster.members[0].name, "Caelum") == 0);
    for (int i = 0; i < 4; i++) {
        char cmd[256];
        snprintf(cmd, sizeof(cmd),
                 "{\"cmd\":\"recruit\",\"name\":\"Hire%d\",\"archetype\":\"Knight\",\"daily_wage\":5,"
                 "\"stats\":[13,10,10,12,12,13,10]}", i);
        assert(band_bridge_process_cmd_json(b, cmd, reply, sizeof(reply)));
    }
    assert(b->roster.count == 8);
    assert(band_bridge_process_cmd_json(b, "{\"cmd\":\"swap_slot\",\"slot_idx\":4,\"member_idx\":4}", reply, sizeof(reply)));
    assert(band_bridge_process_cmd_json(b, "{\"cmd\":\"dismiss\",\"member_idx\":7}", reply, sizeof(reply)));
    assert(b->roster.count == 7);

    /* Equip best (no upgrade -> then with weapon upgrade in bag) */
    assert(!band_bridge_process_cmd_json(b, "{\"cmd\":\"equip_best\",\"member_idx\":0}", reply, sizeof(reply)));
    band_item_t blade = { 99, "Mythic Blade", BAND_ITEM_WEAPON_MELEE, 25, 0, 200, 3.0f, BAND_CHAN_PHYSICAL, {0}, 0u };
    assert(band_roster_add_item(&b->roster.members[0], &blade));
    assert(band_bridge_process_cmd_json(b, "{\"cmd\":\"equip_best\",\"member_idx\":0}", reply, sizeof(reply)));

    /* Rations & camp/travel day ticks including hungry/unpaid branches */
    assert(band_bridge_process_cmd_json(b, "{\"cmd\":\"buy_rations\",\"qty\":10}", reply, sizeof(reply)));
    assert(!band_bridge_process_cmd_json(b, "{\"cmd\":\"buy_rations\",\"qty\":9999}", reply, sizeof(reply)));
    assert(band_bridge_process_cmd_json(b, "{\"cmd\":\"camp_rest\"}", reply, sizeof(reply)));
    b->roster.rations = 0;
    b->roster.gold = 0;
    assert(band_bridge_process_cmd_json(b, "{\"cmd\":\"travel_day\"}", reply, sizeof(reply)));
    b->roster.rations = 20;
    b->roster.gold = 120;

    /* Card save/load through JSON command */
    const char *card_tmp = BAND_BINARY_DIR "/band_bridge_test.band.png";
    char exp_cmd[256];
    snprintf(exp_cmd, sizeof(exp_cmd), "{\"cmd\":\"export_card\",\"member_idx\":1,\"path\":\"%s\"}", card_tmp);
    assert(band_bridge_process_cmd_json(b, exp_cmd, reply, sizeof(reply)));
    char imp_cmd[256];
    snprintf(imp_cmd, sizeof(imp_cmd), "{\"cmd\":\"import_card\",\"path\":\"%s\"}", card_tmp);
    assert(band_bridge_process_cmd_json(b, imp_cmd, reply, sizeof(reply)));
    remove(card_tmp);

    /* Suggestions & companion chat */
    static const char *SUGS[] = { "none", "aggressive", "defensive", "heal", "focus_target", "conserve_sp", "flee" };
    for (int i = 0; i < 7; i++) {
        char cmd[96];
        snprintf(cmd, sizeof(cmd), "{\"cmd\":\"set_suggestion\",\"kind\":\"%s\"}", SUGS[i]);
        assert(band_bridge_process_cmd_json(b, cmd, reply, sizeof(reply)));
    }
    assert(!band_bridge_process_cmd_json(b, "{\"cmd\":\"set_suggestion\",\"kind\":\"invalid\"}", reply, sizeof(reply)));
    assert(!band_bridge_process_cmd_json(b, "{\"cmd\":\"chat_companion\",\"member_idx\":0,\"message\":\"hi\"}", reply, sizeof(reply)));
    assert(band_bridge_process_cmd_json(b, "{\"cmd\":\"chat_companion\",\"member_idx\":1,\"message\":\"Hold line\"}", reply, sizeof(reply)));

    /* Sync world + combat start + actions + AI stepping */
    assert(band_bridge_process_cmd_json(b, "{\"cmd\":\"sync_world\",\"zone\":\"town\",\"seed\":77,\"sector\":2,\"tile_x\":4,\"tile_z\":3,\"facing\":1}", reply, sizeof(reply)));
    assert(!band_bridge_process_cmd_json(b, "{\"cmd\":\"start_combat\",\"enemies\":[]}", reply, sizeof(reply)));
    assert(band_bridge_process_cmd_json(b,
        "{\"cmd\":\"start_combat\",\"seed\":42,\"enemies\":[{\"name\":\"Slime\",\"hp\":12,\"attack\":4,\"ac\":2,\"speed\":8,\"xp\":15,\"gold\":10,\"can_poison\":true}]}",
        reply, sizeof(reply)));
    assert(!band_bridge_process_cmd_json(b, "{\"cmd\":\"swap_slot\",\"slot_idx\":1,\"member_idx\":2}", reply, sizeof(reply)));
    assert(!band_bridge_process_cmd_json(b, "{\"cmd\":\"camp_rest\"}", reply, sizeof(reply)));
    assert(!band_bridge_process_cmd_json(b, "{\"cmd\":\"player_action\",\"action\":\"nope\"}", reply, sizeof(reply)));

    /* Advance until actor 0 or AI completes combat */
    for (int step = 0; step < 30 && b->in_combat; step++) {
        int act = band_combat_current_actor(&b->combat);
        if (act == 0) {
            if (!band_bridge_process_cmd_json(b, "{\"cmd\":\"player_action\",\"action\":\"cast_spell\",\"spell_id\":1,\"target_idx\":0}", reply, sizeof(reply))) {
                band_bridge_process_cmd_json(b, "{\"cmd\":\"player_action\",\"action\":\"attack_melee\",\"target_idx\":0}", reply, sizeof(reply));
            }
        } else {
            band_bridge_step(b, rt, 0.25f);
        }
    }

    /* Second combat testing ranged/swap/potion/guard/reposition/flee parser & online LLM mocks */
    assert(band_bridge_process_cmd_json(b,
        "{\"cmd\":\"start_combat\",\"seed\":99,\"enemies\":[{\"name\":\"Dummy\",\"hp\":80,\"attack\":3,\"ac\":2,\"speed\":5}]}",
        reply, sizeof(reply)));
    b->headless_fast = true;
    while (b->in_combat && band_combat_current_actor(&b->combat) != 0) {
        band_bridge_process_cmd_json(b, "{\"cmd\":\"ai_step\"}", reply, sizeof(reply));
    }
    if (b->in_combat) {
        assert(band_bridge_process_cmd_json(b, "{\"cmd\":\"player_action\",\"action\":\"guard\"}", reply, sizeof(reply)));
    }
    while (b->in_combat && band_combat_current_actor(&b->combat) != 0) band_bridge_step(b, rt, 0.05f);
    if (b->in_combat) {
        band_bridge_process_cmd_json(b, "{\"cmd\":\"player_action\",\"action\":\"swap_weapon\",\"bag_idx\":0}", reply, sizeof(reply));
    }
    while (b->in_combat && band_combat_current_actor(&b->combat) != 0) band_bridge_step(b, rt, 0.05f);
    if (b->in_combat) {
        band_bridge_process_cmd_json(b, "{\"cmd\":\"player_action\",\"action\":\"use_potion\"}", reply, sizeof(reply));
    }
    while (b->in_combat && band_combat_current_actor(&b->combat) != 0) band_bridge_step(b, rt, 0.05f);
    if (b->in_combat) {
        band_bridge_process_cmd_json(b, "{\"cmd\":\"player_action\",\"action\":\"reposition\"}", reply, sizeof(reply));
    }
    while (b->in_combat && band_combat_current_actor(&b->combat) != 0) band_bridge_step(b, rt, 0.05f);
    if (b->in_combat) {
        band_bridge_process_cmd_json(b, "{\"cmd\":\"player_action\",\"action\":\"attack_ranged\",\"target_idx\":0}", reply, sizeof(reply));
    }
    for (int f = 0; f < 10 && b->in_combat; f++) {
        if (band_combat_current_actor(&b->combat) == 0) {
            band_bridge_process_cmd_json(b, "{\"cmd\":\"player_action\",\"action\":\"flee\"}", reply, sizeof(reply));
        } else {
            band_bridge_step(b, rt, 0.05f);
        }
    }

    /* Online Decision + Language LLM async mock poll + failure fallback */
    bridge_mock_ctx_t mctx = { 0, false, 0 };
    band_http_set_mock(b->http, bridge_http_mock, &mctx);
    b->ai_cfg.offline_mode = false;
    b->ai_cfg.use_decision_llm = true;
    snprintf(b->ai_cfg.decision_provider, sizeof(b->ai_cfg.decision_provider), "openai");
    snprintf(b->ai_cfg.language_provider, sizeof(b->ai_cfg.language_provider), "openai");
    band_provider_cfg_t *oai = band_ai_registry_find(&b->ai_reg, "openai");
    assert(oai != NULL);
    snprintf(oai->api_key, sizeof(oai->api_key), "sk-test");

    mctx.mode = 1;
    assert(band_bridge_trigger_companion_speech(b, 1, BAND_EMO_EVT_DISCOVERY, BAND_COMPLY_HEED, "Scout ahead"));
    band_bridge_step(b, rt, 0.05f);
    mctx.fail_next = true;
    assert(band_bridge_trigger_companion_speech(b, 1, BAND_EMO_EVT_CAMP_REST, BAND_COMPLY_HEED, "Check"));
    band_bridge_step(b, rt, 0.05f);

    mctx.mode = 0;
    assert(band_bridge_process_cmd_json(b,
        "{\"cmd\":\"start_combat\",\"seed\":123,\"enemies\":[{\"name\":\"Imp\",\"hp\":40,\"attack\":3,\"ac\":2,\"speed\":2}]}",
        reply, sizeof(reply)));
    for (int k = 0; k < 12 && b->in_combat; k++) {
        if (band_combat_current_actor(&b->combat) == 0) {
            band_bridge_process_cmd_json(b, "{\"cmd\":\"player_action\",\"action\":\"guard\"}", reply, sizeof(reply));
        }
        band_bridge_step(b, rt, 0.05f);
        if (k == 4) mctx.fail_next = true;
    }

    /* Lua outbox draining via bridge_step */
    assert(eng_runtime_exec_lua(rt, "outbox_test",
        "game.state._band_outbox = {'{\"cmd\":\"buy_rations\",\"qty\":10}','{\"cmd\":\"camp_rest\"}'}",
        NULL, 0));
    band_bridge_step(b, rt, 0.02f);

    /* Audio queue bounds & defeat SFX outcome branch */
    band_bridge_queue_sfx(b, BAND_SFX_COUNT);
    for (int i = 0; i < BAND_ACTIVE_SLOTS; i++) {
        band_char_t *ac = band_roster_active_char(&b->roster, i);
        if (ac) ac->hp = 1;
    }
    assert(band_bridge_process_cmd_json(b,
        "{\"cmd\":\"start_combat\",\"seed\":7,\"enemies\":[{\"name\":\"Wyrm\",\"hp\":500,\"attack\":250,\"ac\":10,\"speed\":99}]}",
        reply, sizeof(reply)));
    for (int k = 0; k < 24 && b->in_combat; k++) {
        if (band_combat_current_actor(&b->combat) == 0) {
            band_bridge_process_cmd_json(b, "{\"cmd\":\"player_action\",\"action\":\"guard\"}", reply, sizeof(reply));
        }
        band_bridge_step(b, rt, 0.05f);
    }
    band_bridge_step(b, rt, 0.05f);

    char *st = band_bridge_build_state_json(b);
    assert(st && strstr(st, "\"gold\":") != NULL);
    free(st);
    assert(band_bridge_build_state_json(NULL) == NULL);

    band_bridge_destroy(b);
    eng_runtime_destroy(rt);
    printf("[PASS] test_bridge (%d mock HTTP calls)\n", mctx.calls);
    return 0;
}
