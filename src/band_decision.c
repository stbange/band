#include "band_decision.h"
#include "engine/eng_mem.h"
#include "engine/eng_serde.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

band_comply_t band_decision_eval_suggestion(const band_char_t *c, const band_suggestion_t *sug) {
    if (!c || !sug || sug->kind == BAND_SUG_NONE) return BAND_COMPLY_HEED;

    float hp_frac = (c->max_hp > 0) ? ((float)c->hp / (float)c->max_hp) : 1.0f;
    float base = 0.40f * ((float)c->morale / 100.0f) +
                 0.35f * ((float)c->trust / 100.0f) +
                 0.25f * c->discipline;

    if (sug->kind == BAND_SUG_AGGRESSIVE && hp_frac < 0.30f && c->courage < 0.70f) {
        base -= 0.45f;
    } else if (sug->kind == BAND_SUG_FLEE && c->courage > 0.85f && hp_frac > 0.60f) {
        base -= 0.30f;
    } else if (sug->kind == BAND_SUG_CONSERVE_SP && c->sp < c->max_sp / 2) {
        base += 0.15f;
    }

    if (base >= 0.48f) return BAND_COMPLY_HEED;
    if (base >= 0.30f) return BAND_COMPLY_DEBATE;
    return BAND_COMPLY_REFUSE;
}

static float score_action(const band_combat_t *cb, int actor_slot, const band_action_t *a,
                          const band_suggestion_t *sug, band_comply_t comply) {
    const band_char_t *c = band_roster_active_char_const(cb->roster, actor_slot);
    if (!c || !a) return -1000.0f;

    float hp_frac = (c->max_hp > 0) ? ((float)c->hp / (float)c->max_hp) : 1.0f;
    float s = 0.0f;

    switch (a->kind) {
    case BAND_ACT_ATTACK_MELEE: {
        const band_enemy_t *en = &cb->enemies[a->target_idx];
        s = 24.0f + (float)c->melee.power + (float)c->stats[BAND_STAT_MIGHT] * 0.4f;
        if (en->hp <= c->melee.power + 6) s += 16.0f;
        if (c->back_row) s -= 6.0f;
        break;
    }
    case BAND_ACT_ATTACK_RANGED: {
        const band_enemy_t *en = &cb->enemies[a->target_idx];
        s = 23.0f + (float)c->ranged.power + (float)c->stats[BAND_STAT_ACCURACY] * 0.4f;
        if (c->back_row) s += 6.0f;
        if (en->hp <= c->ranged.power + 6) s += 15.0f;
        break;
    }
    case BAND_ACT_CAST_SPELL: {
        const band_spell_t *sp = band_rules_spell_by_id(a->spell_id);
        if (!sp) return -100.0f;
        if (sp->is_heal || sp->is_cure) {
            const band_char_t *ally = band_roster_active_char_const(cb->roster, a->target_idx);
            float ally_hp = (ally && ally->max_hp > 0) ? ((float)ally->hp / (float)ally->max_hp) : 1.0f;
            s = 8.0f;
            if (ally_hp < 0.45f) s += 50.0f * (0.5f + c->altruism);
            if (sp->is_cure && ally && (ally->conditions & BAND_COND_POISONED)) s += 40.0f;
        } else {
            s = 26.0f + (float)sp->power + (float)c->stats[BAND_STAT_INTELLECT] * 0.45f;
            if (sp->aoe) s += 10.0f * (float)cb->enemy_count;
            if (sug && sug->kind == BAND_SUG_CONSERVE_SP && comply != BAND_COMPLY_REFUSE) s -= 25.0f;
        }
        break;
    }
    case BAND_ACT_SWAP_WEAPON:
        s = 4.0f;
        if (c->back_row && !c->using_ranged && c->ranged.kind == BAND_ITEM_WEAPON_RANGED) s = 28.0f;
        break;
    case BAND_ACT_USE_POTION: {
        band_item_kind_t k = c->bag[a->bag_idx].kind;
        if (k == BAND_ITEM_POTION_HP) {
            s = (hp_frac < 0.40f) ? (52.0f - hp_frac * 40.0f) : 2.0f;
        } else if (k == BAND_ITEM_POTION_CURE) {
            s = (c->conditions & BAND_COND_POISONED) ? 46.0f : 1.0f;
        } else {
            s = (c->max_sp > 0 && c->sp < c->max_sp / 4) ? 30.0f : 1.0f;
        }
        break;
    }
    case BAND_ACT_GUARD:
        s = (hp_frac < 0.35f) ? 32.0f * (1.2f - c->courage) : 5.0f;
        break;
    case BAND_ACT_REPOSITION:
        s = (c->archetype == BAND_ARCH_SORCERER || c->archetype == BAND_ARCH_CLERIC) && !c->back_row ? 22.0f : 3.0f;
        break;
    case BAND_ACT_FLEE:
        s = (hp_frac < 0.15f && c->courage < 0.40f) ? 38.0f : -20.0f;
        break;
    }

    if (sug && comply != BAND_COMPLY_REFUSE) {
        float w = (comply == BAND_COMPLY_HEED) ? 18.0f : 8.0f;
        if (sug->kind == BAND_SUG_AGGRESSIVE &&
            (a->kind == BAND_ACT_ATTACK_MELEE || a->kind == BAND_ACT_ATTACK_RANGED ||
             (a->kind == BAND_ACT_CAST_SPELL && a->spell_id != 5 && a->spell_id != 6))) s += w;
        else if (sug->kind == BAND_SUG_DEFENSIVE &&
                 (a->kind == BAND_ACT_GUARD || a->kind == BAND_ACT_REPOSITION)) s += w;
        else if (sug->kind == BAND_SUG_HEAL &&
                 (a->kind == BAND_ACT_USE_POTION ||
                  (a->kind == BAND_ACT_CAST_SPELL && (a->spell_id == 5 || a->spell_id == 6)))) s += w;
        else if (sug->kind == BAND_SUG_FOCUS_TARGET &&
                 (a->kind == BAND_ACT_ATTACK_MELEE || a->kind == BAND_ACT_ATTACK_RANGED ||
                  a->kind == BAND_ACT_CAST_SPELL) &&
                 a->target_idx == sug->target_idx) s += w;
        else if (sug->kind == BAND_SUG_FLEE && a->kind == BAND_ACT_FLEE) s += w + 30.0f;
    }
    return s;
}

bool band_decision_choose_local(const band_combat_t *cb, int actor_slot, const band_suggestion_t *sug,
                                band_decision_out_t *out) {
    if (!cb || !out) return false;
    band_legal_actions_t legal;
    band_combat_enumerate_legal(cb, actor_slot, &legal);
    if (legal.count == 0) return false;

    const band_char_t *c = band_roster_active_char_const(cb->roster, actor_slot);
    band_comply_t comply = band_decision_eval_suggestion(c, sug);

    int best_idx = 0;
    float best_score = -1e9f;
    for (int i = 0; i < legal.count; i++) {
        float sc = score_action(cb, actor_slot, &legal.items[i], sug, comply);
        if (sc > best_score) {
            best_score = sc;
            best_idx = i;
        }
    }

    memset(out, 0, sizeof(*out));
    out->action = legal.items[best_idx];
    out->comply = comply;
    out->score = best_score;
    out->used_fallback = false;
    snprintf(out->reason, sizeof(out->reason), "local tactical score %.1f", best_score);
    return true;
}

static float item_equip_score(const band_char_t *c, const band_item_t *it) {
    if (!it || it->kind == BAND_ITEM_NONE) return -1.0f;
    if (it->allowed_arch_mask != 0u && !(it->allowed_arch_mask & (1u << (uint32_t)c->archetype))) return -1.0f;
    if (it->kind == BAND_ITEM_WEAPON_MELEE) {
        float w = (float)it->power * 2.0f + (float)it->value * 0.05f;
        if (c->archetype == BAND_ARCH_KNIGHT || c->archetype == BAND_ARCH_PALADIN) w *= 1.25f;
        return w;
    }
    if (it->kind == BAND_ITEM_WEAPON_RANGED) {
        float w = (float)it->power * 2.0f + (float)it->value * 0.05f;
        if (c->archetype == BAND_ARCH_ARCHER) w *= 1.35f;
        return w;
    }
    if (it->kind == BAND_ITEM_ARMOR) {
        float res_sum = 0.0f;
        for (int i = 0; i < BAND_CHAN_COUNT; i++) res_sum += (float)it->resist[i];
        return (float)it->ac_bonus * 3.0f + res_sum * 0.25f;
    }
    return -1.0f;
}

int band_decision_pick_equipment(const band_char_t *c) {
    if (!c) return -1;
    int best_bag = -1;
    float best_gain = 0.01f;
    for (int i = 0; i < c->bag_count; i++) {
        const band_item_t *cand = &c->bag[i];
        const band_item_t *cur = NULL;
        if (cand->kind == BAND_ITEM_WEAPON_MELEE) cur = &c->melee;
        else if (cand->kind == BAND_ITEM_WEAPON_RANGED) cur = &c->ranged;
        else if (cand->kind == BAND_ITEM_ARMOR) cur = &c->armor;
        if (!cur) continue;

        float sc_new = item_equip_score(c, cand);
        float sc_cur = item_equip_score(c, cur);
        if (sc_new > sc_cur && (sc_new - sc_cur) > best_gain) {
            best_gain = sc_new - sc_cur;
            best_bag = i;
        }
    }
    return best_bag;
}

static bool parse_action_kind_str(const char *s, band_action_kind_t *out) {
    if (!s || !s[0]) return false;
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

static const char *find_json_object_span(const char *text, size_t *out_len) {
    if (!text) return NULL;
    const char *start = strchr(text, '{');
    if (!start) return NULL;
    int depth = 0;
    bool in_str = false;
    for (const char *p = start; *p; p++) {
        if (in_str) {
            if (*p == '\\' && p[1]) { p++; continue; }
            if (*p == '"') in_str = false;
        } else {
            if (*p == '"') in_str = true;
            else if (*p == '{') depth++;
            else if (*p == '}' && --depth == 0) {
                if (out_len) *out_len = (size_t)(p - start + 1);
                return start;
            }
        }
    }
    return NULL;
}

bool band_decision_parse_and_validate(const band_combat_t *cb, int actor_slot, const char *llm_text,
                                      const band_suggestion_t *sug, band_decision_out_t *out) {
    if (!cb || !out) return false;
    band_legal_actions_t legal;
    band_combat_enumerate_legal(cb, actor_slot, &legal);
    if (legal.count == 0) return false;

    size_t span_len = 0;
    const char *span = find_json_object_span(llm_text, &span_len);
    if (span && span_len < 4096u) {
        char json_buf[4096];
        memcpy(json_buf, span, span_len);
        json_buf[span_len] = '\0';

        uint8_t arena_mem[16384];
        eng_arena_t ar;
        eng_arena_init_buffer(&ar, arena_mem, sizeof(arena_mem));
        char jerr[128] = {0};
        eng_json_val_t *root = eng_json_parse(&ar, json_buf, jerr, sizeof(jerr));
        if (root && root->type == ENG_JSON_OBJ) {
            band_action_t cand = { BAND_ACT_GUARD, actor_slot, 0, -1 };
            bool have_cand = false;

            const eng_json_val_t *aid = eng_json_get(root, "action_id");
            if (aid && aid->type == ENG_JSON_NUM) {
                int idx = (int)aid->u.nval;
                if (idx >= 0 && idx < legal.count) {
                    cand = legal.items[idx];
                    have_cand = true;
                }
            } else {
                const char *kstr = eng_json_get_str(root, "action", "");
                if (parse_action_kind_str(kstr, &cand.kind)) {
                    cand.target_idx = (int)eng_json_get_num(root, "target_idx", (double)actor_slot);
                    cand.spell_id = (uint16_t)eng_json_get_num(root, "spell_id", 0.0);
                    cand.bag_idx = (int)eng_json_get_num(root, "bag_idx", -1.0);
                    have_cand = true;
                }
            }

            if (have_cand && band_combat_validate_action(cb, actor_slot, &cand, NULL, 0)) {
                const band_char_t *c = band_roster_active_char_const(cb->roster, actor_slot);
                memset(out, 0, sizeof(*out));
                out->action = cand;
                out->comply = band_decision_eval_suggestion(c, sug);
                out->used_fallback = false;
                out->score = 1.0f;
                snprintf(out->reason, sizeof(out->reason), "%s",
                         eng_json_get_str(root, "reason", "decision model choice"));
                return true;
            }
        }
    }

    if (!band_decision_choose_local(cb, actor_slot, sug, out)) return false;
    out->used_fallback = true;
    snprintf(out->reason, sizeof(out->reason), "local fallback (invalid LLM decision)");
    return true;
}
