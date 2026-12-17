#include "band_bridge.h"
#include "engine/eng_mem.h"
#include "engine/eng_serde.h"
#include "engine/eng_vfs.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void append_lua_escaped(char *dst, size_t cap, size_t *pos, const char *s) {
    if (*pos < cap) dst[(*pos)++] = '"';
    for (const unsigned char *p = (const unsigned char *)(s ? s : ""); *p && *pos + 6 < cap; p++) {
        if (*p == '"' || *p == '\\') {
            dst[(*pos)++] = '\\';
            dst[(*pos)++] = (char)*p;
        } else if (*p == '\n') {
            dst[(*pos)++] = '\\';
            dst[(*pos)++] = 'n';
        } else if (*p >= 0x20u) {
            dst[(*pos)++] = (char)*p;
        }
    }
    if (*pos < cap) dst[(*pos)++] = '"';
    if (*pos < cap) dst[*pos] = '\0';
}

static bool parse_suggestion_str(const char *s, band_suggestion_kind_t *out) {
    if (!s) return false;
    if (strcmp(s, "none") == 0)         { *out = BAND_SUG_NONE; return true; }
    if (strcmp(s, "aggressive") == 0)   { *out = BAND_SUG_AGGRESSIVE; return true; }
    if (strcmp(s, "defensive") == 0)    { *out = BAND_SUG_DEFENSIVE; return true; }
    if (strcmp(s, "heal") == 0)         { *out = BAND_SUG_HEAL; return true; }
    if (strcmp(s, "focus_target") == 0) { *out = BAND_SUG_FOCUS_TARGET; return true; }
    if (strcmp(s, "conserve_sp") == 0)  { *out = BAND_SUG_CONSERVE_SP; return true; }
    if (strcmp(s, "flee") == 0)         { *out = BAND_SUG_FLEE; return true; }
    return false;
}

static bool parse_action_name(const char *s, band_action_kind_t *out) {
    if (!s) return false;
    if (strcmp(s, "attack_melee") == 0)  { *out = BAND_ACT_ATTACK_MELEE; return true; }
    if (strcmp(s, "attack_ranged") == 0) { *out = BAND_ACT_ATTACK_RANGED; return true; }
    if (strcmp(s, "cast_spell") == 0)    { *out = BAND_ACT_CAST_SPELL; return true; }
    if (strcmp(s, "swap_weapon") == 0)   { *out = BAND_ACT_SWAP_WEAPON; return true; }
    if (strcmp(s, "use_potion") == 0)    { *out = BAND_ACT_USE_POTION; return true; }
    if (strcmp(s, "guard") == 0)         { *out = BAND_ACT_GUARD; return true; }
    if (strcmp(s, "reposition") == 0)    { *out = BAND_ACT_REPOSITION; return true; }
    if (strcmp(s, "flee") == 0)          { *out = BAND_ACT_FLEE; return true; }
    return false;
}

band_bridge_t *band_bridge_create(const char *providers_path) {
    band_bridge_t *b = (band_bridge_t *)calloc(1, sizeof(band_bridge_t));
    if (!b) return NULL;
    band_roster_init(&b->roster);
    band_ai_registry_init_builtin(&b->ai_reg);
    if (providers_path && providers_path[0]) {
        band_ai_registry_load_file(&b->ai_reg, providers_path, NULL, 0);
    }
    band_ai_config_default(&b->ai_cfg);
    b->http = band_http_create();
    snprintf(b->zone, sizeof(b->zone), "overworld");
    b->world_seed = 42u;
    b->sector = 1;
    snprintf(b->world_name, sizeof(b->world_name), "Aethermoor");
    snprintf(b->quest_title, sizeof(b->quest_title), "Seal the Ashen Spire");
    b->quest_act = 1;
    band_bridge_init_default_party(b);
    return b;
}

void band_bridge_destroy(band_bridge_t *b) {
    if (!b) return;
    band_portrait_job_free(&b->portrait_job);
    band_http_destroy(b->http);
    band_roster_destroy(&b->roster);
    free(b);
}

void band_bridge_init_default_party(band_bridge_t *b) {
    if (!b) return;
    band_roster_destroy(&b->roster);
    band_roster_init(&b->roster);
    b->roster.gold = 90;
    b->roster.rations = 16;
    b->in_combat = false;
    b->log_count = 0;

    static const struct {
        const char *name;
        band_archetype_t arch;
        bool is_player;
        int stats[7];
        const char *preset;
        const char *pers;
        const char *voice;
        float courage;
        float alt;
        int wage;
    } K_INIT[4] = {
        { "Aldric",  BAND_ARCH_PALADIN,  true,  {13, 10, 13, 13, 11, 10, 10}, "brawler",   "Measured captain",     "Calm command",   0.75f, 0.70f, 0 },
        { "Sylva",   BAND_ARCH_ARCHER,   false, {10, 10, 10, 11, 15, 14, 10}, "ranger",    "Keen-eyed scout",      "Dry wit",        0.55f, 0.45f, 5 },
        { "Rowan",   BAND_ARCH_CLERIC,   false, {10, 11, 15, 12, 10, 10, 12}, "cleric",    "Protective healer",    "Warm steady",    0.50f, 0.90f, 4 },
        { "Vespera", BAND_ARCH_SORCERER, false, { 7, 16, 11,  9, 12, 13, 12}, "sorceress", "Skeptical arcanist",   "Sharp scholar",  0.45f, 0.35f, 7 }
    };

    for (int i = 0; i < 4; i++) {
        band_char_spec_t sp;
        memset(&sp, 0, sizeof(sp));
        snprintf(sp.name, sizeof(sp.name), "%s", K_INIT[i].name);
        snprintf(sp.description, sizeof(sp.description), "Founder of the Band");
        snprintf(sp.personality, sizeof(sp.personality), "%s", K_INIT[i].pers);
        snprintf(sp.voice_style, sizeof(sp.voice_style), "%s", K_INIT[i].voice);
        sp.archetype = K_INIT[i].arch;
        sp.level = 1;
        memcpy(sp.stats, K_INIT[i].stats, sizeof(sp.stats));
        sp.is_player = K_INIT[i].is_player;
        sp.courage = K_INIT[i].courage;
        sp.altruism = K_INIT[i].alt;
        sp.discipline = 0.70f;
        sp.daily_wage = K_INIT[i].wage;
        snprintf(sp.preset_id, sizeof(sp.preset_id), "%s", K_INIT[i].preset);
        band_char_t ch;
        if (band_rules_create_char(&sp, &ch, NULL, 0)) {
            if (i >= 2) ch.back_row = true;
            band_item_t hp = { 303, "Healing Vial", BAND_ITEM_POTION_HP, 20, 0, 25, 0.2f, BAND_CHAN_DIVINE, {0}, 0u };
            band_roster_add_item(&ch, &hp);
            band_roster_add(&b->roster, &ch, NULL, 0);
        }
    }
    band_bridge_push_log(b, "Band", BAND_EMO_INTEREST, "", "The Band assembles under your banner.", true);
}

static const char *const K_SFX_NAMES[BAND_SFX_COUNT] = {
    "step", "turn", "bump", "sword", "bow", "spell", "potion",
    "guard", "enemy_hit", "portal", "camp", "gold", "victory", "defeat"
};

int band_bridge_preload_audio(band_bridge_t *b, eng_runtime_t *rt) {
    if (!b || !rt) return 0;
    eng_audio_t *aud = eng_runtime_audio(rt);
    eng_vfs_t *vfs = eng_runtime_vfs(rt);
    if (!aud || !vfs) return 0;

    int loaded = 0;
    char lua_buf[512] = "band_sfx_clips = {";
    size_t pos = strlen(lua_buf);

    for (int i = 0; i < BAND_SFX_COUNT; i++) {
        char vp[96];
        snprintf(vp, sizeof(vp), "assets/audio/%s.ogg", K_SFX_NAMES[i]);
        uint32_t id = eng_audio_load_vfs(aud, vfs, vp);
        if (id == 0u) {
            snprintf(vp, sizeof(vp), "assets/audio/%s.wav", K_SFX_NAMES[i]);
            id = eng_audio_load_vfs(aud, vfs, vp);
        }
        b->sfx_clips[i] = id;
        if (id > 0u) {
            if (pos + 32 < sizeof(lua_buf)) {
                pos += (size_t)snprintf(lua_buf + pos, sizeof(lua_buf) - pos,
                                        "%s%s=%u", loaded > 0 ? "," : "", K_SFX_NAMES[i], (unsigned)id);
            }
            loaded++;
        }
    }
    if (pos + 2 <= sizeof(lua_buf)) {
        lua_buf[pos++] = '}';
        lua_buf[pos] = '\0';
        eng_runtime_exec_lua(rt, "band_sfx_clips", lua_buf, NULL, 0);
    }
    return loaded;
}

void band_bridge_queue_sfx(band_bridge_t *b, band_sfx_id_t sfx) {
    if (b && (int)sfx >= 0 && (int)sfx < BAND_SFX_COUNT && b->sfx_queue_count < BAND_SFX_QUEUE_MAX) {
        b->sfx_queue[b->sfx_queue_count++] = sfx;
    }
}

bool band_bridge_preload_scripts(band_bridge_t *b, eng_runtime_t *rt, char *err, size_t cap) {
    if (!rt) return false;
    if (b) band_bridge_preload_audio(b, rt);
    eng_vfs_t *vfs = eng_runtime_vfs(rt);
    static const char *K_MODS[] = {
        "scripts/audio.lua",
        "scripts/movement.lua",
        "scripts/worldgen.lua",
        "scripts/story.lua",
        "scripts/render_world.lua",
        "scripts/ai_prompts.lua",
        "scripts/camp.lua"
    };
    size_t n = sizeof(K_MODS) / sizeof(K_MODS[0]);
    for (size_t i = 0; i < n; i++) {
        if (!eng_vfs_exists(vfs, K_MODS[i])) continue;
        size_t sz = 0u;
        char *code = (char *)eng_vfs_read_all(vfs, K_MODS[i], &sz);
        if (!code) return false;
        char chunk[96];
        snprintf(chunk, sizeof(chunk), "@%s", K_MODS[i]);
        bool ok = eng_runtime_exec_lua(rt, chunk, code, err, cap);
        free(code);
        if (!ok) return false;
    }
    return true;
}

void band_bridge_push_log(band_bridge_t *b, const char *speaker, band_emotion_t emo,
                          const char *thought, const char *speech, bool is_system) {
    if (!b) return;
    if (b->log_count == BAND_LOG_MAX) {
        memmove(&b->logs[0], &b->logs[1], sizeof(band_log_entry_t) * (BAND_LOG_MAX - 1));
        b->log_count = BAND_LOG_MAX - 1;
    }
    band_log_entry_t *e = &b->logs[b->log_count++];
    memset(e, 0, sizeof(*e));
    snprintf(e->speaker, sizeof(e->speaker), "%s", speaker ? speaker : "Band");
    e->emotion = emo;
    snprintf(e->thought, sizeof(e->thought), "%s", thought ? thought : "");
    snprintf(e->speech, sizeof(e->speech), "%s", speech ? speech : "");
    e->is_system = is_system;
}

bool band_bridge_trigger_companion_speech(band_bridge_t *b, int member_idx, band_emo_event_t evt,
                                          band_comply_t comply, const char *context_msg) {
    if (!b || member_idx < 0 || (size_t)member_idx >= b->roster.count) return false;
    band_char_t *c = &b->roster.members[member_idx];
    if (c->is_player) return false;

    const band_provider_cfg_t *prov = band_ai_registry_find_const(&b->ai_reg, b->ai_cfg.language_provider);
    if (!b->ai_cfg.offline_mode && b->http && prov &&
        (prov->api_key[0] || !prov->requires_key) && b->pending_lang_req == 0u) {
        char sys_p[512];
        snprintf(sys_p, sizeof(sys_p),
                 "You are %s (%s). Personality: %s. Voice: %s. Morale:%d Trust:%d Rations:%d Gold:%d. "
                 "Reply JSON only: {\"emotion\":\"<one of 27 Berkeley emotions>\",\"thought\":\"...\",\"speech\":\"...\",\"memory_note\":\"...\",\"heeds_suggestion\":true}.",
                 c->name, band_archetype_name(c->archetype), c->personality, c->voice_style,
                 c->morale, c->trust, b->roster.rations, b->roster.gold);
        const char *usr_p = (context_msg && context_msg[0]) ? context_msg : "React briefly to the current situation.";
        band_http_req_t req;
        char *body = NULL;
        if (band_ai_build_chat_req(prov, b->ai_cfg.language_model, sys_p, usr_p, 0.7f, 220, &req, &body)) {
            b->pending_lang_req = band_http_submit(b->http, &req);
            free(body);
            if (b->pending_lang_req != 0u) {
                b->pending_lang_member = member_idx;
                b->pending_lang_evt = evt;
                b->pending_lang_comply = comply;
                return true;
            }
        }
    }

    band_lang_reply_t lr;
    band_ai_offline_language_reply(c, evt, comply, &lr);
    if (context_msg && context_msg[0] && evt == BAND_EMO_EVT_CAMP_REST) {
        snprintf(lr.speech, sizeof(lr.speech), "Heard you say \"%s\" — %s",
                 context_msg, lr.heeds_suggestion ? "count me in." : "I have doubts.");
    }
    c->emotion = lr.emotion;
    if (lr.memory_note[0]) band_roster_add_memory(c, lr.memory_note);
    band_bridge_push_log(b, c->name, lr.emotion, lr.thought, lr.speech, false);
    return true;
}

static void record_action_fx_and_log(band_bridge_t *b, const band_action_t *act, const band_action_result_t *res) {
    if (act && act->kind == BAND_ACT_CAST_SPELL) {
        const band_spell_t *sp = band_rules_spell_by_id(act->spell_id);
        if (sp && sp->sim_effect[0]) {
            snprintf(b->pending_sim_fx, sizeof(b->pending_sim_fx), "%s", sp->sim_effect);
        }
    }
    if (!act) {
        band_bridge_queue_sfx(b, BAND_SFX_ENEMY_HIT);
    } else {
        switch (act->kind) {
            case BAND_ACT_ATTACK_MELEE:  band_bridge_queue_sfx(b, BAND_SFX_SWORD);  break;
            case BAND_ACT_ATTACK_RANGED: band_bridge_queue_sfx(b, BAND_SFX_BOW);    break;
            case BAND_ACT_CAST_SPELL:    band_bridge_queue_sfx(b, BAND_SFX_SPELL);  break;
            case BAND_ACT_USE_POTION:    band_bridge_queue_sfx(b, BAND_SFX_POTION); break;
            case BAND_ACT_FLEE:          band_bridge_queue_sfx(b, BAND_SFX_STEP);   break;
            default:                     band_bridge_queue_sfx(b, BAND_SFX_GUARD);  break;
        }
    }
    band_bridge_push_log(b, "Combat", BAND_EMO_EXCITEMENT, "", res->summary, true);
    if (b->combat.phase != BAND_COMBAT_ACTIVE) {
        b->in_combat = false;
        band_bridge_queue_sfx(b, b->combat.phase == BAND_COMBAT_VICTORY
                                     ? BAND_SFX_VICTORY
                                     : (b->combat.phase == BAND_COMBAT_DEFEAT ? BAND_SFX_DEFEAT : BAND_SFX_PORTAL));
        const char *end_msg = (b->combat.phase == BAND_COMBAT_VICTORY)
                                  ? "Victory! The Band collects the spoils."
                                  : ((b->combat.phase == BAND_COMBAT_FLED) ? "The Band breaks away cleanly." : "The Band has fallen.");
        band_bridge_push_log(b, "Band",
                             b->combat.phase == BAND_COMBAT_VICTORY ? BAND_EMO_JOY : BAND_EMO_FEAR,
                             "", end_msg, true);
        if (b->combat.phase == BAND_COMBAT_VICTORY && b->roster.count > 1) {
            band_bridge_trigger_companion_speech(b, 1, BAND_EMO_EVT_LOOT, BAND_COMPLY_HEED, "");
        }
    }
}

bool band_bridge_submit_player_action(band_bridge_t *b, const band_action_t *act, char *err, size_t cap) {
    if (!b || !b->in_combat || !act) return false;
    int actor = band_combat_current_actor(&b->combat);
    if (actor != 0) {
        if (err && cap > 0) snprintf(err, cap, "Not player slot 0's turn");
        return false;
    }
    band_action_result_t res;
    if (!band_combat_execute_action(&b->combat, 0, act, &res, err, cap)) return false;
    record_action_fx_and_log(b, act, &res);
    return true;
}

static void execute_ai_slot_decision(band_bridge_t *b, int slot, const char *opt_llm_text) {
    band_decision_out_t dout;
    bool ok = opt_llm_text
                  ? band_decision_parse_and_validate(&b->combat, slot, opt_llm_text, &b->suggestion, &dout)
                  : band_decision_choose_local(&b->combat, slot, &b->suggestion, &dout);
    if (!ok) return;

    band_action_result_t res;
    if (band_combat_execute_action(&b->combat, slot, &dout.action, &res, NULL, 0)) {
        record_action_fx_and_log(b, &dout.action, &res);
        int mid = b->roster.active_slots[slot];
        if (mid >= 0 && (res.killed || res.crit || dout.comply == BAND_COMPLY_REFUSE)) {
            band_emo_event_t ev = (dout.comply == BAND_COMPLY_REFUSE) ? BAND_EMO_EVT_SUGGESTION_REFUSED : BAND_EMO_EVT_CRIT;
            band_bridge_trigger_companion_speech(b, mid, ev, dout.comply, dout.reason);
        }
    }
}

static void step_combat_ai_once(band_bridge_t *b) {
    if (!b->in_combat || b->combat.phase != BAND_COMBAT_ACTIVE) return;
    if (b->pending_decision_req != 0u) return;

    int actor = band_combat_current_actor(&b->combat);
    if (actor < 0 || actor == 0) return;
    if (actor >= 100) {
        band_action_result_t eres;
        if (band_combat_step_enemy_turn(&b->combat, &eres)) {
            record_action_fx_and_log(b, NULL, &eres);
        }
        return;
    }

    const band_provider_cfg_t *prov = band_ai_registry_find_const(&b->ai_reg, b->ai_cfg.decision_provider);
    if (!b->ai_cfg.offline_mode && b->ai_cfg.use_decision_llm && b->http && prov &&
        (prov->api_key[0] || !prov->requires_key)) {
        band_legal_actions_t legal;
        band_combat_enumerate_legal(&b->combat, actor, &legal);
        char usr_p[768];
        size_t pos = 0u;
        const band_char_t *c = band_roster_active_char_const(&b->roster, actor);
        pos += (size_t)snprintf(usr_p, sizeof(usr_p), "Actor:%s HP:%d/%d SP:%d/%d Legal:",
                                c ? c->name : "AI", c ? c->hp : 1, c ? c->max_hp : 1, c ? c->sp : 0, c ? c->max_sp : 0);
        for (int i = 0; i < legal.count && i < 10 && pos + 40 < sizeof(usr_p); i++) {
            pos += (size_t)snprintf(usr_p + pos, sizeof(usr_p) - pos, " %d(k=%d,t=%d,sp=%u)",
                                    i, (int)legal.items[i].kind, legal.items[i].target_idx,
                                    (unsigned)legal.items[i].spell_id);
        }
        band_http_req_t req;
        char *body = NULL;
        if (band_ai_build_chat_req(prov, b->ai_cfg.decision_model,
                                   "Pick one legal action_id. Reply JSON only: {\"action_id\":0,\"reason\":\"...\"}",
                                   usr_p, 0.2f, 128, &req, &body)) {
            b->pending_decision_req = band_http_submit(b->http, &req);
            free(body);
            if (b->pending_decision_req != 0u) {
                b->pending_decision_slot = actor;
                return;
            }
        }
    }

    execute_ai_slot_decision(b, actor, NULL);
}

bool band_bridge_process_cmd_json(band_bridge_t *b, const char *cmd_json, char *out_reply, size_t cap) {
    if (!b || !cmd_json) return false;
    eng_arena_t ar;
    if (!eng_arena_init(&ar, strlen(cmd_json) * 4u + 16384u)) return false;

    char jerr[128] = {0};
    eng_json_val_t *root = eng_json_parse(&ar, cmd_json, jerr, sizeof(jerr));
    if (!root || root->type != ENG_JSON_OBJ) {
        if (out_reply && cap > 0) snprintf(out_reply, cap, "Invalid command JSON");
        eng_arena_destroy(&ar);
        return false;
    }

    const char *cmd = eng_json_get_str(root, "cmd", "");
    bool ok = false;
    char msg[192] = "OK";

    if (strcmp(cmd, "new_party") == 0) {
        band_bridge_init_default_party(b);
        const char *hn = eng_json_get_str(root, "hero_name", "");
        if (hn[0] && b->roster.count > 0) snprintf(b->roster.members[0].name, 48, "%s", hn);
        ok = true;
    } else if (strcmp(cmd, "recruit") == 0) {
        band_char_spec_t sp;
        memset(&sp, 0, sizeof(sp));
        snprintf(sp.name, sizeof(sp.name), "%s", eng_json_get_str(root, "name", "Recruit"));
        snprintf(sp.description, sizeof(sp.description), "%s", eng_json_get_str(root, "description", "Hired sword"));
        snprintf(sp.personality, sizeof(sp.personality), "%s", eng_json_get_str(root, "personality", "Pragmatic mercenary"));
        snprintf(sp.voice_style, sizeof(sp.voice_style), "%s", eng_json_get_str(root, "voice_style", "Direct"));
        snprintf(sp.preset_id, sizeof(sp.preset_id), "%s", eng_json_get_str(root, "preset_id", "knight"));
        sp.daily_wage = (int)eng_json_get_num(root, "daily_wage", 5.0);
        sp.level = (int)eng_json_get_num(root, "level", 1.0);
        band_archetype_from_str(eng_json_get_str(root, "archetype", "Knight"), &sp.archetype);
        const eng_json_val_t *st = eng_json_get(root, "stats");
        int def[7] = { 12, 11, 11, 12, 12, 12, 10 };
        memcpy(sp.stats, def, sizeof(def));
        if (st && st->type == ENG_JSON_ARR && st->u.arr.len == BAND_STAT_COUNT) {
            for (int i = 0; i < BAND_STAT_COUNT; i++) {
                if (st->u.arr.items[i] && st->u.arr.items[i]->type == ENG_JSON_NUM) {
                    sp.stats[i] = (int)st->u.arr.items[i]->u.nval;
                }
            }
        }
        band_char_t nc;
        if (band_rules_create_char(&sp, &nc, msg, sizeof(msg))) {
            int idx = band_roster_add(&b->roster, &nc, msg, sizeof(msg));
            if (idx >= 0) {
                ok = true;
                snprintf(msg, sizeof(msg), "Recruited %s (#%d)", nc.name, idx);
                band_bridge_push_log(b, nc.name, BAND_EMO_INTEREST, "", "Joined the Band.", false);
                band_bridge_queue_sfx(b, BAND_SFX_GOLD);
            }
        }
    } else if (strcmp(cmd, "dismiss") == 0) {
        int midx = (int)eng_json_get_num(root, "member_idx", -1.0);
        ok = band_roster_remove(&b->roster, midx, msg, sizeof(msg));
    } else if (strcmp(cmd, "swap_slot") == 0) {
        if (b->in_combat) {
            snprintf(msg, sizeof(msg), "Cannot swap formation during combat");
        } else {
            int slot = (int)eng_json_get_num(root, "slot_idx", -1.0);
            int midx = (int)eng_json_get_num(root, "member_idx", -1.0);
            ok = band_roster_set_active_slot(&b->roster, slot, midx, msg, sizeof(msg));
        }
    } else if (strcmp(cmd, "equip_best") == 0) {
        int midx = (int)eng_json_get_num(root, "member_idx", 0.0);
        if (midx >= 0 && (size_t)midx < b->roster.count) {
            int bag_i = band_decision_pick_equipment(&b->roster.members[midx]);
            if (bag_i >= 0) ok = band_roster_equip_from_bag(&b->roster, midx, bag_i, msg, sizeof(msg));
            else snprintf(msg, sizeof(msg), "No upgrade in bag");
        }
    } else if (strcmp(cmd, "camp_rest") == 0 || strcmp(cmd, "travel_day") == 0) {
        if (b->in_combat) {
            snprintf(msg, sizeof(msg), "Cannot camp during combat");
        } else {
            bool is_camp = (strcmp(cmd, "camp_rest") == 0);
            band_day_report_t rep;
            band_roster_advance_day(&b->roster, is_camp, &rep);
            snprintf(msg, sizeof(msg), "Day %d: ate %d rations, paid %d gold, %d hungry, %d deserted",
                     b->roster.day, rep.rations_consumed, rep.gold_paid, rep.hungry_members, rep.deserted_count);
            band_bridge_push_log(b, "Camp", BAND_EMO_CALMNESS, "", msg, true);
            if (b->roster.count > 1) {
                band_emo_event_t ev = rep.hungry_members > 0
                                          ? BAND_EMO_EVT_HUNGRY
                                          : (rep.unpaid_members > 0 ? BAND_EMO_EVT_UNPAID : BAND_EMO_EVT_CAMP_REST);
                band_bridge_trigger_companion_speech(b, 1, ev, BAND_COMPLY_HEED, "");
            }
            band_bridge_queue_sfx(b, BAND_SFX_CAMP);
            ok = true;
        }
    } else if (strcmp(cmd, "buy_rations") == 0) {
        int qty = (int)eng_json_get_num(root, "qty", 10.0);
        int cost = ((qty + 9) / 10) * 15;
        if (qty > 0 && b->roster.gold >= cost) {
            b->roster.gold -= cost;
            b->roster.rations += qty;
            ok = true;
            snprintf(msg, sizeof(msg), "Bought %d rations for %d gold", qty, cost);
            band_bridge_queue_sfx(b, BAND_SFX_GOLD);
        } else {
            snprintf(msg, sizeof(msg), "Insufficient gold");
        }
    } else if (strcmp(cmd, "start_combat") == 0) {
        const eng_json_val_t *arr = eng_json_get(root, "enemies");
        band_enemy_t foes[BAND_MAX_ENEMIES];
        int fn = 0;
        memset(foes, 0, sizeof(foes));
        if (arr && arr->type == ENG_JSON_ARR) {
            for (size_t i = 0; i < arr->u.arr.len && fn < BAND_MAX_ENEMIES; i++) {
                const eng_json_val_t *eo = arr->u.arr.items[i];
                if (!eo || eo->type != ENG_JSON_OBJ) continue;
                snprintf(foes[fn].name, sizeof(foes[fn].name), "%s", eng_json_get_str(eo, "name", "Raider"));
                int hp = (int)eng_json_get_num(eo, "hp", 20.0);
                foes[fn].max_hp = hp > 0 ? hp : 20;
                foes[fn].hp = foes[fn].max_hp;
                foes[fn].attack = (int)eng_json_get_num(eo, "attack", 6.0);
                foes[fn].ac = (int)eng_json_get_num(eo, "ac", 4.0);
                foes[fn].speed = (int)eng_json_get_num(eo, "speed", 10.0);
                foes[fn].xp_reward = (int)eng_json_get_num(eo, "xp", 20.0);
                foes[fn].gold_reward = (int)eng_json_get_num(eo, "gold", 10.0);
                foes[fn].can_poison = eng_json_get_bool(eo, "can_poison", false);
                foes[fn].alive = true;
                fn++;
            }
        }
        uint64_t seed = (uint64_t)eng_json_get_num(root, "seed", (double)b->world_seed + 1.0);
        if (band_combat_start(&b->combat, &b->roster, foes, fn, seed)) {
            b->in_combat = true;
            ok = true;
            snprintf(msg, sizeof(msg), "Combat started vs %d foes", fn);
            band_bridge_push_log(b, "Combat", BAND_EMO_SURPRISE, "", msg, true);
        } else {
            snprintf(msg, sizeof(msg), "Failed to start combat");
        }
    } else if (strcmp(cmd, "player_action") == 0) {
        band_action_t act = { BAND_ACT_GUARD, 0, 0, -1 };
        if (parse_action_name(eng_json_get_str(root, "action", ""), &act.kind)) {
            act.target_idx = (int)eng_json_get_num(root, "target_idx", 0.0);
            act.spell_id = (uint16_t)eng_json_get_num(root, "spell_id", 0.0);
            act.bag_idx = (int)eng_json_get_num(root, "bag_idx", -1.0);
            ok = band_bridge_submit_player_action(b, &act, msg, sizeof(msg));
        } else {
            snprintf(msg, sizeof(msg), "Unknown player action");
        }
    } else if (strcmp(cmd, "set_suggestion") == 0) {
        band_suggestion_kind_t sk = BAND_SUG_NONE;
        if (parse_suggestion_str(eng_json_get_str(root, "kind", "none"), &sk)) {
            b->suggestion.kind = sk;
            b->suggestion.target_idx = (int)eng_json_get_num(root, "target_idx", 0.0);
            ok = true;
            if (b->roster.count > 1) {
                band_comply_t comp = band_decision_eval_suggestion(&b->roster.members[1], &b->suggestion);
                band_bridge_trigger_companion_speech(b, 1, BAND_EMO_EVT_DISCOVERY, comp,
                                                     eng_json_get_str(root, "kind", "tactic"));
            }
        }
    } else if (strcmp(cmd, "chat_companion") == 0) {
        int midx = (int)eng_json_get_num(root, "member_idx", 1.0);
        const char *text = eng_json_get_str(root, "message", "Report status.");
        ok = band_bridge_trigger_companion_speech(b, midx, BAND_EMO_EVT_CAMP_REST, BAND_COMPLY_HEED, text);
    } else if (strcmp(cmd, "export_card") == 0) {
        int midx = (int)eng_json_get_num(root, "member_idx", 0.0);
        const char *path = eng_json_get_str(root, "path", "");
        if (midx >= 0 && (size_t)midx < b->roster.count && path[0]) {
            ok = band_char_save_card_file(path, &b->roster.members[midx], NULL, 0u, NULL, 0u, NULL, 0u, msg, sizeof(msg));
        }
    } else if (strcmp(cmd, "import_card") == 0) {
        const char *path = eng_json_get_str(root, "path", "");
        band_char_card_t card;
        if (path[0] && band_char_load_card_file(path, &card, msg, sizeof(msg))) {
            card.ch.is_player = false;
            int idx = band_roster_add(&b->roster, &card.ch, msg, sizeof(msg));
            ok = (idx >= 0);
            if (ok) snprintf(msg, sizeof(msg), "Imported %s", card.ch.name);
            band_char_card_free(&card);
        }
    } else if (strcmp(cmd, "sync_world") == 0) {
        snprintf(b->zone, sizeof(b->zone), "%s", eng_json_get_str(root, "zone", b->zone));
        b->world_seed = (uint64_t)eng_json_get_num(root, "seed", (double)b->world_seed);
        b->sector = (int)eng_json_get_num(root, "sector", (double)b->sector);
        b->tile_x = (int)eng_json_get_num(root, "tile_x", (double)b->tile_x);
        b->tile_z = (int)eng_json_get_num(root, "tile_z", (double)b->tile_z);
        b->facing = (int)eng_json_get_num(root, "facing", (double)b->facing);
        snprintf(b->world_name, sizeof(b->world_name), "%s", eng_json_get_str(root, "world_name", b->world_name));
        snprintf(b->quest_title, sizeof(b->quest_title), "%s", eng_json_get_str(root, "quest_title", b->quest_title));
        b->quest_act = (int)eng_json_get_num(root, "quest_act", (double)b->quest_act);
        ok = true;
    } else if (strcmp(cmd, "ai_step") == 0) {
        step_combat_ai_once(b);
        ok = true;
    } else {
        snprintf(msg, sizeof(msg), "Unknown command '%s'", cmd);
    }

    if (out_reply && cap > 0) snprintf(out_reply, cap, "%s", msg);
    eng_arena_destroy(&ar);
    return ok;
}

static void push_lua_state_mirror(band_bridge_t *b, eng_runtime_t *rt) {
    char buf[2048];
    size_t pos = 0u;
    int actor = b->in_combat ? band_combat_current_actor(&b->combat) : -1;
    pos += (size_t)snprintf(buf + pos, sizeof(buf) - pos,
                            "game.state._band_state = { gold=%d, rations=%d, day=%d, roster_count=%zu, "
                            "active_count=%d, in_combat=%s, combat_phase=%d, current_actor=%d, sim_fx=",
                            b->roster.gold, b->roster.rations, b->roster.day, b->roster.count,
                            band_roster_active_count(&b->roster),
                            b->in_combat ? "true" : "false", (int)b->combat.phase, actor);
    append_lua_escaped(buf, sizeof(buf), &pos, b->pending_sim_fx);
    pos += (size_t)snprintf(buf + pos, sizeof(buf) - pos, ", party={");
    for (int s = 0; s < BAND_ACTIVE_SLOTS && pos + 96 < sizeof(buf); s++) {
        const band_char_t *c = band_roster_active_char_const(&b->roster, s);
        if (s > 0) pos += (size_t)snprintf(buf + pos, sizeof(buf) - pos, ",");
        if (c) {
            pos += (size_t)snprintf(buf + pos, sizeof(buf) - pos, "{hp=%d,max_hp=%d,sp=%d,max_sp=%d,name=",
                                    c->hp, c->max_hp, c->sp, c->max_sp);
            append_lua_escaped(buf, sizeof(buf), &pos, c->name);
            pos += (size_t)snprintf(buf + pos, sizeof(buf) - pos, "}");
        } else {
            pos += (size_t)snprintf(buf + pos, sizeof(buf) - pos, "false");
        }
    }
    pos += (size_t)snprintf(buf + pos, sizeof(buf) - pos, "} }");
    b->pending_sim_fx[0] = '\0';
    eng_runtime_exec_lua(rt, "band_state_sync", buf, NULL, 0);
}

void band_bridge_step(band_bridge_t *b, eng_runtime_t *rt, float dt) {
    if (!b) return;

    if (b->http && b->pending_decision_req != 0u) {
        band_http_resp_t resp;
        if (band_http_poll(b->http, b->pending_decision_req, &resp)) {
            b->pending_decision_req = 0u;
            char txt[1024] = {0};
            const band_provider_cfg_t *prov = band_ai_registry_find_const(&b->ai_reg, b->ai_cfg.decision_provider);
            if (resp.ok && resp.body && prov && band_ai_parse_chat_resp(prov->adapter, resp.body, txt, sizeof(txt))) {
                execute_ai_slot_decision(b, b->pending_decision_slot, txt);
            } else {
                execute_ai_slot_decision(b, b->pending_decision_slot, NULL);
            }
            band_http_resp_free(&resp);
        }
    }

    if (b->http && b->pending_lang_req != 0u) {
        band_http_resp_t resp;
        if (band_http_poll(b->http, b->pending_lang_req, &resp)) {
            b->pending_lang_req = 0u;
            band_char_t *c = (b->pending_lang_member >= 0 && (size_t)b->pending_lang_member < b->roster.count)
                                 ? &b->roster.members[b->pending_lang_member] : NULL;
            const band_provider_cfg_t *prov = band_ai_registry_find_const(&b->ai_reg, b->ai_cfg.language_provider);
            char txt[1024] = {0};
            band_lang_reply_t lr;
            if (c && resp.ok && resp.body && prov && band_ai_parse_chat_resp(prov->adapter, resp.body, txt, sizeof(txt))) {
                band_ai_parse_language_reply(txt, &lr);
            } else {
                band_ai_offline_language_reply(c, b->pending_lang_evt, b->pending_lang_comply, &lr);
            }
            band_http_resp_free(&resp);
            if (c) {
                c->emotion = lr.emotion;
                if (lr.memory_note[0]) band_roster_add_memory(c, lr.memory_note);
                band_bridge_push_log(b, c->name, lr.emotion, lr.thought, lr.speech, false);
            }
        }
    }

    if (b->portrait_job.active && b->http) {
        band_portrait_job_poll(&b->portrait_job, b->http);
    }

    if (b->in_combat && b->combat.phase == BAND_COMBAT_ACTIVE && b->pending_decision_req == 0u) {
        int actor = band_combat_current_actor(&b->combat);
        if (actor != 0 && actor >= 0) {
            if (b->headless_fast) {
                step_combat_ai_once(b);
            } else {
                b->ai_turn_timer += dt;
                if (b->ai_turn_timer >= 0.22f) {
                    b->ai_turn_timer = 0.0f;
                    step_combat_ai_once(b);
                }
            }
        }
    }

    if (rt) {
        char outbox[8192] = {0};
        static const char *K_DRAIN =
            "local s = game and game.state\n"
            "if not s or not s._band_outbox or #s._band_outbox == 0 then return '' end\n"
            "local out = table.concat(s._band_outbox, '\\n')\n"
            "s._band_outbox = {}\n"
            "return out";
        if (eng_runtime_exec_lua(rt, "band_drain", K_DRAIN, outbox, sizeof(outbox)) && outbox[0]) {
            char *line = outbox;
            while (line && *line) {
                char *nl = strchr(line, '\n');
                if (nl) *nl++ = '\0';
                if (*line) band_bridge_process_cmd_json(b, line, NULL, 0);
                line = nl;
            }
        }
        push_lua_state_mirror(b, rt);
        eng_audio_t *aud = eng_runtime_audio(rt);
        for (int i = 0; i < b->sfx_queue_count; i++) {
            uint32_t cid = b->sfx_clips[b->sfx_queue[i]];
            if (aud && cid > 0u) {
                eng_voice_desc_t vd = eng_voice_default_desc(cid);
                eng_audio_play(aud, &vd);
            }
        }
        b->sfx_queue_count = 0;
    }
}

char *band_bridge_build_state_json(const band_bridge_t *b) {
    if (!b) return NULL;
    size_t cap = 2048u;
    char *out = (char *)malloc(cap);
    if (!out) return NULL;
    int actor = b->in_combat ? band_combat_current_actor(&b->combat) : -1;
    snprintf(out, cap,
             "{\"gold\":%d,\"rations\":%d,\"day\":%d,\"roster_count\":%zu,\"active_count\":%d,"
             "\"in_combat\":%s,\"combat_phase\":%d,\"current_actor\":%d,\"zone\":\"%s\","
             "\"sector\":%d,\"tile_x\":%d,\"tile_z\":%d,\"facing\":%d}",
             b->roster.gold, b->roster.rations, b->roster.day, b->roster.count,
             band_roster_active_count(&b->roster),
             b->in_combat ? "true" : "false", (int)b->combat.phase, actor,
             b->zone, b->sector, b->tile_x, b->tile_z, b->facing);
    return out;
}
