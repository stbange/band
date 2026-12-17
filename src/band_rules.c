#include "band_rules.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *K_STAT_NAMES[BAND_STAT_COUNT] = {
    "Might", "Intellect", "Personality", "Endurance", "Accuracy", "Speed", "Luck"
};

static const char *K_ARCH_NAMES[BAND_ARCH_COUNT] = {
    "Knight", "Paladin", "Archer", "Cleric", "Sorcerer", "Rogue"
};

static const band_spell_t K_SPELLS[] = {
    { 1, "Fire Bolt",    4, 16, BAND_CHAN_FIRE,      false, false, false, "fire" },
    { 2, "Frost Shard",  4, 15, BAND_CHAN_COLD,      false, false, false, "ice" },
    { 3, "Chain Spark",  6, 18, BAND_CHAN_LIGHTNING, false, false, false, "voltage" },
    { 4, "Acid Mist",    5, 14, BAND_CHAN_ACID,      false, false, false, "acid" },
    { 5, "Heal Light",   4, 18, BAND_CHAN_DIVINE,    true,  false, false, "heal" },
    { 6, "Cure Poison",  5,  8, BAND_CHAN_DIVINE,    true,  true,  false, "cleanse" },
    { 7, "Mass Flame",  10, 14, BAND_CHAN_FIRE,      false, false, true,  "fire" },
    { 8, "Bless Shield", 5, 12, BAND_CHAN_DIVINE,    true,  false, false, "bless" }
};

static int clamp_int(int v, int lo, int hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static bool char_is_incapacitated(const band_char_t *c) {
    if (!c) return true;
    return (c->conditions & (BAND_COND_DEAD | BAND_COND_UNCONSCIOUS | BAND_COND_ASLEEP)) != 0u || c->hp <= 0;
}

const char *band_stat_name(band_stat_t s) {
    if ((int)s < 0 || (int)s >= BAND_STAT_COUNT) return "Unknown";
    return K_STAT_NAMES[(int)s];
}

const char *band_archetype_name(band_archetype_t a) {
    if ((int)a < 0 || (int)a >= BAND_ARCH_COUNT) return K_ARCH_NAMES[0];
    return K_ARCH_NAMES[(int)a];
}

bool band_archetype_from_str(const char *s, band_archetype_t *out) {
    if (!s || !s[0]) return false;
    char low[24];
    size_t n = 0;
    for (size_t i = 0; s[i] && n + 1 < sizeof(low); i++) {
        low[n++] = (char)tolower((unsigned char)s[i]);
    }
    low[n] = '\0';
    for (int i = 0; i < BAND_ARCH_COUNT; i++) {
        char k[24];
        size_t j = 0;
        for (; K_ARCH_NAMES[i][j] && j + 1 < sizeof(k); j++) {
            k[j] = (char)tolower((unsigned char)K_ARCH_NAMES[i][j]);
        }
        k[j] = '\0';
        if (strcmp(low, k) == 0) {
            if (out) *out = (band_archetype_t)i;
            return true;
        }
    }
    return false;
}

const band_spell_t *band_rules_spell_by_id(uint16_t id) {
    size_t n = sizeof(K_SPELLS) / sizeof(K_SPELLS[0]);
    for (size_t i = 0; i < n; i++) {
        if (K_SPELLS[i].id == id) return &K_SPELLS[i];
    }
    return NULL;
}

const band_spell_t *band_rules_spells(size_t *out_count) {
    if (out_count) *out_count = sizeof(K_SPELLS) / sizeof(K_SPELLS[0]);
    return K_SPELLS;
}

int band_rules_calc_ac(const band_char_t *c) {
    if (!c) return 0;
    int ac = 4 + (c->stats[BAND_STAT_SPEED] - 10) / 3 + c->armor.ac_bonus;
    if (c->guarding) ac += 4;
    return clamp_int(ac, 0, 99);
}

bool band_rules_validate_point_buy(const int stats[BAND_STAT_COUNT], int level, char *err, size_t cap) {
    if (!stats || level < 1 || level > 50) {
        if (err && cap > 0) snprintf(err, cap, "Invalid level or stats array");
        return false;
    }
    int sum = 0;
    int max_single = (level == 1) ? BAND_STAT_MAX_CREATE : BAND_STAT_HARD_CAP;
    for (int i = 0; i < BAND_STAT_COUNT; i++) {
        if (stats[i] < BAND_STAT_MIN || stats[i] > max_single) {
            if (err && cap > 0) {
                snprintf(err, cap, "Stat %s (%d) outside [%d, %d]",
                         K_STAT_NAMES[i], stats[i], BAND_STAT_MIN, max_single);
            }
            return false;
        }
        sum += stats[i];
    }
    int max_budget = BAND_POINT_BUY_BUDGET + (level - 1) * BAND_POINTS_PER_LEVEL;
    if (sum > max_budget) {
        if (err && cap > 0) {
            snprintf(err, cap, "Point-buy total %d exceeds budget %d (over by %d)",
                     sum, max_budget, sum - max_budget);
        }
        return false;
    }
    return true;
}

void band_rules_recompute_derived(band_char_t *c) {
    if (!c) return;
    int hp_base = 12;
    int sp_mult = 0;
    switch (c->archetype) {
    case BAND_ARCH_KNIGHT:   hp_base = 18; sp_mult = 0; break;
    case BAND_ARCH_PALADIN:  hp_base = 15; sp_mult = 1; break;
    case BAND_ARCH_ARCHER:   hp_base = 13; sp_mult = 1; break;
    case BAND_ARCH_CLERIC:   hp_base = 12; sp_mult = 2; break;
    case BAND_ARCH_SORCERER: hp_base = 9;  sp_mult = 3; break;
    case BAND_ARCH_ROGUE:    hp_base = 13; sp_mult = 0; break;
    default: break;
    }
    c->max_hp = clamp_int(hp_base + c->stats[BAND_STAT_ENDURANCE] + (c->level - 1) * (hp_base / 3 + 2), 10, 9999);
    int mind = (c->archetype == BAND_ARCH_CLERIC || c->archetype == BAND_ARCH_PALADIN)
                   ? c->stats[BAND_STAT_PERSONALITY]
                   : c->stats[BAND_STAT_INTELLECT];
    c->max_sp = clamp_int(sp_mult * (mind + c->level * 2), 0, 9999);
    if (c->hp <= 0 && !(c->conditions & (BAND_COND_DEAD | BAND_COND_UNCONSCIOUS))) c->hp = c->max_hp;
    if (c->hp > c->max_hp) c->hp = c->max_hp;
    if (c->sp > c->max_sp) c->sp = c->max_sp;
    if (c->sp < 0) c->sp = 0;
}

bool band_rules_validate_char(const band_char_t *c, char *err, size_t cap) {
    if (!c || !c->name[0]) {
        if (err && cap > 0) snprintf(err, cap, "Character missing name");
        return false;
    }
    if ((int)c->archetype < 0 || (int)c->archetype >= BAND_ARCH_COUNT) {
        if (err && cap > 0) snprintf(err, cap, "Invalid archetype");
        return false;
    }
    if (!band_rules_validate_point_buy(c->stats, c->level, err, cap)) return false;
    if (c->bag_count < 0 || c->bag_count > BAND_MAX_BAG ||
        c->spell_count < 0 || c->spell_count > BAND_MAX_SPELLS) {
        if (err && cap > 0) snprintf(err, cap, "Invalid inventory or spell count");
        return false;
    }
    for (int i = 0; i < c->spell_count; i++) {
        if (!band_rules_spell_by_id(c->spell_ids[i])) {
            if (err && cap > 0) snprintf(err, cap, "Unknown spell id %u", (unsigned)c->spell_ids[i]);
            return false;
        }
    }
    return true;
}

static void assign_default_kit(band_char_t *c) {
    memset(&c->melee, 0, sizeof(c->melee));
    memset(&c->ranged, 0, sizeof(c->ranged));
    memset(&c->armor, 0, sizeof(c->armor));

    snprintf(c->melee.name, sizeof(c->melee.name), "Iron Shortsword");
    c->melee.id = 101;
    c->melee.kind = BAND_ITEM_WEAPON_MELEE;
    c->melee.power = 7;
    c->melee.value = 15;
    c->melee.weight = 3.0f;

    snprintf(c->armor.name, sizeof(c->armor.name), "Leather Jerkin");
    c->armor.id = 201;
    c->armor.kind = BAND_ITEM_ARMOR;
    c->armor.ac_bonus = 3;
    c->armor.value = 18;
    c->armor.weight = 6.0f;

    c->spell_count = 0;
    if (c->archetype == BAND_ARCH_ARCHER || c->archetype == BAND_ARCH_ROGUE) {
        snprintf(c->ranged.name, sizeof(c->ranged.name), "Ash Shortbow");
        c->ranged.id = 151;
        c->ranged.kind = BAND_ITEM_WEAPON_RANGED;
        c->ranged.power = 7;
        c->ranged.value = 20;
        c->ranged.weight = 2.0f;
    }
    if (c->archetype == BAND_ARCH_KNIGHT) {
        snprintf(c->melee.name, sizeof(c->melee.name), "Broadblade");
        c->melee.power = 9;
        c->armor.ac_bonus = 5;
    } else if (c->archetype == BAND_ARCH_PALADIN) {
        c->spell_ids[c->spell_count++] = 5;
        c->armor.ac_bonus = 4;
    } else if (c->archetype == BAND_ARCH_ARCHER) {
        c->spell_ids[c->spell_count++] = 2;
    } else if (c->archetype == BAND_ARCH_CLERIC) {
        snprintf(c->melee.name, sizeof(c->melee.name), "Oak Mace");
        c->melee.power = 6;
        c->spell_ids[c->spell_count++] = 5;
        c->spell_ids[c->spell_count++] = 6;
        c->spell_ids[c->spell_count++] = 8;
    } else if (c->archetype == BAND_ARCH_SORCERER) {
        snprintf(c->melee.name, sizeof(c->melee.name), "Runed Staff");
        c->melee.power = 4;
        c->armor.ac_bonus = 1;
        c->spell_ids[c->spell_count++] = 1;
        c->spell_ids[c->spell_count++] = 2;
        c->spell_ids[c->spell_count++] = 3;
        c->spell_ids[c->spell_count++] = 7;
    }
}

bool band_rules_create_char(const band_char_spec_t *spec, band_char_t *out, char *err, size_t cap) {
    if (!spec || !out) return false;
    int lvl = spec->level > 0 ? spec->level : 1;
    if (!spec->name[0]) {
        if (err && cap > 0) snprintf(err, cap, "Character name cannot be empty");
        return false;
    }
    if ((int)spec->archetype < 0 || (int)spec->archetype >= BAND_ARCH_COUNT) {
        if (err && cap > 0) snprintf(err, cap, "Invalid archetype");
        return false;
    }
    if (!band_rules_validate_point_buy(spec->stats, lvl, err, cap)) return false;

    memset(out, 0, sizeof(*out));
    snprintf(out->name, sizeof(out->name), "%s", spec->name);
    snprintf(out->description, sizeof(out->description), "%s", spec->description);
    snprintf(out->personality, sizeof(out->personality), "%s",
             spec->personality[0] ? spec->personality : "Pragmatic mercenary");
    snprintf(out->voice_style, sizeof(out->voice_style), "%s",
             spec->voice_style[0] ? spec->voice_style : "Direct and terse");
    out->archetype = spec->archetype;
    out->level = lvl;
    memcpy(out->stats, spec->stats, sizeof(out->stats));
    out->is_player = spec->is_player;
    out->morale = 75;
    out->trust = spec->is_player ? 100 : 60;
    out->daily_wage = spec->is_player ? 0 : (spec->daily_wage > 0 ? spec->daily_wage : 5);
    out->courage = eng_clampf(spec->courage > 0.0f ? spec->courage : 0.6f, 0.0f, 1.0f);
    out->greed = eng_clampf(spec->greed > 0.0f ? spec->greed : 0.35f, 0.0f, 1.0f);
    out->altruism = eng_clampf(spec->altruism > 0.0f ? spec->altruism : 0.5f, 0.0f, 1.0f);
    out->discipline = eng_clampf(spec->discipline > 0.0f ? spec->discipline : 0.65f, 0.0f, 1.0f);
    out->portrait_mode = spec->portrait_mode;
    snprintf(out->preset_id, sizeof(out->preset_id), "%s",
             spec->preset_id[0] ? spec->preset_id : "knight");
    out->emotion = BAND_EMO_DEFAULT;

    assign_default_kit(out);
    band_rules_recompute_derived(out);
    out->hp = out->max_hp;
    out->sp = out->max_sp;
    return true;
}

void band_roster_init(band_roster_t *r) {
    if (!r) return;
    memset(r, 0, sizeof(*r));
    for (int i = 0; i < BAND_ACTIVE_SLOTS; i++) r->active_slots[i] = -1;
    r->next_uid = 1u;
    r->gold = 50;
    r->rations = 12;
    r->day = 1;
}

void band_roster_destroy(band_roster_t *r) {
    if (!r) return;
    free(r->members);
    memset(r, 0, sizeof(*r));
    for (int i = 0; i < BAND_ACTIVE_SLOTS; i++) r->active_slots[i] = -1;
}

int band_roster_add(band_roster_t *r, const band_char_t *c, char *err, size_t cap) {
    if (!r || !c) return -1;
    if (!band_rules_validate_char(c, err, cap)) return -1;

    if (r->count == r->cap) {
        size_t new_cap = r->cap ? r->cap * 2u : 8u;
        band_char_t *nb = (band_char_t *)realloc(r->members, new_cap * sizeof(band_char_t));
        if (!nb) return -1;
        r->members = nb;
        r->cap = new_cap;
    }

    int idx = (int)r->count++;
    r->members[idx] = *c;
    if (r->members[idx].uid == 0u) r->members[idx].uid = r->next_uid++;
    else if (r->members[idx].uid >= r->next_uid) r->next_uid = r->members[idx].uid + 1u;
    band_rules_recompute_derived(&r->members[idx]);

    if (r->members[idx].is_player && r->active_slots[0] < 0) {
        r->active_slots[0] = idx;
    } else if (!r->members[idx].is_player) {
        for (int s = 1; s < BAND_ACTIVE_SLOTS; s++) {
            if (r->active_slots[s] < 0) {
                r->active_slots[s] = idx;
                break;
            }
        }
    }
    return idx;
}

bool band_roster_remove(band_roster_t *r, int member_idx, char *err, size_t cap) {
    if (!r || member_idx < 0 || (size_t)member_idx >= r->count) {
        if (err && cap > 0) snprintf(err, cap, "Member index out of range");
        return false;
    }
    if (r->members[member_idx].is_player || r->active_slots[0] == member_idx) {
        if (err && cap > 0) snprintf(err, cap, "Cannot remove main player character");
        return false;
    }
    for (int s = 0; s < BAND_ACTIVE_SLOTS; s++) {
        if (r->active_slots[s] == member_idx) r->active_slots[s] = -1;
        else if (r->active_slots[s] > member_idx) r->active_slots[s]--;
    }
    for (size_t i = (size_t)member_idx; i + 1u < r->count; i++) {
        r->members[i] = r->members[i + 1u];
    }
    r->count--;
    return true;
}

bool band_roster_set_active_slot(band_roster_t *r, int slot_idx, int member_idx, char *err, size_t cap) {
    if (!r || slot_idx < 0 || slot_idx >= BAND_ACTIVE_SLOTS) {
        if (err && cap > 0) snprintf(err, cap, "Slot index must be 0..5");
        return false;
    }
    if (member_idx == -1) {
        if (slot_idx == 0) {
            if (err && cap > 0) snprintf(err, cap, "Slot 0 (main character) cannot be cleared");
            return false;
        }
        r->active_slots[slot_idx] = -1;
        return true;
    }
    if (member_idx < 0 || (size_t)member_idx >= r->count) {
        if (err && cap > 0) snprintf(err, cap, "Invalid roster member index");
        return false;
    }
    if (slot_idx == 0 && !r->members[member_idx].is_player) {
        if (err && cap > 0) snprintf(err, cap, "Only the player main character can occupy slot 0");
        return false;
    }
    if (slot_idx > 0 && r->members[member_idx].is_player) {
        if (err && cap > 0) snprintf(err, cap, "Main player character belongs in slot 0");
        return false;
    }
    int prev = r->active_slots[slot_idx];
    for (int s = 0; s < BAND_ACTIVE_SLOTS; s++) {
        if (r->active_slots[s] == member_idx) {
            r->active_slots[s] = prev;
            break;
        }
    }
    r->active_slots[slot_idx] = member_idx;
    return true;
}

int band_roster_active_count(const band_roster_t *r) {
    if (!r) return 0;
    int n = 0;
    for (int s = 0; s < BAND_ACTIVE_SLOTS; s++) {
        if (r->active_slots[s] >= 0 && (size_t)r->active_slots[s] < r->count) n++;
    }
    return n;
}

band_char_t *band_roster_active_char(band_roster_t *r, int slot_idx) {
    if (!r || slot_idx < 0 || slot_idx >= BAND_ACTIVE_SLOTS) return NULL;
    int idx = r->active_slots[slot_idx];
    if (idx < 0 || (size_t)idx >= r->count) return NULL;
    return &r->members[idx];
}

const band_char_t *band_roster_active_char_const(const band_roster_t *r, int slot_idx) {
    if (!r || slot_idx < 0 || slot_idx >= BAND_ACTIVE_SLOTS) return NULL;
    int idx = r->active_slots[slot_idx];
    if (idx < 0 || (size_t)idx >= r->count) return NULL;
    return &r->members[idx];
}

bool band_roster_add_item(band_char_t *c, const band_item_t *item) {
    if (!c || !item || item->kind == BAND_ITEM_NONE || c->bag_count >= BAND_MAX_BAG) return false;
    c->bag[c->bag_count++] = *item;
    return true;
}

bool band_roster_equip_from_bag(band_roster_t *r, int member_idx, int bag_idx, char *err, size_t cap) {
    if (!r || member_idx < 0 || (size_t)member_idx >= r->count) {
        if (err && cap > 0) snprintf(err, cap, "Invalid member index");
        return false;
    }
    band_char_t *c = &r->members[member_idx];
    if (bag_idx < 0 || bag_idx >= c->bag_count) {
        if (err && cap > 0) snprintf(err, cap, "Invalid bag slot");
        return false;
    }
    band_item_t item = c->bag[bag_idx];
    if (item.allowed_arch_mask != 0u && !(item.allowed_arch_mask & (1u << (uint32_t)c->archetype))) {
        if (err && cap > 0) snprintf(err, cap, "%s cannot equip %s", c->name, item.name);
        return false;
    }
    band_item_t *slot = NULL;
    if (item.kind == BAND_ITEM_WEAPON_MELEE) slot = &c->melee;
    else if (item.kind == BAND_ITEM_WEAPON_RANGED) slot = &c->ranged;
    else if (item.kind == BAND_ITEM_ARMOR) slot = &c->armor;
    else {
        if (err && cap > 0) snprintf(err, cap, "%s is not equippable", item.name);
        return false;
    }
    band_item_t old = *slot;
    *slot = item;
    if (old.kind != BAND_ITEM_NONE) {
        c->bag[bag_idx] = old;
    } else {
        for (int i = bag_idx; i + 1 < c->bag_count; i++) c->bag[i] = c->bag[i + 1];
        c->bag_count--;
    }
    return true;
}

void band_roster_add_memory(band_char_t *c, const char *note) {
    if (!c || !note || !note[0]) return;
    if (c->memory_count == BAND_MAX_MEMORIES) {
        for (int i = 0; i + 1 < BAND_MAX_MEMORIES; i++) {
            memcpy(c->memories[i], c->memories[i + 1], sizeof(c->memories[i]));
        }
        c->memory_count = BAND_MAX_MEMORIES - 1;
    }
    snprintf(c->memories[c->memory_count++], sizeof(c->memories[0]), "%s", note);
}

void band_roster_advance_day(band_roster_t *r, bool is_camp_rest, band_day_report_t *out_rep) {
    if (!r) return;
    band_day_report_t rep;
    memset(&rep, 0, sizeof(rep));
    r->day++;

    for (size_t i = 0; i < r->count; i++) {
        band_char_t *c = &r->members[i];
        if (c->conditions & BAND_COND_DEAD) continue;

        /* 1. Rations */
        if (r->rations > 0) {
            r->rations--;
            rep.rations_consumed++;
            c->hungry_days = 0;
            c->conditions &= ~BAND_COND_WEAK;
            if (is_camp_rest) {
                int heal = c->max_hp / 3 + 4;
                int sp_heal = c->max_sp / 2 + 2;
                c->hp = clamp_int(c->hp + heal, 1, c->max_hp);
                c->sp = clamp_int(c->sp + sp_heal, 0, c->max_sp);
                c->conditions &= ~(BAND_COND_UNCONSCIOUS | BAND_COND_ASLEEP);
                c->morale = clamp_int(c->morale + 4, 0, 100);
                c->emotion = BAND_EMO_CALMNESS;
            }
        } else {
            c->hungry_days++;
            c->conditions |= BAND_COND_WEAK;
            c->morale = clamp_int(c->morale - 12, 0, 100);
            c->trust = clamp_int(c->trust - 6, 0, 100);
            c->emotion = BAND_EMO_CRAVING;
            rep.hungry_members++;
        }

        /* 2. Companion daily wages */
        if (!c->is_player && c->daily_wage > 0) {
            if (r->gold >= c->daily_wage) {
                r->gold -= c->daily_wage;
                rep.gold_paid += c->daily_wage;
                c->unpaid_days = 0;
                c->morale = clamp_int(c->morale + 2, 0, 100);
            } else {
                c->unpaid_days++;
                c->morale = clamp_int(c->morale - 14, 0, 100);
                c->trust = clamp_int(c->trust - 8, 0, 100);
                c->emotion = BAND_EMO_ANGER;
                rep.unpaid_members++;
            }
        }
    }

    /* 3. Desertion on sustained hunger/unpaid distress */
    for (int i = (int)r->count - 1; i >= 0; i--) {
        const band_char_t *c = &r->members[i];
        if (!c->is_player && c->morale <= 10 && (c->unpaid_days >= 3 || c->hungry_days >= 3)) {
            if (rep.deserted_count < 4) {
                snprintf(rep.deserted_names[rep.deserted_count], sizeof(rep.deserted_names[0]), "%s", c->name);
            }
            rep.deserted_count++;
            band_roster_remove(r, i, NULL, 0);
        }
    }

    if (out_rep) *out_rep = rep;
}

static void build_turn_queue(band_combat_t *cb) {
    cb->queue_len = 0;
    for (int s = 0; s < BAND_ACTIVE_SLOTS; s++) {
        const band_char_t *c = band_roster_active_char_const(cb->roster, s);
        if (c && !char_is_incapacitated(c)) {
            int spd = c->stats[BAND_STAT_SPEED] + (int)(eng_rng_u32(&cb->rng) & 3u);
            cb->queue[cb->queue_len++] = (band_turn_entry_t){ s, spd };
        }
    }
    for (int e = 0; e < cb->enemy_count; e++) {
        if (cb->enemies[e].alive && cb->enemies[e].hp > 0) {
            int spd = cb->enemies[e].speed + (int)(eng_rng_u32(&cb->rng) & 3u);
            cb->queue[cb->queue_len++] = (band_turn_entry_t){ 100 + e, spd };
        }
    }
    for (int i = 0; i < cb->queue_len; i++) {
        for (int j = i + 1; j < cb->queue_len; j++) {
            if (cb->queue[j].speed > cb->queue[i].speed) {
                band_turn_entry_t tmp = cb->queue[i];
                cb->queue[i] = cb->queue[j];
                cb->queue[j] = tmp;
            }
        }
    }
    cb->turn_cursor = 0;
}

static void refresh_combat_phase(band_combat_t *cb) {
    if (cb->phase == BAND_COMBAT_FLED) return;
    int alive_e = 0, alive_p = 0;
    for (int e = 0; e < cb->enemy_count; e++) {
        if (cb->enemies[e].alive && cb->enemies[e].hp > 0) alive_e++;
    }
    for (int s = 0; s < BAND_ACTIVE_SLOTS; s++) {
        const band_char_t *c = band_roster_active_char_const(cb->roster, s);
        if (c && !char_is_incapacitated(c)) alive_p++;
    }
    if (alive_e == 0) cb->phase = BAND_COMBAT_VICTORY;
    else if (alive_p == 0) cb->phase = BAND_COMBAT_DEFEAT;
}

static void advance_turn_cursor(band_combat_t *cb) {
    refresh_combat_phase(cb);
    if (cb->phase != BAND_COMBAT_ACTIVE) return;

    for (int tries = 0; tries <= cb->queue_len; tries++) {
        cb->turn_cursor++;
        if (cb->turn_cursor >= cb->queue_len) {
            cb->round++;
            build_turn_queue(cb);
            if (cb->queue_len == 0) return;
        }
        int actor = cb->queue[cb->turn_cursor].id;
        if (actor < 100) {
            band_char_t *c = band_roster_active_char(cb->roster, actor);
            if (c && !char_is_incapacitated(c)) {
                c->guarding = false;
                return;
            }
        } else {
            int ei = actor - 100;
            if (ei >= 0 && ei < cb->enemy_count && cb->enemies[ei].alive && cb->enemies[ei].hp > 0) return;
        }
    }
}

bool band_combat_start(band_combat_t *cb, band_roster_t *r, const band_enemy_t *enemies,
                       int enemy_count, uint64_t seed) {
    if (!cb || !r || !enemies || enemy_count <= 0 || enemy_count > BAND_MAX_ENEMIES) return false;
    if (band_roster_active_count(r) <= 0) return false;

    memset(cb, 0, sizeof(*cb));
    cb->roster = r;
    cb->enemy_count = enemy_count;
    for (int i = 0; i < enemy_count; i++) {
        cb->enemies[i] = enemies[i];
        if (cb->enemies[i].max_hp <= 0) cb->enemies[i].max_hp = 12;
        if (cb->enemies[i].hp <= 0) cb->enemies[i].hp = cb->enemies[i].max_hp;
        cb->enemies[i].alive = true;
    }
    for (int s = 0; s < BAND_ACTIVE_SLOTS; s++) {
        band_char_t *c = band_roster_active_char(r, s);
        if (c) c->guarding = false;
    }
    eng_rng_seed(&cb->rng, seed ? seed : 1u);
    cb->round = 1;
    cb->phase = BAND_COMBAT_ACTIVE;
    build_turn_queue(cb);
    refresh_combat_phase(cb);
    return cb->phase == BAND_COMBAT_ACTIVE;
}

int band_combat_current_actor(const band_combat_t *cb) {
    if (!cb || cb->phase != BAND_COMBAT_ACTIVE || cb->turn_cursor < 0 || cb->turn_cursor >= cb->queue_len) {
        return -1;
    }
    return cb->queue[cb->turn_cursor].id;
}

static void push_legal(band_legal_actions_t *out, band_action_t a) {
    if (out->count < BAND_MAX_LEGAL_ACTIONS) out->items[out->count++] = a;
}

void band_combat_enumerate_legal(const band_combat_t *cb, int actor_slot, band_legal_actions_t *out) {
    if (!out) return;
    out->count = 0;
    if (!cb || cb->phase != BAND_COMBAT_ACTIVE) return;
    const band_char_t *c = band_roster_active_char_const(cb->roster, actor_slot);
    if (!c || char_is_incapacitated(c)) return;

    for (int e = 0; e < cb->enemy_count; e++) {
        if (!cb->enemies[e].alive || cb->enemies[e].hp <= 0) continue;
        if (!c->using_ranged && c->melee.kind == BAND_ITEM_WEAPON_MELEE) {
            push_legal(out, (band_action_t){ BAND_ACT_ATTACK_MELEE, e, 0, -1 });
        }
        if (c->ranged.kind == BAND_ITEM_WEAPON_RANGED && c->ranged.power > 0) {
            push_legal(out, (band_action_t){ BAND_ACT_ATTACK_RANGED, e, 0, -1 });
        }
    }

    for (int i = 0; i < c->spell_count; i++) {
        const band_spell_t *sp = band_rules_spell_by_id(c->spell_ids[i]);
        if (!sp || c->sp < sp->sp_cost) continue;
        if (sp->is_heal || sp->is_cure) {
            for (int s = 0; s < BAND_ACTIVE_SLOTS; s++) {
                const band_char_t *ally = band_roster_active_char_const(cb->roster, s);
                if (!ally || (ally->conditions & BAND_COND_DEAD)) continue;
                bool needs = (sp->is_cure && (ally->conditions & BAND_COND_POISONED)) ||
                             (ally->hp < ally->max_hp) || sp->id == 8;
                if (needs) push_legal(out, (band_action_t){ BAND_ACT_CAST_SPELL, s, sp->id, -1 });
            }
        } else {
            for (int e = 0; e < cb->enemy_count; e++) {
                if (cb->enemies[e].alive && cb->enemies[e].hp > 0) {
                    push_legal(out, (band_action_t){ BAND_ACT_CAST_SPELL, e, sp->id, -1 });
                    if (sp->aoe) break;
                }
            }
        }
    }

    if (c->ranged.kind == BAND_ITEM_WEAPON_RANGED && c->ranged.power > 0) {
        push_legal(out, (band_action_t){ BAND_ACT_SWAP_WEAPON, -1, 0, -1 });
    } else {
        for (int b = 0; b < c->bag_count; b++) {
            if (c->bag[b].kind == BAND_ITEM_WEAPON_MELEE || c->bag[b].kind == BAND_ITEM_WEAPON_RANGED) {
                push_legal(out, (band_action_t){ BAND_ACT_SWAP_WEAPON, b, 0, b });
                break;
            }
        }
    }

    for (int b = 0; b < c->bag_count; b++) {
        band_item_kind_t k = c->bag[b].kind;
        if (k == BAND_ITEM_POTION_HP || k == BAND_ITEM_POTION_SP || k == BAND_ITEM_POTION_CURE) {
            push_legal(out, (band_action_t){ BAND_ACT_USE_POTION, actor_slot, 0, b });
        }
    }

    push_legal(out, (band_action_t){ BAND_ACT_GUARD, actor_slot, 0, -1 });
    push_legal(out, (band_action_t){ BAND_ACT_REPOSITION, actor_slot, 0, -1 });
    push_legal(out, (band_action_t){ BAND_ACT_FLEE, 0, 0, -1 });
}

bool band_combat_validate_action(const band_combat_t *cb, int actor_slot, const band_action_t *act,
                                 char *err, size_t cap) {
    if (!cb || !act || cb->phase != BAND_COMBAT_ACTIVE) {
        if (err && cap > 0) snprintf(err, cap, "Combat not active");
        return false;
    }
    if (band_combat_current_actor(cb) != actor_slot) {
        if (err && cap > 0) snprintf(err, cap, "Not slot %d's turn", actor_slot);
        return false;
    }
    const band_char_t *c = band_roster_active_char_const(cb->roster, actor_slot);
    if (!c || char_is_incapacitated(c)) {
        if (err && cap > 0) snprintf(err, cap, "Actor is incapacitated");
        return false;
    }

    switch (act->kind) {
    case BAND_ACT_ATTACK_MELEE:
    case BAND_ACT_ATTACK_RANGED: {
        if (act->target_idx < 0 || act->target_idx >= cb->enemy_count ||
            !cb->enemies[act->target_idx].alive || cb->enemies[act->target_idx].hp <= 0) {
            if (err && cap > 0) snprintf(err, cap, "Invalid enemy target");
            return false;
        }
        if (act->kind == BAND_ACT_ATTACK_RANGED &&
            (c->ranged.kind != BAND_ITEM_WEAPON_RANGED || c->ranged.power <= 0)) {
            if (err && cap > 0) snprintf(err, cap, "No ranged weapon equipped");
            return false;
        }
        return true;
    }
    case BAND_ACT_CAST_SPELL: {
        const band_spell_t *sp = band_rules_spell_by_id(act->spell_id);
        if (!sp) {
            if (err && cap > 0) snprintf(err, cap, "Unknown spell id");
            return false;
        }
        bool known = false;
        for (int i = 0; i < c->spell_count; i++) {
            if (c->spell_ids[i] == act->spell_id) known = true;
        }
        if (!known || c->sp < sp->sp_cost) {
            if (err && cap > 0) snprintf(err, cap, "Spell unknown or insufficient SP");
            return false;
        }
        if (sp->is_heal || sp->is_cure) {
            const band_char_t *ally = band_roster_active_char_const(cb->roster, act->target_idx);
            if (!ally || (ally->conditions & BAND_COND_DEAD)) {
                if (err && cap > 0) snprintf(err, cap, "Invalid ally spell target");
                return false;
            }
        } else if (act->target_idx < 0 || act->target_idx >= cb->enemy_count || !cb->enemies[act->target_idx].alive) {
            if (err && cap > 0) snprintf(err, cap, "Invalid enemy spell target");
            return false;
        }
        return true;
    }
    case BAND_ACT_SWAP_WEAPON:
        if (act->bag_idx >= 0) {
            if (act->bag_idx >= c->bag_count ||
                (c->bag[act->bag_idx].kind != BAND_ITEM_WEAPON_MELEE &&
                 c->bag[act->bag_idx].kind != BAND_ITEM_WEAPON_RANGED)) {
                if (err && cap > 0) snprintf(err, cap, "Invalid weapon in bag");
                return false;
            }
            return true;
        }
        if (c->ranged.kind != BAND_ITEM_WEAPON_RANGED) {
            if (err && cap > 0) snprintf(err, cap, "No alternate weapon to swap");
            return false;
        }
        return true;
    case BAND_ACT_USE_POTION: {
        if (act->bag_idx < 0 || act->bag_idx >= c->bag_count) {
            if (err && cap > 0) snprintf(err, cap, "Invalid potion bag slot");
            return false;
        }
        band_item_kind_t k = c->bag[act->bag_idx].kind;
        if (k != BAND_ITEM_POTION_HP && k != BAND_ITEM_POTION_SP && k != BAND_ITEM_POTION_CURE) {
            if (err && cap > 0) snprintf(err, cap, "Selected item is not a potion");
            return false;
        }
        const band_char_t *ally = band_roster_active_char_const(cb->roster, act->target_idx);
        if (!ally || (ally->conditions & BAND_COND_DEAD)) {
            if (err && cap > 0) snprintf(err, cap, "Invalid potion target");
            return false;
        }
        return true;
    }
    case BAND_ACT_GUARD:
    case BAND_ACT_REPOSITION:
    case BAND_ACT_FLEE:
        return true;
    default:
        if (err && cap > 0) snprintf(err, cap, "Unknown action kind");
        return false;
    }
}

static int apply_resist(int raw, int resist_pct) {
    int r = clamp_int(resist_pct, -50, 90);
    int out = (raw * (100 - r)) / 100;
    return out < 1 ? 1 : out;
}

bool band_combat_execute_action(band_combat_t *cb, int actor_slot, const band_action_t *act,
                                band_action_result_t *out_res, char *err, size_t cap) {
    if (!band_combat_validate_action(cb, actor_slot, act, err, cap)) return false;

    band_char_t *c = band_roster_active_char(cb->roster, actor_slot);
    band_action_result_t res;
    memset(&res, 0, sizeof(res));
    res.ok = true;
    res.kind = act->kind;
    res.actor_id = actor_slot;
    res.target_idx = act->target_idx;

    switch (act->kind) {
    case BAND_ACT_ATTACK_MELEE:
    case BAND_ACT_ATTACK_RANGED: {
        band_enemy_t *en = &cb->enemies[act->target_idx];
        bool is_ranged = (act->kind == BAND_ACT_ATTACK_RANGED);
        int stat_mod = is_ranged ? (c->stats[BAND_STAT_ACCURACY] / 3) : (c->stats[BAND_STAT_MIGHT] / 3);
        int wpow = is_ranged ? c->ranged.power : (c->melee.power > 0 ? c->melee.power : 3);
        int weak_pen = (c->conditions & BAND_COND_WEAK) ? 2 : 0;
        int roll = 1 + (int)(eng_rng_u32(&cb->rng) % 6u);
        int crit_roll = (int)(eng_rng_u32(&cb->rng) % 100u);
        res.crit = crit_roll < (c->stats[BAND_STAT_LUCK] / 2 + 4);
        int dmg = wpow + stat_mod + roll - weak_pen - (en->ac / 4);
        if (dmg < 1) dmg = 1;
        if (res.crit) dmg = (dmg * 3) / 2;
        dmg = apply_resist(dmg, en->resist[is_ranged ? BAND_CHAN_PHYSICAL : c->melee.channel]);
        en->hp -= dmg;
        res.amount = dmg;
        if (en->hp <= 0) {
            en->hp = 0;
            en->alive = false;
            res.killed = true;
            cb->roster->gold += en->gold_reward;
            c->xp += en->xp_reward;
            c->emotion = band_emotion_from_event(BAND_EMO_EVT_KILL);
        } else if (res.crit) {
            c->emotion = band_emotion_from_event(BAND_EMO_EVT_CRIT);
        }
        snprintf(res.summary, sizeof(res.summary), "%s strikes %s for %d%s",
                 c->name, en->name, dmg, res.killed ? " (KO)" : "");
        break;
    }
    case BAND_ACT_CAST_SPELL: {
        const band_spell_t *sp = band_rules_spell_by_id(act->spell_id);
        c->sp -= sp->sp_cost;
        c->emotion = band_emotion_from_event(BAND_EMO_EVT_SPELL_CAST);
        if (sp->is_heal || sp->is_cure) {
            band_char_t *ally = band_roster_active_char(cb->roster, act->target_idx);
            if (sp->is_cure) ally->conditions &= ~BAND_COND_POISONED;
            int heal = sp->power + c->stats[BAND_STAT_PERSONALITY] / 3;
            ally->hp = clamp_int(ally->hp + heal, 1, ally->max_hp);
            ally->conditions &= ~BAND_COND_UNCONSCIOUS;
            ally->emotion = band_emotion_from_event(BAND_EMO_EVT_HEAL);
            res.amount = heal;
            snprintf(res.summary, sizeof(res.summary), "%s casts %s on %s (+%d)",
                     c->name, sp->name, ally->name, heal);
        } else {
            int base = sp->power + c->stats[BAND_STAT_INTELLECT] / 3;
            int total = 0;
            for (int e = 0; e < cb->enemy_count; e++) {
                if (!sp->aoe && e != act->target_idx) continue;
                band_enemy_t *en = &cb->enemies[e];
                if (!en->alive || en->hp <= 0) continue;
                int dmg = apply_resist(base, en->resist[sp->channel]);
                en->hp -= dmg;
                total += dmg;
                if (en->hp <= 0) {
                    en->hp = 0;
                    en->alive = false;
                    res.killed = true;
                    cb->roster->gold += en->gold_reward;
                    c->xp += en->xp_reward;
                }
            }
            res.amount = total;
            snprintf(res.summary, sizeof(res.summary), "%s casts %s for %d dmg",
                     c->name, sp->name, total);
        }
        break;
    }
    case BAND_ACT_SWAP_WEAPON: {
        if (act->bag_idx >= 0) {
            int member_idx = cb->roster->active_slots[actor_slot];
            band_roster_equip_from_bag(cb->roster, member_idx, act->bag_idx, NULL, 0);
            snprintf(res.summary, sizeof(res.summary), "%s equips %s", c->name, c->melee.name);
        } else {
            c->using_ranged = !c->using_ranged;
            snprintf(res.summary, sizeof(res.summary), "%s switches to %s",
                     c->name, c->using_ranged ? c->ranged.name : c->melee.name);
        }
        break;
    }
    case BAND_ACT_USE_POTION: {
        band_item_t pot = c->bag[act->bag_idx];
        for (int i = act->bag_idx; i + 1 < c->bag_count; i++) c->bag[i] = c->bag[i + 1];
        c->bag_count--;
        band_char_t *ally = band_roster_active_char(cb->roster, act->target_idx);
        if (pot.kind == BAND_ITEM_POTION_HP) {
            int heal = pot.power > 0 ? pot.power : 18;
            ally->hp = clamp_int(ally->hp + heal, 1, ally->max_hp);
            ally->conditions &= ~BAND_COND_UNCONSCIOUS;
            ally->emotion = band_emotion_from_event(BAND_EMO_EVT_HEAL);
            res.amount = heal;
        } else if (pot.kind == BAND_ITEM_POTION_SP) {
            int sp_gain = pot.power > 0 ? pot.power : 12;
            ally->sp = clamp_int(ally->sp + sp_gain, 0, ally->max_sp);
            res.amount = sp_gain;
        } else {
            ally->conditions &= ~(BAND_COND_POISONED | BAND_COND_WEAK | BAND_COND_CURSED);
            ally->emotion = BAND_EMO_RELIEF;
            res.amount = 1;
        }
        snprintf(res.summary, sizeof(res.summary), "%s uses %s on %s", c->name, pot.name, ally->name);
        break;
    }
    case BAND_ACT_GUARD:
        c->guarding = true;
        c->emotion = BAND_EMO_INTEREST;
        snprintf(res.summary, sizeof(res.summary), "%s raises guard", c->name);
        break;
    case BAND_ACT_REPOSITION:
        c->back_row = !c->back_row;
        snprintf(res.summary, sizeof(res.summary), "%s shifts to %s row",
                 c->name, c->back_row ? "back" : "front");
        break;
    case BAND_ACT_FLEE: {
        int roll = (int)(eng_rng_u32(&cb->rng) % 100u);
        if (roll < 55 + c->stats[BAND_STAT_SPEED]) {
            res.fled_success = true;
            cb->phase = BAND_COMBAT_FLED;
            c->emotion = BAND_EMO_RELIEF;
            snprintf(res.summary, sizeof(res.summary), "%s leads a successful retreat", c->name);
        } else {
            c->emotion = BAND_EMO_ANXIETY;
            snprintf(res.summary, sizeof(res.summary), "%s fails to break away", c->name);
        }
        break;
    }
    }

    advance_turn_cursor(cb);
    if (out_res) *out_res = res;
    return true;
}

bool band_combat_step_enemy_turn(band_combat_t *cb, band_action_result_t *out_res) {
    int actor = band_combat_current_actor(cb);
    if (actor < 100) return false;
    int ei = actor - 100;
    const band_enemy_t *en = &cb->enemies[ei];

    int target_slot = -1;
    int candidates[BAND_ACTIVE_SLOTS];
    int cand_n = 0;
    for (int s = 0; s < BAND_ACTIVE_SLOTS; s++) {
        const band_char_t *c = band_roster_active_char_const(cb->roster, s);
        if (c && !char_is_incapacitated(c) && !c->back_row) candidates[cand_n++] = s;
    }
    if (cand_n == 0) {
        for (int s = 0; s < BAND_ACTIVE_SLOTS; s++) {
            const band_char_t *c = band_roster_active_char_const(cb->roster, s);
            if (c && !char_is_incapacitated(c)) candidates[cand_n++] = s;
        }
    }
    if (cand_n == 0) {
        refresh_combat_phase(cb);
        return false;
    }
    target_slot = candidates[eng_rng_u32(&cb->rng) % (uint32_t)cand_n];
    band_char_t *tgt = band_roster_active_char(cb->roster, target_slot);

    int ac = band_rules_calc_ac(tgt);
    int roll = (int)(eng_rng_u32(&cb->rng) % 5u);
    int raw = en->attack + roll - (ac / 3);
    if (raw < 1) raw = 1;
    int dmg = apply_resist(raw, tgt->armor.resist[en->channel]);
    tgt->hp -= dmg;

    band_action_result_t res;
    memset(&res, 0, sizeof(res));
    res.ok = true;
    res.kind = BAND_ACT_ATTACK_MELEE;
    res.actor_id = actor;
    res.target_idx = target_slot;
    res.amount = dmg;

    if (tgt->hp <= 0) {
        tgt->hp = 0;
        if (dmg > tgt->max_hp / 2) {
            tgt->conditions |= BAND_COND_DEAD;
            res.killed = true;
        } else {
            tgt->conditions |= BAND_COND_UNCONSCIOUS;
        }
    } else {
        if (en->can_poison && (eng_rng_u32(&cb->rng) % 4u) == 0u) {
            tgt->conditions |= BAND_COND_POISONED;
        }
        if (dmg >= tgt->max_hp / 3) {
            tgt->emotion = band_emotion_from_event(BAND_EMO_EVT_HEAVY_DAMAGE);
        }
    }
    snprintf(res.summary, sizeof(res.summary), "%s hits %s for %d", en->name, tgt->name, dmg);

    advance_turn_cursor(cb);
    if (out_res) *out_res = res;
    return true;
}
