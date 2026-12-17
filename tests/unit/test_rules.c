#include "band_rules.h"

#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>

static band_char_spec_t make_spec(const char *name, band_archetype_t arch, bool is_player) {
    band_char_spec_t sp;
    memset(&sp, 0, sizeof(sp));
    snprintf(sp.name, sizeof(sp.name), "%s", name);
    snprintf(sp.description, sizeof(sp.description), "Veteran %s", band_archetype_name(arch));
    sp.archetype = arch;
    sp.level = 1;
    int s[7] = { 12, 11, 11, 12, 12, 12, 10 }; /* sum = 80 */
    memcpy(sp.stats, s, sizeof(s));
    sp.is_player = is_player;
    sp.daily_wage = 5;
    return sp;
}

int main(void) {
    char err[128] = {0};

    /* Stat & archetype helpers */
    assert(strcmp(band_stat_name(BAND_STAT_MIGHT), "Might") == 0);
    assert(strcmp(band_stat_name((band_stat_t)99), "Unknown") == 0);
    assert(strcmp(band_archetype_name(BAND_ARCH_SORCERER), "Sorcerer") == 0);
    assert(strcmp(band_archetype_name((band_archetype_t)99), "Knight") == 0);
    band_archetype_t a = BAND_ARCH_KNIGHT;
    assert(band_archetype_from_str("cleric", &a) && a == BAND_ARCH_CLERIC);
    assert(!band_archetype_from_str("wizard", &a));
    assert(!band_archetype_from_str("", &a));
    assert(!band_archetype_from_str(NULL, &a));

    size_t sp_n = 0;
    const band_spell_t *all_sp = band_rules_spells(&sp_n);
    assert(sp_n == 8 && all_sp != NULL);
    assert(band_rules_spell_by_id(1) != NULL);
    assert(band_rules_spell_by_id(999) == NULL);

    /* Hard point-buy validation */
    int over_budget[7] = { 20, 20, 20, 10, 10, 10, 10 }; /* 100 > 80 */
    assert(!band_rules_validate_point_buy(over_budget, 1, err, sizeof(err)));
    int out_range[7] = { 5, 10, 10, 10, 10, 10, 10 };
    assert(!band_rules_validate_point_buy(out_range, 1, err, sizeof(err)));
    assert(!band_rules_validate_point_buy(NULL, 1, err, sizeof(err)));
    assert(!band_rules_validate_point_buy(over_budget, 0, err, sizeof(err)));

    /* Character creation across all 6 archetypes + invalid specs */
    band_char_spec_t bad_sp = make_spec("", BAND_ARCH_KNIGHT, true);
    band_char_t c;
    assert(!band_rules_create_char(&bad_sp, &c, err, sizeof(err)));
    bad_sp = make_spec("X", (band_archetype_t)99, true);
    assert(!band_rules_create_char(&bad_sp, &c, err, sizeof(err)));
    bad_sp = make_spec("Cheater", BAND_ARCH_KNIGHT, true);
    bad_sp.stats[0] = 20;
    assert(!band_rules_create_char(&bad_sp, &c, err, sizeof(err)));

    band_char_spec_t sp_hero = make_spec("Hero", BAND_ARCH_PALADIN, true);
    assert(band_rules_create_char(&sp_hero, &c, err, sizeof(err)));
    assert(band_rules_validate_char(&c, err, sizeof(err)));
    assert(band_rules_calc_ac(&c) >= 4);
    assert(band_rules_calc_ac(NULL) == 0);

    band_char_t invalid_c = c;
    invalid_c.name[0] = '\0';
    assert(!band_rules_validate_char(&invalid_c, err, sizeof(err)));
    invalid_c = c; invalid_c.archetype = (band_archetype_t)99;
    assert(!band_rules_validate_char(&invalid_c, err, sizeof(err)));
    invalid_c = c; invalid_c.bag_count = 99;
    assert(!band_rules_validate_char(&invalid_c, err, sizeof(err)));
    invalid_c = c; invalid_c.spell_count = 1; invalid_c.spell_ids[0] = 999;
    assert(!band_rules_validate_char(&invalid_c, err, sizeof(err)));

    /* Infinite roster: recruit 12 companions (> 6 active slots!) */
    band_roster_t r;
    band_roster_init(&r);
    assert(band_roster_add(&r, &c, err, sizeof(err)) == 0);

    const band_archetype_t archs[6] = {
        BAND_ARCH_KNIGHT, BAND_ARCH_ARCHER, BAND_ARCH_CLERIC,
        BAND_ARCH_SORCERER, BAND_ARCH_ROGUE, BAND_ARCH_PALADIN
    };
    for (int i = 0; i < 12; i++) {
        char nm[32];
        snprintf(nm, sizeof(nm), "Merc%d", i + 1);
        band_char_spec_t ms = make_spec(nm, archs[i % 6], false);
        band_char_t mc;
        assert(band_rules_create_char(&ms, &mc, err, sizeof(err)));
        assert(band_roster_add(&r, &mc, err, sizeof(err)) == i + 1);
    }
    assert(r.count == 13);
    assert(band_roster_active_count(&r) == 6);
    assert(band_roster_active_char(&r, 0)->is_player);
    assert(band_roster_active_char_const(&r, 99) == NULL);

    /* Swap active slots with bench members (8, 9) and test slot invariants */
    assert(!band_roster_set_active_slot(&r, 0, 2, err, sizeof(err)));
    assert(!band_roster_set_active_slot(&r, 1, 0, err, sizeof(err)));
    assert(!band_roster_set_active_slot(&r, 0, -1, err, sizeof(err)));
    assert(!band_roster_set_active_slot(&r, 9, 1, err, sizeof(err)));
    assert(!band_roster_set_active_slot(&r, 1, 99, err, sizeof(err)));
    assert(band_roster_set_active_slot(&r, 1, 8, err, sizeof(err)));
    assert(r.active_slots[1] == 8);
    assert(band_roster_set_active_slot(&r, 5, -1, err, sizeof(err)));
    assert(band_roster_active_count(&r) == 5);
    assert(band_roster_set_active_slot(&r, 5, 4, err, sizeof(err))); /* cleric into slot 5 */
    assert(band_roster_set_active_slot(&r, 4, 3, err, sizeof(err))); /* sorcerer into slot 4 */
    assert(band_roster_set_active_slot(&r, 3, 2, err, sizeof(err))); /* archer into slot 3 */

    /* Bag equip & rolling memory */
    band_item_t blade = { 301, "Steel Greatsword", BAND_ITEM_WEAPON_MELEE, 14, 0, 80, 5.0f, BAND_CHAN_PHYSICAL, {0}, 0u };
    band_item_t plate = { 302, "Knight Plate", BAND_ITEM_ARMOR, 0, 9, 120, 12.0f, BAND_CHAN_PHYSICAL, {0}, (1u << BAND_ARCH_KNIGHT) };
    band_item_t pot_hp = { 303, "Healing Vial", BAND_ITEM_POTION_HP, 20, 0, 25, 0.3f, BAND_CHAN_DIVINE, {0}, 0u };
    band_item_t pot_sp = { 304, "Mana Vial", BAND_ITEM_POTION_SP, 15, 0, 30, 0.3f, BAND_CHAN_ARCANE, {0}, 0u };
    band_item_t pot_cure = { 305, "Antidote", BAND_ITEM_POTION_CURE, 1, 0, 20, 0.2f, BAND_CHAN_DIVINE, {0}, 0u };
    assert(band_roster_add_item(&r.members[1], &blade));
    assert(band_roster_add_item(&r.members[0], &plate));
    assert(band_roster_equip_from_bag(&r, 1, 0, err, sizeof(err)));
    assert(!band_roster_equip_from_bag(&r, 0, 0, err, sizeof(err))); /* arch restriction */
    assert(!band_roster_equip_from_bag(&r, 99, 0, err, sizeof(err)));
    assert(!band_roster_equip_from_bag(&r, 0, 99, err, sizeof(err)));

    assert(band_roster_add_item(&r.members[0], &pot_hp));
    assert(band_roster_add_item(&r.members[0], &pot_sp));
    assert(band_roster_add_item(&r.members[0], &pot_cure));
    assert(!band_roster_equip_from_bag(&r, 0, 1, err, sizeof(err))); /* potion not equippable */

    for (int m = 0; m < 8; m++) {
        char mn[48];
        snprintf(mn, sizeof(mn), "Memory #%d", m);
        band_roster_add_memory(&r.members[1], mn);
    }
    assert(r.members[1].memory_count == BAND_MAX_MEMORIES);

    /* Remove player refused; remove bench member allowed */
    assert(!band_roster_remove(&r, 0, err, sizeof(err)));
    assert(!band_roster_remove(&r, 99, err, sizeof(err)));
    assert(band_roster_remove(&r, 12, err, sizeof(err)));

    /* Natural resource limits: fed rest vs starvation + unpaid desertion */
    r.members[0].hp = 5;
    band_day_report_t drep;
    band_roster_advance_day(&r, true, &drep);
    assert(drep.rations_consumed > 0 && r.members[0].hp > 5);

    r.rations = 0;
    r.gold = 0;
    for (int d = 0; d < 6; d++) {
        band_roster_advance_day(&r, false, &drep);
    }
    assert(r.members[0].conditions & BAND_COND_WEAK);
    assert(r.count < 12); /* companions deserted from starvation/unpaid wages */

    /* Combat test on a fresh healthy 6-slot Band */
    band_roster_destroy(&r);
    band_roster_init(&r);
    assert(band_roster_add(&r, &c, err, sizeof(err)) == 0);
    assert(band_roster_add_item(&r.members[0], &pot_hp));
    assert(band_roster_add_item(&r.members[0], &pot_sp));
    assert(band_roster_add_item(&r.members[0], &pot_cure));
    r.members[0].conditions |= BAND_COND_POISONED;
    r.members[0].sp = 2;
    for (int i = 0; i < 5; i++) {
        char nm[32];
        snprintf(nm, sizeof(nm), "Fighter%d", i + 1);
        band_char_spec_t ms = make_spec(nm, archs[i % 6], false);
        band_char_t mc;
        assert(band_rules_create_char(&ms, &mc, err, sizeof(err)));
        assert(band_roster_add(&r, &mc, err, sizeof(err)) == i + 1);
    }
    assert(band_roster_add_item(&r.members[1], &blade));
    assert(band_roster_active_count(&r) == 6);

    band_enemy_t foes[2];
    memset(foes, 0, sizeof(foes));
    snprintf(foes[0].name, sizeof(foes[0].name), "Goblin Warlord");
    foes[0].max_hp = 120; foes[0].hp = 120; foes[0].attack = 7; foes[0].ac = 6; foes[0].speed = 11;
    foes[0].xp_reward = 20; foes[0].gold_reward = 10; foes[0].can_poison = true;
    snprintf(foes[1].name, sizeof(foes[1].name), "Goblin Shaman");
    foes[1].max_hp = 120; foes[1].hp = 120; foes[1].attack = 6; foes[1].ac = 4; foes[1].speed = 9;
    foes[1].xp_reward = 25; foes[1].gold_reward = 12;

    band_combat_t cb;
    assert(band_combat_start(&cb, &r, foes, 2, 42u));
    assert(!band_combat_start(&cb, &r, foes, 0, 42u));
    assert(band_combat_current_actor(&cb) >= 0);

    /* Invalid action checks covering every validation branch */
    band_action_t bad_act = { BAND_ACT_ATTACK_MELEE, 99, 0, -1 };
    assert(!band_combat_validate_action(&cb, band_combat_current_actor(&cb), &bad_act, err, sizeof(err)));
    assert(!band_combat_validate_action(&cb, 5, &bad_act, err, sizeof(err)));
    int cur_a = band_combat_current_actor(&cb);
    if (cur_a >= 0 && cur_a < 6) {
        band_action_t bad_r = { BAND_ACT_ATTACK_RANGED, 0, 0, -1 };
        if (r.members[cur_a].ranged.kind != BAND_ITEM_WEAPON_RANGED) {
            assert(!band_combat_validate_action(&cb, cur_a, &bad_r, err, sizeof(err)));
        }
        band_action_t bad_sp_id = { BAND_ACT_CAST_SPELL, 0, 999, -1 };
        assert(!band_combat_validate_action(&cb, cur_a, &bad_sp_id, err, sizeof(err)));
        band_action_t unk_sp = { BAND_ACT_CAST_SPELL, 0, 4, -1 };
        assert(!band_combat_validate_action(&cb, cur_a, &unk_sp, err, sizeof(err)));
        band_action_t bad_ally_sp = { BAND_ACT_CAST_SPELL, 5, 5, -1 };
        r.members[r.active_slots[5]].conditions |= BAND_COND_DEAD;
        if (cur_a == 0) assert(!band_combat_validate_action(&cb, cur_a, &bad_ally_sp, err, sizeof(err)));
        r.members[r.active_slots[5]].conditions &= ~BAND_COND_DEAD;
        band_action_t bad_pot_slot = { BAND_ACT_USE_POTION, 0, 0, 99 };
        assert(!band_combat_validate_action(&cb, cur_a, &bad_pot_slot, err, sizeof(err)));
        band_action_t bad_swap = { BAND_ACT_SWAP_WEAPON, 0, 0, 99 };
        assert(!band_combat_validate_action(&cb, cur_a, &bad_swap, err, sizeof(err)));
        band_action_t bad_kind = { (band_action_kind_t)99, 0, 0, -1 };
        assert(!band_combat_validate_action(&cb, cur_a, &bad_kind, err, sizeof(err)));
    }

    int guard_steps = 0;
    bool did_spell = false, did_aoe = false, did_guard = false, did_repose = false, did_swap = false, did_ranged = false;
    int potions_used = 0;
    while (cb.phase == BAND_COMBAT_ACTIVE && guard_steps++ < 90) {
        int actor = band_combat_current_actor(&cb);
        band_action_result_t ares;
        if (actor >= 100) {
            assert(band_combat_step_enemy_turn(&cb, &ares));
            continue;
        }
        band_legal_actions_t leg;
        band_combat_enumerate_legal(&cb, actor, &leg);
        assert(leg.count > 0);

        band_action_t chosen = leg.items[0];
        for (int i = 0; i < leg.count; i++) {
            if (!did_aoe && leg.items[i].kind == BAND_ACT_CAST_SPELL && leg.items[i].spell_id == 7) {
                chosen = leg.items[i]; did_aoe = true; break;
            }
            if (!did_spell && leg.items[i].kind == BAND_ACT_CAST_SPELL && leg.items[i].spell_id == 1) {
                chosen = leg.items[i]; did_spell = true; break;
            }
            if (potions_used < 3 && actor == 0 && leg.items[i].kind == BAND_ACT_USE_POTION) {
                chosen = leg.items[i]; potions_used++; break;
            }
            if (!did_guard && leg.items[i].kind == BAND_ACT_GUARD) {
                chosen = leg.items[i]; did_guard = true; break;
            }
            if (!did_repose && leg.items[i].kind == BAND_ACT_REPOSITION) {
                chosen = leg.items[i]; did_repose = true; break;
            }
            if (!did_swap && leg.items[i].kind == BAND_ACT_SWAP_WEAPON) {
                chosen = leg.items[i]; did_swap = true; break;
            }
            if (!did_ranged && leg.items[i].kind == BAND_ACT_ATTACK_RANGED) {
                chosen = leg.items[i]; did_ranged = true; break;
            }
        }
        assert(band_combat_execute_action(&cb, actor, &chosen, &ares, err, sizeof(err)));
    }
    assert(cb.phase == BAND_COMBAT_VICTORY);
    assert(did_spell && did_aoe && potions_used == 3 && did_guard && did_repose && did_swap && did_ranged);

    /* Encounter 2: test back-row enemy fallback + Flee */
    for (int s = 0; s < BAND_ACTIVE_SLOTS; s++) {
        band_char_t *ac = band_roster_active_char(&r, s);
        if (ac) ac->back_row = true;
    }
    assert(band_combat_start(&cb, &r, foes, 1, 77u));
    for (int s = 0; s < 30 && cb.phase == BAND_COMBAT_ACTIVE; s++) {
        int actor = band_combat_current_actor(&cb);
        band_action_result_t ares;
        if (actor >= 100) { band_combat_step_enemy_turn(&cb, &ares); continue; }
        band_action_t flee = { BAND_ACT_FLEE, 0, 0, -1 };
        assert(band_combat_execute_action(&cb, actor, &flee, &ares, err, sizeof(err)));
    }
    assert(cb.phase == BAND_COMBAT_FLED);

    /* Encounter 3: lethal defeat check */
    band_roster_t small;
    band_roster_init(&small);
    band_char_spec_t frail_sp = make_spec("Frail", BAND_ARCH_SORCERER, true);
    band_char_t frail;
    assert(band_rules_create_char(&frail_sp, &frail, err, sizeof(err)));
    frail.hp = 1;
    assert(band_roster_add(&small, &frail, err, sizeof(err)) == 0);
    band_enemy_t boss = foes[0];
    boss.speed = 30; boss.attack = 40;
    assert(band_combat_start(&cb, &small, &boss, 1, 12u));
    while (cb.phase == BAND_COMBAT_ACTIVE) {
        int actor = band_combat_current_actor(&cb);
        band_action_result_t ares;
        if (actor >= 100) assert(band_combat_step_enemy_turn(&cb, &ares));
        else {
            band_action_t g = { BAND_ACT_GUARD, 0, 0, -1 };
            assert(band_combat_execute_action(&cb, actor, &g, &ares, err, sizeof(err)));
        }
    }
    assert(cb.phase == BAND_COMBAT_DEFEAT);
    assert(band_combat_current_actor(&cb) == -1);
    assert(!band_combat_validate_action(&cb, 0, &bad_act, err, sizeof(err)));
    band_roster_destroy(&small);

    band_roster_destroy(&r);
    printf("test_rules passed (hard rules, infinite roster, economy, combat verified)\n");
    return 0;
}
